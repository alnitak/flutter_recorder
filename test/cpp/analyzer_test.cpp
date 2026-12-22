// Standalone native tests for the FFT smoothing and the decibel range of the
// visualization Analyzer (src/analyzer.cpp), fed directly with frames through
// Analyzer::onAudioData() as the capture callback does.
//
// Cases (pass one name to run only that one):
//
//   level      with no smoothing a bin-centred sine peaks in its bin, at
//              20*log10(A/2 * 0.42) dB (Blackman coherent gain) mapped
//              through [minDecibels, maxDecibels];
//   defaults   before any call to setSmoothing a rise is followed at once
//              and a fall keeps 0.8 of the magnitude per packet;
//   smoothing  a bin rises by the attack and falls by the decay per packet
//              (in linear magnitude): the same factor for both, a decay
//              alone, an attack of its own; each channel is smoothed apart;
//              setSmoothing clamps both to [0, 1];
//   nonfinite  a call with a NaN or an infinite value changes nothing, and
//              leaves no NaN in the bins;
//   range      setMinMaxDecibels ignores a NaN or infinite value and a
//              minimum that is not below the maximum, and applies a good
//              range;
//   mismatch   a block with no channels or fewer is ignored, and one with
//              another number of channels than the visualization was enabled
//              with is merged without reading past its end.
//
// No audio device, no assets. The analyzer's worker thread is real, so each
// case waits (with a timeout) for the packets it expects.
//
// Build and run from the flutter_recorder repository root with:
//
//   cc -std=gnu99 -O2 -c -Isrc/pffft src/pffft/pffft.c -o /tmp/pffft.o
//   c++ -std=c++17 -O2 -pthread -Isrc -Isrc/pffft \
//       test/cpp/analyzer_test.cpp src/analyzer.cpp /tmp/pffft.o \
//       -o /tmp/analyzer_test && /tmp/analyzer_test [case]
//
// test/analyzer_smoothing_test.dart does it, once more with src/analyzer.cpp
// built with the flags of the Android build, and once as WebAssembly under
// Node when emcc is installed. On the web there is no worker: a window is
// analyzed inside onAudioData() and handed to the JavaScript callback, which
// the test points back at itself.

// The analyzer only needs miniaudio's channel converter: leave out the
// devices, so that the test links with no audio backend.
#define MA_NO_DEVICE_IO
#define MA_NO_DECODING
#define MA_NO_ENCODING
#define MA_NO_GENERATION
#define MA_NO_RESOURCE_MANAGER
#define MA_NO_NODE_GRAPH
#define MA_NO_ENGINE
#define MINIAUDIO_IMPLEMENTATION
#include "miniaudio.h"

#include "analyzer.h"

#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#endif

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <mutex>
#include <thread>
#include <vector>

namespace
{
int gFailures = 0;
int gChecks = 0;

#define CHECK(cond, ...)                                            \
    do                                                              \
    {                                                               \
        ++gChecks;                                                  \
        if (!(cond))                                                \
        {                                                           \
            ++gFailures;                                            \
            std::fprintf(stderr, "    FAIL [%s:%d] %s: ", __FILE__, \
                         __LINE__, #cond);                          \
            std::fprintf(stderr, __VA_ARGS__);                      \
            std::fprintf(stderr, "\n");                             \
        }                                                           \
    } while (0)

constexpr double kPi = 3.14159265358979323846;
constexpr float kSr = 44100.f;
constexpr int kWindow = 1024;
constexpr int kBin = 64;
constexpr double kTone = kBin * kSr / kWindow;
constexpr float kAmp = 0.5f;
// The decibel range of every case: wide enough for a fall of several packets.
constexpr float kMinDb = -160.f;
constexpr float kMaxDb = 0.f;

struct Packet
{
    int channels = 0, wave = 0, fft = 0;
    // The FFT bins of each channel.
    std::vector<std::vector<float>> bins;
};

std::mutex gMutex;
std::vector<Packet> gPackets;

void onPacket(int channelCount, const float **, int waveSamples,
              const float **fftDataPerChannel, int fftSamples)
{
    Packet p;
    p.channels = channelCount;
    p.wave = waveSamples;
    p.fft = fftSamples;
    for (int c = 0; c < channelCount; c++)
        p.bins.emplace_back(fftDataPerChannel[c], fftDataPerChannel[c] + fftSamples);
    std::lock_guard<std::mutex> l(gMutex);
    gPackets.push_back(std::move(p));
}

#ifndef __EMSCRIPTEN__
/// Native packets are blocks the receiver frees (dartVisualizationCallback_t).
void onNativePacket(int channelCount, const float **waveDataPerChannel, int waveSamples,
                    const float **fftDataPerChannel, int fftSamples)
{
    onPacket(channelCount, waveDataPerChannel, waveSamples, fftDataPerChannel, fftSamples);
    std::free(const_cast<float **>(waveDataPerChannel));
}
#endif

#ifdef __EMSCRIPTEN__
extern "C" EMSCRIPTEN_KEEPALIVE void analyzerTestOnPacket(
    int channelCount, const float **waveDataPerChannel, int waveSamples,
    const float **fftDataPerChannel, int fftSamples)
{
    onPacket(channelCount, waveDataPerChannel, waveSamples, fftDataPerChannel, fftSamples);
}
#endif

size_t packetCount()
{
    std::lock_guard<std::mutex> l(gMutex);
    return gPackets.size();
}

/// Waits until more than [before] packets arrived; returns the newest.
bool waitPacket(size_t before, Packet &out, int timeoutMs = 2000)
{
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeoutMs);
    while (std::chrono::steady_clock::now() < deadline)
    {
        {
            std::lock_guard<std::mutex> l(gMutex);
            if (gPackets.size() > before)
            {
                out = gPackets.back();
                return true;
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    return false;
}

/// One window of interleaved frames: a sine of [amps][c] on channel c.
std::vector<float> tone(const std::vector<float> &amps)
{
    const size_t ch = amps.size();
    std::vector<float> v(kWindow * ch);
    for (int i = 0; i < kWindow; i++)
        for (size_t c = 0; c < ch; c++)
            v[i * ch + c] = amps[c] * static_cast<float>(std::sin(2 * kPi * kTone * i / kSr));
    return v;
}

std::vector<float> silence(int channels = 1)
{
    return std::vector<float>(static_cast<size_t>(kWindow) * channels, 0.f);
}

/// Feeds one window to [a] and waits for the packet that analyzes it. The
/// worker only analyzes a window once a whole new one has been captured, and
/// nothing is written while waiting, so each call yields one packet.
bool feed(Analyzer &a, const std::vector<float> &interleaved, int channels, Packet &p)
{
#ifndef __EMSCRIPTEN__
    // Longer than the worker's pause after a packet (12 ms), so that the
    // previous window cannot still be pending.
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
#endif
    const size_t before = packetCount();
    a.onAudioData(interleaved.data(), static_cast<unsigned int>(interleaved.size() / channels), channels);
    const bool got = waitPacket(before, p);
    CHECK(got, "no packet");
    return got;
}

/// [db] as the analyzer gives it: mapped from the decibel range to 0..1.
float normalized(double db)
{
    const double v = (db - kMinDb) / (kMaxDb - kMinDb);
    return static_cast<float>(std::max(0.0, std::min(1.0, v)));
}

/// Whether [value] is neither NaN nor infinite, whatever the compiler was
/// told to assume about floats.
bool isFinite(float value)
{
    uint32_t bits;
    std::memcpy(&bits, &value, sizeof(bits));
    return (bits & 0x7f800000u) != 0x7f800000u;
}

/// The fall from [from] to [to], two normalized values, in decibels.
float fallDb(float from, float to)
{
    return (from - to) * (kMaxDb - kMinDb);
}

/// The level of the tone's bin when nothing smooths it.
const double kSteadyDb = 20 * std::log10(kAmp / 2 * 0.42);

void enable(Analyzer &a, int channel = VISUALIZATION_CHANNEL_MERGED, int captureChannels = 1)
{
#ifndef __EMSCRIPTEN__
    a.setDataCallback(onNativePacket);
#endif
    a.setMinMaxDecibels(kMinDb, kMaxDb);
    CHECK(a.setVisualizationEnabled(true, kWindow, VISUALIZATION_FFT, channel, captureChannels) ==
              captureNoError,
          "enable");
}

// ----- cases ----------------------------------------------------------------

void caseLevel()
{
    Analyzer a;
    a.setSmoothing(0.f);
    enable(a);
    Packet p;
    if (!feed(a, tone({kAmp}), 1, p))
        return;
    CHECK(p.channels == 1 && p.wave == 0 && p.fft == kWindow / 2, "counts %d/%d/%d", p.channels,
          p.wave, p.fft);
    const std::vector<float> &bins = p.bins[0];
    const int peak = static_cast<int>(std::max_element(bins.begin() + 1, bins.end()) - bins.begin());
    CHECK(peak == kBin, "peak at %d, expected %d", peak, kBin);
    CHECK(std::fabs(bins[kBin] - normalized(kSteadyDb)) < 0.01f, "level %f vs %f", bins[kBin],
          normalized(kSteadyDb));
    std::printf("    tone at bin %d -> peak bin %d, %.3f (%.1f dB)\n", kBin, peak, bins[kBin], kSteadyDb);
}

void caseDefaults()
{
    Analyzer a;
    enable(a);
    Packet p;
    // No attack: the first packet is already at the level of the tone.
    if (!feed(a, tone({kAmp}), 1, p))
        return;
    CHECK(std::fabs(p.bins[0][kBin] - normalized(kSteadyDb)) < 0.01f,
          "the rise is not followed at once (%f vs %f)", p.bins[0][kBin], normalized(kSteadyDb));
    // A decay of 0.8: 20*log10(0.8) = -1.94 dB per silent packet.
    float prev = p.bins[0][kBin];
    for (int i = 0; i < 4; i++)
    {
        if (!feed(a, silence(), 1, p))
            return;
        const float step = fallDb(prev, p.bins[0][kBin]);
        CHECK(std::fabs(step - 1.94f) < 0.05f, "decay step %d: %f dB", i, step);
        prev = p.bins[0][kBin];
    }
    std::printf("    before any call: a rise is followed at once, a fall is -1.94 dB per packet\n");
}

void caseSmoothing()
{
    Analyzer a;
    const float s = 0.5f;
    // The same factor for a rise and a fall: the W3C smoothing.
    a.setSmoothing(s, s);
    enable(a);
    // The smoothed magnitudes start at zero: after n packets of the same tone
    // the magnitude is (1 - s^n) of the steady value.
    Packet p;
    std::vector<float> vals;
    for (int i = 0; i < 6; i++)
    {
        if (!feed(a, tone({kAmp}), 1, p))
            return;
        vals.push_back(p.bins[0][kBin]);
    }
    for (int i = 0; i < 6; i++)
    {
        const double expectDb = kSteadyDb + 20 * std::log10(1 - std::pow(s, i + 1));
        CHECK(std::fabs(vals[i] - normalized(expectDb)) < 0.01f, "rise %d: %f vs %f", i, vals[i],
              normalized(expectDb));
    }
    // Then silence: each packet halves the linear magnitude (-6.02 dB).
    float prev = vals.back();
    for (int i = 0; i < 4; i++)
    {
        if (!feed(a, silence(), 1, p))
            return;
        const float step = fallDb(prev, p.bins[0][kBin]);
        CHECK(std::fabs(step - 6.02f) < 0.05f, "decay step %d: %f dB", i, step);
        prev = p.bins[0][kBin];
    }
    std::printf("    smoothing %.1f, attack %.1f: rise", s, s);
    for (float v : vals)
        std::printf(" %.3f", v);
    std::printf(", then -6.02 dB per silent packet\n");

    // A decay alone (no attack, the default): a rise is followed at once,
    // and a fall still halves.
    a.setSmoothing(s);
    if (!feed(a, tone({kAmp}), 1, p))
        return;
    CHECK(std::fabs(p.bins[0][kBin] - normalized(kSteadyDb)) < 0.01f,
          "no attack: the rise is not followed at once (%f vs %f)", p.bins[0][kBin],
          normalized(kSteadyDb));
    prev = p.bins[0][kBin];
    if (!feed(a, silence(), 1, p))
        return;
    CHECK(std::fabs(fallDb(prev, p.bins[0][kBin]) - 6.02f) < 0.05f, "no attack: decay step %f dB",
          fallDb(prev, p.bins[0][kBin]));
    // An attack of its own: from half the steady value, a quarter of the
    // way up per packet (0.625 of it), then half of that in silence.
    a.setSmoothing(s, 0.75f);
    if (!feed(a, tone({kAmp}), 1, p))
        return;
    const double risenDb = kSteadyDb + 20 * std::log10(0.625);
    CHECK(std::fabs(p.bins[0][kBin] - normalized(risenDb)) < 0.01f, "attack 0.75: rise %f vs %f",
          p.bins[0][kBin], normalized(risenDb));
    prev = p.bins[0][kBin];
    if (!feed(a, silence(), 1, p))
        return;
    CHECK(std::fabs(fallDb(prev, p.bins[0][kBin]) - 6.02f) < 0.05f, "attack 0.75: decay step %f dB",
          fallDb(prev, p.bins[0][kBin]));
    std::printf("    decay %.1f alone follows a rise at once; attack 0.75 rises a quarter per packet\n", s);

    // Clamping: values outside [0, 1] are clamped (1 = frozen). A decay of
    // 5 is 1: the bin does not fall.
    a.setSmoothing(5.f);
    const float frozen = p.bins[0][kBin];
    if (!feed(a, silence(), 1, p))
        return;
    CHECK(std::fabs(p.bins[0][kBin] - frozen) < 1e-6f, "decay 5 not clamped to 1 (%f vs %f)",
          p.bins[0][kBin], frozen);
    // An attack of 5 is 1: the bin does not rise.
    a.setSmoothing(0.f, 5.f);
    if (!feed(a, tone({kAmp}), 1, p))
        return;
    CHECK(std::fabs(p.bins[0][kBin] - frozen) < 1e-6f, "attack 5 not clamped to 1 (%f vs %f)",
          p.bins[0][kBin], frozen);
    a.setSmoothing(-3.f, -3.f);
    if (!feed(a, tone({kAmp}), 1, p))
        return;
    CHECK(std::fabs(p.bins[0][kBin] - normalized(kSteadyDb)) < 0.01f,
          "smoothing -3 not clamped to 0 (%f)", p.bins[0][kBin]);
    std::printf("    values outside 0..1 are clamped\n");

    // Each channel is smoothed apart: a tone on the left only rises by the
    // attack there, and the right stays silent.
    a.setSmoothing(s, s);
    enable(a, VISUALIZATION_CHANNEL_ALL, 2);
    if (!feed(a, tone({kAmp, 0.f}), 2, p))
        return;
    CHECK(p.channels == 2, "channels %d", p.channels);
    if (p.channels != 2)
        return;
    const double halfDb = kSteadyDb + 20 * std::log10(0.5);
    CHECK(std::fabs(p.bins[0][kBin] - normalized(halfDb)) < 0.01f, "left: %f vs %f", p.bins[0][kBin],
          normalized(halfDb));
    CHECK(p.bins[1][kBin] == 0.f, "right: %f", p.bins[1][kBin]);
    std::printf("    each channel has its own smoothed magnitudes\n");
}

void caseNonFinite()
{
    Analyzer a;
    // No smoothing, to get to the level of the tone, then frozen there.
    a.setSmoothing(0.f);
    enable(a);
    Packet p;
    if (!feed(a, tone({kAmp}), 1, p))
        return;
    const float level = p.bins[0][kBin];
    a.setSmoothing(1.f, 1.f);

    const float nan = std::numeric_limits<float>::quiet_NaN();
    const float inf = std::numeric_limits<float>::infinity();
    const struct
    {
        float decay, attack;
    } bad[] = {{nan, 0.f}, {0.f, nan}, {nan, nan}, {inf, 0.f}, {0.f, inf}, {-inf, 0.f}, {0.f, -inf}};
    for (const auto &b : bad)
    {
        // Applied, a decay of 0 would drop the bin to zero in silence, and a
        // NaN would turn it into one.
        a.setSmoothing(b.decay, b.attack);
        if (!feed(a, silence(), 1, p))
            return;
        CHECK(isFinite(p.bins[0][kBin]), "setSmoothing(%f, %f) left a non finite bin", b.decay,
              b.attack);
        CHECK(std::fabs(p.bins[0][kBin] - level) < 1e-6f, "setSmoothing(%f, %f) was applied (%f vs %f)",
              b.decay, b.attack, p.bins[0][kBin], level);
    }
    // The analyzer still takes a good call.
    a.setSmoothing(0.f);
    if (!feed(a, silence(), 1, p))
        return;
    CHECK(p.bins[0][kBin] == 0.f, "no smoothing after the ignored calls: %f", p.bins[0][kBin]);
    std::printf("    a NaN or infinite factor changes nothing\n");
}

void caseRange()
{
    Analyzer a;
    a.setSmoothing(0.f);
    enable(a);
    Packet p;
    if (!feed(a, tone({kAmp}), 1, p))
        return;
    const float level = p.bins[0][kBin];

    const float nan = std::numeric_limits<float>::quiet_NaN();
    const float inf = std::numeric_limits<float>::infinity();
    const struct
    {
        float min, max;
    } bad[] = {
        // Applied, an infinite range would turn the bins into NaN.
        {nan, 0.f},
        {kMinDb, nan},
        {-inf, 0.f},
        {kMinDb, inf},
        {-inf, inf},
        // The minimum is not below the maximum.
        {-10.f, -20.f},
        {-50.f, -50.f},
    };
    for (const auto &b : bad)
    {
        a.setMinMaxDecibels(b.min, b.max);
        if (!feed(a, tone({kAmp}), 1, p))
            return;
        for (size_t k = 0; k < p.bins[0].size(); k++)
        {
            if (!isFinite(p.bins[0][k]))
            {
                CHECK(false, "setMinMaxDecibels(%f, %f) left a non finite bin %zu", b.min, b.max, k);
                break;
            }
        }
        CHECK(std::fabs(p.bins[0][kBin] - level) < 1e-6f,
              "setMinMaxDecibels(%f, %f) was applied (%f vs %f)", b.min, b.max, p.bins[0][kBin], level);
    }
    // A good range is applied: the tone is above the maximum of the default.
    a.setMinMaxDecibels(-100.f, -30.f);
    if (!feed(a, tone({kAmp}), 1, p))
        return;
    CHECK(p.bins[0][kBin] == 1.f, "range -100..-30: %f", p.bins[0][kBin]);
    std::printf("    a NaN, infinite or inverted range changes nothing\n");
}

void caseChannelMismatch()
{
    Analyzer a;
    a.setSmoothing(0.f, 0.f);
    enable(a, VISUALIZATION_CHANNEL_MERGED, 4);

    auto stereo = tone({kAmp, kAmp});
    a.onAudioData(stereo.data(), kWindow, 0);
    a.onAudioData(stereo.data(), kWindow, -1);

    Packet p;
    if (!feed(a, stereo, 2, p))
        return;
    CHECK(p.channels == 1, "merged channels: %d", p.channels);
    const float expected = normalized(kSteadyDb);
    CHECK(std::fabs(p.bins[0][kBin] - expected) < 0.01f,
          "merged 2ch on 4ch analyzer peak bin %d: %f vs %f",
          kBin, p.bins[0][kBin], expected);
    std::printf("    mismatched and non-positive channel counts stay in bounds\n");
}

} // namespace

int main(int argc, char **argv)
{
#ifdef __EMSCRIPTEN__
    // What the Dart side of the web build does: the analyzer calls this
    // global with each window.
    EM_ASM({
        globalThis._wasmRecorderVisualizationCallback = (channels, wave, waveSamples, fft, fftSamples) =>
            _analyzerTestOnPacket(channels, wave, waveSamples, fft, fftSamples);
    });
#endif
    const struct
    {
        const char *name;
        void (*fn)();
    } cases[] = {
        {"level", caseLevel},
        {"defaults", caseDefaults},
        {"smoothing", caseSmoothing},
        {"nonfinite", caseNonFinite},
        {"range", caseRange},
        {"mismatch", caseChannelMismatch},
    };
    const char *only = argc > 1 ? argv[1] : nullptr;
    int ran = 0;
    for (const auto &c : cases)
    {
        if (only && std::strcmp(only, c.name) != 0)
            continue;
        ran++;
        const int before = gFailures;
        std::printf("[%s]\n", c.name);
        c.fn();
        std::printf("  %s %s\n", gFailures == before ? "PASS" : "FAIL", c.name);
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
