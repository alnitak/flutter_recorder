// Standalone native tests for CircularBuffer (src/circular_buffer.h), which
// keeps the audio of a silence so that the last seconds of it can be written
// when a sound starts.
//
// Cases (pass one name to run only that one):
//
//   order     values come out in the order they went in, also across the end
//             of the storage;
//   full      when more is pushed than fits, the oldest values are dropped;
//   oversize  one push of more than the buffer holds keeps its last values
//             and writes nothing outside the storage;
//   frames    with a size that is a whole number of frames, what is dropped
//             is whole frames: the first value popped is of the first channel;
//   empty     a buffer of size 0 takes pushes and pops and holds nothing;
//   model     random pushes, pops and cuts of the newest values give what a
//             std::deque gives.
//
// Build and run from the flutter_recorder repository root with:
//
//   c++ -std=c++17 -O1 -g -fsanitize=address,undefined -Isrc \
//       test/cpp/circular_buffer_test.cpp -o /tmp/circular_buffer_test \
//       && /tmp/circular_buffer_test [case]
//
// test/recording_test.dart does it. The sanitizers are what catches a write
// outside the storage; without them the test still checks the values.

#include "circular_buffer.h"

#include <cstdio>
#include <cstring>
#include <deque>
#include <vector>

static int gChecks = 0;
static int gFailures = 0;

#define CHECK(condition, ...)                                 \
    do                                                        \
    {                                                         \
        gChecks++;                                            \
        if (!(condition))                                     \
        {                                                     \
            gFailures++;                                      \
            std::printf("  FAIL %s:%d: ", __FILE__, __LINE__); \
            std::printf(__VA_ARGS__);                         \
            std::printf("\n");                                \
        }                                                     \
    } while (0)

static std::vector<float> range(int first, int count)
{
    std::vector<float> values(count);
    for (int i = 0; i < count; i++)
        values[i] = (float)(first + i);
    return values;
}

static bool same(const std::vector<float> &a, const std::vector<float> &b)
{
    return a.size() == b.size() &&
           (a.empty() || std::memcmp(a.data(), b.data(), a.size() * sizeof(float)) == 0);
}

static void testOrder()
{
    CircularBuffer<float> buffer(8);
    buffer.push(range(0, 5));
    CHECK(buffer.size() == 5, "size %d", buffer.size());
    CHECK(same(buffer.pop(3), range(0, 3)), "the first three");
    // These go past the end of the storage and continue at its start.
    buffer.push(range(5, 6));
    CHECK(buffer.size() == 8, "size %d", buffer.size());
    CHECK(same(buffer.pop(8), range(3, 8)), "eight values across the end");
    CHECK(buffer.size() == 0, "size %d", buffer.size());
    CHECK(buffer.pop(4).empty(), "a pop of an empty buffer");
}

static void testFull()
{
    CircularBuffer<float> buffer(8);
    buffer.push(range(0, 6));
    buffer.push(range(6, 6));
    CHECK(buffer.size() == 8, "size %d", buffer.size());
    CHECK(same(buffer.pop(100), range(4, 8)), "the last eight of twelve");

    // By pointer, as the audio callback pushes.
    const std::vector<float> values = range(0, 20);
    for (int i = 0; i < 20; i += 5)
        buffer.push(values.data() + i, 5);
    CHECK(same(buffer.pop(buffer.size()), range(12, 8)), "the last eight of twenty");
}

static void testOversize()
{
    // One callback can carry more than the buffer holds: a short time to keep
    // and a long callback.
    for (const int count : {8, 9, 16, 17, 40, 480})
    {
        CircularBuffer<float> buffer(8);
        buffer.push(range(100, 3));
        buffer.push(range(0, count));
        CHECK(buffer.size() == 8, "%d values: size %d", count, buffer.size());
        CHECK(same(buffer.pop(8), range(count - 8, 8)), "%d values: not the last eight", count);
        // And it goes on working.
        buffer.push(range(0, 5));
        CHECK(same(buffer.pop(8), range(0, 5)), "%d values: the push after", count);
    }
}

static void testFrames()
{
    // 3 channels, 4 frames. A value is frame * 10 + channel.
    const int channels = 3;
    CircularBuffer<float> buffer(4 * channels);
    int frame = 0;
    for (const int frames : {1, 2, 3, 1, 5, 2, 7, 1})
    {
        std::vector<float> values;
        for (int f = 0; f < frames; f++, frame++)
            for (int c = 0; c < channels; c++)
                values.push_back((float)(frame * 10 + c));
        buffer.push(values.data(), (unsigned int)values.size());

        // A copy, to look inside and leave the buffer as it is.
        CircularBuffer<float> copy = buffer;
        const std::vector<float> held = copy.pop(copy.size());
        CHECK(held.size() % channels == 0, "%zu values held", held.size());
        bool whole = !held.empty() && held.back() == (float)((frame - 1) * 10 + channels - 1);
        for (size_t i = 0; i < held.size() && whole; i++)
            whole = ((int)held[i] % 10) == (int)(i % channels);
        CHECK(whole, "after %d frames the channels are out of place", frame);
    }
}

static void testEmpty()
{
    CircularBuffer<float> buffer(0);
    buffer.push(range(0, 4));
    CHECK(buffer.size() == 0, "size %d", buffer.size());
    CHECK(buffer.pop(4).empty(), "a pop of a buffer of size 0");
    CHECK(buffer.pop(0).empty(), "a pop of nothing");

    CircularBuffer<float> one(4);
    one.push(nullptr, 0);
    CHECK(one.size() == 0, "size %d after a push of nothing", one.size());
}

static void testModel()
{
    unsigned int seed = 12345;
    auto next = [&seed](unsigned int below) {
        seed = seed * 1664525u + 1013904223u;
        return (seed >> 8) % below;
    };
    for (const unsigned int size : {1u, 2u, 7u, 64u})
    {
        CircularBuffer<float> buffer(size);
        std::deque<float> model;
        int value = 0;
        bool right = true;
        for (int step = 0; step < 4000 && right; step++)
        {
            if (next(3) != 0)
            {
                const std::vector<float> values = range(value, (int)next(size * 3 + 1));
                value += (int)values.size();
                buffer.push(values);
                model.insert(model.end(), values.begin(), values.end());
                while (model.size() > size)
                    model.pop_front();
            }
            else if (next(4) == 0)
            {
                const unsigned int kept = next(size + 2);
                buffer.keepOldest(kept);
                if (model.size() > kept)
                    model.resize(kept);
            }
            else
            {
                const unsigned int count = next(size + 2);
                const std::vector<float> got = buffer.pop(count);
                std::vector<float> expected;
                while (expected.size() < count && !model.empty())
                {
                    expected.push_back(model.front());
                    model.pop_front();
                }
                right = same(got, expected);
            }
            right = right && buffer.size() == (int)model.size();
        }
        CHECK(right, "size %u: not what a deque gives", size);
    }
}

int main(int argc, char **argv)
{
    const struct
    {
        const char *name;
        void (*run)();
    } cases[] = {
        {"order", testOrder},
        {"full", testFull},
        {"oversize", testOversize},
        {"frames", testFrames},
        {"empty", testEmpty},
        {"model", testModel},
    };
    const char *only = argc > 1 ? argv[1] : nullptr;
    bool ran = false;
    for (const auto &c : cases)
    {
        if (only != nullptr && std::strcmp(only, c.name) != 0)
            continue;
        std::printf("%s\n", c.name);
        c.run();
        ran = true;
    }
    if (!ran)
    {
        std::fprintf(stderr, "unknown case '%s'\n", only);
        return 2;
    }
    std::printf("\n%d checks, %d failures\n", gChecks, gFailures);
    if (gFailures)
    {
        std::printf("FAILED\n");
        return 1;
    }
    std::printf("ALL PASSED\n");
    return 0;
}
