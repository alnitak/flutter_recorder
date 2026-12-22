// Standalone native tests for the recording (src/capture.cpp and the writers).
// The test plays the audio thread: it calls data_callback() with a known
// signal, as the device does, then reads the file back.
//
// Cases (pass the output directory, then one name to run only that one):
//
//   wav      a WAV recording with silence detection holds, sample by sample,
//            the audio up to the silence, the last seconds of the silence,
//            and the audio from the sound on: with 1 and 2 channels, and
//            with more, less and nothing to keep than a callback carries;
//   opus     the same recording as Ogg Opus is as long, and its file is one
//            a player takes: each header on a page of its own, no empty
//            packet, a last page that ends the stream;
//   start    an Opus file plays from its first frame: a tone starts in what
//            is decoded where it starts in what was recorded, at 48 kHz and
//            resampled, and a file shorter than a packet has its length;
//   open     an Opus recording that cannot start leaves no file, and the
//            writer starts the next one;
//   pause    nothing is kept or written while the recording is paused;
//   restart  a recording started while another one is running closes the
//            first file, whole, and one that does not start leaves none
//            running;
//   device   a recording goes on when the device is opened again, as
//            setLoopback() does;
//   silence  the first silence is reported after silenceDuration, as every
//            other one, at the start and after a sound; that time is the
//            audio the device gives, not the one of a clock; a level that
//            comes back sooner is reported in no way, and a silence that
//            was reported always ends;
//   level    with 2 channels the level is that of the whole callback.
//   seconds  setSecondsOfAudioToWriteBefore() ignores a NaN and an infinity,
//            and keeps the rest between 0 and its maximum;
//   preroll  seconds kept from before a sound are written over the next
//            callbacks, never all in one, and the file is the same: also
//            when a silence, a stop, a pause, a new number of seconds or the
//            end of silence detection comes while they are being written.
//   tail     the stream delivers every frame it is given: the PCM frames
//            that do not fill a chunk come as a last, shorter chunk when the
//            streaming stops, or before the first chunk of a stream started
//            in its place; a stream of whole chunks ends with no empty one;
//            the device opened again (setLoopback) cuts no chunk short; the
//            last Opus packets carry the end of the audio.
//
// No audio hardware: miniaudio is built with its null backend alone, which
// gives Capture::init() a device that is never started.
//
// Build and run from the flutter_recorder repository root, on macOS, with:
//
//   D="-DMA_ENABLE_ONLY_SPECIFIC_BACKENDS -DMA_ENABLE_NULL"
//   I="-Isrc -Isrc/pffft -Imacos/include"
//   cc -std=gnu99 -O1 -c -Isrc/pffft src/pffft/pffft.c -o /tmp/pffft.o
//   c++ -std=c++17 -O1 -g -pthread $D $I test/cpp/recording_test.cpp \
//       src/capture.cpp src/analyzer.cpp src/opus_ogg_writer.cpp \
//       src/opus_encoder_pipeline.cpp src/filters/filters.cpp \
//       src/filters/autogain.cpp src/filters/echo_cancellation.cpp \
//       /tmp/pffft.o -Lmacos/libs -lfr_ogg -lfr_opus -lfr_speexdsp \
//       -o /tmp/recording_test && /tmp/recording_test /tmp [case]
//
// test/recording_test.dart does it, with the sanitizers.

#define MINIAUDIO_IMPLEMENTATION
#include "miniaudio.h"

#include "capture.h"
#include "event_callbacks.h"
#include "opus_ogg_writer.h"

#include <opus/opus.h>

#include <algorithm>
#include <chrono>
#include <limits>
#include <sys/stat.h>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

// What src/flutter_recorder.cpp defines for the plugin.
std::atomic<dartSilenceChangedCallback_t> nativeSilenceChangedCallback{nullptr};
std::atomic<dartStreamDataCallback_t> nativeStreamDataCallback{nullptr};
std::atomic<dartDeviceNotificationCallback_t> nativeDeviceNotificationCallback{nullptr};
#ifdef __APPLE__
extern "C" int setIosAudioSessionPreset(int) { return 0; }
#endif

void data_callback(ma_device *pDevice, void *pOutput, const void *pInput,
                   ma_uint32 frameCount);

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

static const int kRate = 48000;
static const int kFrames = 480; // of one callback: 10 ms
static const float kThresholdDb = -30.0f;

static std::string gDirectory;
static Filters gFilters(kRate);
static Capture gCapture;
static ma_device gDevice;

struct SilenceEvent
{
    long callback;
    bool silent;
    float db;
};
static std::vector<SilenceEvent> gEvents;
static long gCallback = 0;

static void onSilence(bool isSilent, float energyDb)
{
    gEvents.push_back({gCallback, isSilent, energyDb});
}

// A capture with [channels] channels, no recording and no silence detection,
// and a level of silence: the level is a mean over the last callbacks.
static bool openCapture(int channels)
{
    if (gCapture.init(&gFilters, -1, PCMFormat::pcm_f32, kRate, channels, 0, 0) != captureNoError)
    {
        CHECK(false, "the capture did not open on the null device");
        return false;
    }
    gDevice.pUserData = &gCapture;
    nativeSilenceChangedCallback = onSilence;
    gCapture.setSilenceDetection(false);
    std::vector<float> silence((size_t)kFrames * channels, 0.0f);
    for (int i = 0; i < 8; i++)
        data_callback(&gDevice, nullptr, silence.data(), kFrames);
    gEvents.clear();
    gCallback = 0;
    return true;
}

static std::vector<uint8_t> readFile(const std::string &path)
{
    std::vector<uint8_t> bytes;
    FILE *file = std::fopen(path.c_str(), "rb");
    if (file == nullptr)
        return bytes;
    uint8_t chunk[65536];
    size_t n;
    while ((n = std::fread(chunk, 1, sizeof(chunk), file)) > 0)
        bytes.insert(bytes.end(), chunk, chunk + n);
    std::fclose(file);
    return bytes;
}

// The samples of the "data" chunk of a WAV file of 32 bit floats.
static std::vector<float> readWav(const std::string &path)
{
    const std::vector<uint8_t> file = readFile(path);
    std::vector<float> samples;
    size_t at = 12;
    while (at + 8 <= file.size())
    {
        uint32_t size;
        std::memcpy(&size, &file[at + 4], 4);
        if (std::memcmp(&file[at], "data", 4) == 0)
        {
            const size_t bytes = std::min((size_t)size, file.size() - at - 8);
            samples.resize(bytes / 4);
            if (!samples.empty())
                std::memcpy(samples.data(), &file[at + 8], samples.size() * 4);
            break;
        }
        at += 8 + size + (size & 1);
    }
    return samples;
}

struct OggPage
{
    bool first, last;
    long long position;
    std::vector<std::vector<uint8_t>> packets; // the ones that end on it
};

// The pages of an Ogg file with one stream, and the packets on each. No
// packet of these files is in more than one page.
static std::vector<OggPage> readOgg(const std::string &path)
{
    const std::vector<uint8_t> file = readFile(path);
    std::vector<OggPage> pages;
    size_t at = 0;
    while (at + 27 <= file.size() && std::memcmp(&file[at], "OggS", 4) == 0)
    {
        OggPage page;
        page.first = (file[at + 5] & 2) != 0;
        page.last = (file[at + 5] & 4) != 0;
        std::memcpy(&page.position, &file[at + 6], 8);
        const int segments = file[at + 26];
        size_t body = at + 27 + segments;
        std::vector<uint8_t> packet;
        for (int i = 0; i < segments; i++)
        {
            const int size = file[at + 27 + i];
            packet.insert(packet.end(), file.begin() + body, file.begin() + body + size);
            body += size;
            if (size < 255)
            {
                page.packets.push_back(packet);
                packet.clear();
            }
        }
        pages.push_back(page);
        at = body;
    }
    return pages;
}

struct OpusFile
{
    bool valid = false;
    int preSkip = 0;
    long long frames = 0;     // what a player plays
    std::vector<float> audio; // the first channel of it
};

// Checks that the file at [path] is laid out as a player expects, and
// decodes it as one does: without the frames to skip at the start, up to
// the position of the last page.
static OpusFile readOpus(const std::string &path, int channels)
{
    OpusFile result;
    const std::vector<OggPage> pages = readOgg(path);
    CHECK(pages.size() >= 3, "%zu pages", pages.size());
    if (pages.size() < 3)
        return result;

    const auto &head = pages[0];
    CHECK(head.first && head.packets.size() == 1 && head.packets[0].size() == 19 &&
              std::memcmp(head.packets[0].data(), "OpusHead", 8) == 0,
          "the first page is not the header alone");
    if (head.packets.empty() || head.packets[0].size() < 19)
        return result;
    result.preSkip = head.packets[0][10] | (head.packets[0][11] << 8);
    CHECK(head.packets[0][9] == channels, "%d channels in the header", head.packets[0][9]);
    CHECK(pages[1].packets.size() == 1 && pages[1].packets[0].size() >= 8 &&
              std::memcmp(pages[1].packets[0].data(), "OpusTags", 8) == 0,
          "the second page has %zu packets: the comments are not alone on it", pages[1].packets.size());
    CHECK(pages.back().last, "the last page does not end the stream");

    int error = 0;
    OpusDecoder *decoder = opus_decoder_create(48000, channels, &error);
    CHECK(decoder != nullptr && error == OPUS_OK, "no decoder");
    if (decoder == nullptr)
        return result;
    std::vector<float> decoded;
    std::vector<float> frame((size_t)5760 * channels);
    long long position = 0;
    bool positions = true, packetsValid = true;
    for (size_t p = 2; p < pages.size(); p++)
    {
        for (const auto &packet : pages[p].packets)
        {
            if (packet.empty())
            {
                packetsValid = false;
                continue;
            }
            const int n = opus_decode_float(decoder, packet.data(), (opus_int32)packet.size(), frame.data(), 5760, 0);
            if (n <= 0)
            {
                packetsValid = false;
                continue;
            }
            for (int i = 0; i < n; i++)
                decoded.push_back(frame[(size_t)i * channels]);
            position += n;
        }
        // The position of a page is where its last packet ends. The last
        // page may end before that: the rest is not played.
        if (p + 1 < pages.size())
            positions = positions && pages[p].position == position;
        else
            positions = positions && pages[p].position <= position && pages[p].position > position - 960;
    }
    opus_decoder_destroy(decoder);
    CHECK(packetsValid, "an empty packet, or one that does not decode");
    CHECK(positions, "a page is not at the position its packets end at");

    const long long end = std::min(pages.back().position, (long long)decoded.size());
    result.frames = end - result.preSkip;
    if (result.frames > 0)
        result.audio.assign(decoded.begin() + result.preSkip, decoded.begin() + end);
    result.valid = true;
    return result;
}

// The k-th sample given to the callbacks of a recording, counted over all of
// them. The loud ones are over the threshold of the silence, the quiet ones
// under it, and no two neighbours are equal.
static float sample(long k, bool loud)
{
    return loud ? 0.5f + (float)(k % 997) * 1e-4f : (float)(k % 9973 + 1) * 1e-6f;
}

struct Recording
{
    int format = 0; // 0 WAV, 1 Ogg Opus
    int channels = 1;
    float secondsBefore = 0;
    long pauseFrom = -1, pauseTo = -1; // callbacks: the first, one past the last
};

// Records 6 callbacks of sound, 40 of silence and 6 of sound, with silence
// detection. Gives the path of the file and the samples it must hold.
static bool record(const Recording &r, std::string &path, std::vector<float> &expected)
{
    if (!openCapture(r.channels))
        return false;
    path = gDirectory + (r.format == 1 ? "/recording_test.opus" : "/recording_test.wav");
    std::remove(path.c_str());

    gCapture.setSilenceThresholdDb(kThresholdDb);
    gCapture.setSilenceDuration(0.0f);
    gCapture.setSilenceDetection(true);
    gCapture.setSecondsOfAudioToWriteBefore(r.secondsBefore);
    if (gCapture.startRecording(path.c_str(), (RecordingFormat)r.format) != captureNoError)
    {
        CHECK(false, "the recording did not start");
        return false;
    }

    const long total = 52;
    std::vector<std::vector<float>> given(total);
    long k = 0;
    for (gCallback = 0; gCallback < total; gCallback++)
    {
        const bool loud = gCallback < 6 || gCallback >= 46;
        auto &buffer = given[gCallback];
        buffer.resize((size_t)kFrames * r.channels);
        for (auto &v : buffer)
            v = sample(k++, loud);
        if (gCallback == r.pauseFrom)
            gCapture.setPauseRecording(true);
        if (gCallback == r.pauseTo)
            gCapture.setPauseRecording(false);
        std::vector<float> copy = buffer; // the callback may change its input
        data_callback(&gDevice, nullptr, copy.data(), kFrames);
    }
    gCapture.stopRecording();
    gCapture.dispose();

    CHECK(gEvents.size() == 2 && gEvents[0].silent && !gEvents[1].silent,
          "%zu silence events, expected a silence and then a sound", gEvents.size());
    if (gEvents.size() != 2)
        return false;
    for (const auto &e : gEvents)
        CHECK(std::isfinite(e.db) && (e.silent ? e.db < kThresholdDb : e.db >= kThresholdDb),
              "%s reported with %.2f dB", e.silent ? "a silence" : "a sound", e.db);

    // The callbacks before the silence, the last seconds of the silence, the
    // callbacks from the sound on. Nothing of a callback while paused.
    const long silenceAt = gEvents[0].callback, soundAt = gEvents[1].callback;
    auto paused = [&](long c) { return c >= r.pauseFrom && c < r.pauseTo; };
    std::vector<float> quiet;
    expected.clear();
    for (long c = 0; c < silenceAt; c++)
        if (!paused(c))
            expected.insert(expected.end(), given[c].begin(), given[c].end());
    for (long c = silenceAt; c < soundAt; c++)
        if (!paused(c))
            quiet.insert(quiet.end(), given[c].begin(), given[c].end());
    size_t keep = std::min(quiet.size(), (size_t)((long)(r.secondsBefore * kRate)) * (size_t)r.channels);
    if (paused(soundAt))
        keep = 0;
    expected.insert(expected.end(), quiet.end() - keep, quiet.end());
    for (long c = soundAt; c < total; c++)
        if (!paused(c))
            expected.insert(expected.end(), given[c].begin(), given[c].end());
    return true;
}

static void checkWav(const Recording &r, const char *what)
{
    std::string path;
    std::vector<float> expected;
    if (!record(r, path, expected))
        return;
    const std::vector<float> got = readWav(path);
    size_t different = 0;
    const size_t common = std::min(got.size(), expected.size());
    while (different < common && std::memcmp(&got[different], &expected[different], 4) == 0)
        different++;
    CHECK(got.size() == expected.size() && different == common,
          "%s: %zu frames in the file, %zu expected, first difference at frame %zu",
          what, got.size() / r.channels, expected.size() / r.channels, different / r.channels);
}

static void checkOpus(const Recording &r, const char *what)
{
    std::string path;
    std::vector<float> expected;
    if (!record(r, path, expected))
        return;
    const OpusFile file = readOpus(path, r.channels);
    const long long frames = (long long)(expected.size() / r.channels);
    CHECK(file.valid && file.frames == frames, "%s: plays %lld frames, %lld recorded", what, file.frames, frames);
}

static void testWav()
{
    Recording r;
    for (const int channels : {1, 2})
    {
        r.channels = channels;
        r.secondsBefore = 0.05f; // 5 callbacks
        checkWav(r, channels == 1 ? "1 channel, 0.05 s kept" : "2 channels, 0.05 s kept");
        r.secondsBefore = 0.002f; // less than half a callback
        checkWav(r, channels == 1 ? "1 channel, 0.002 s kept" : "2 channels, 0.002 s kept");
        r.secondsBefore = 0;
        checkWav(r, channels == 1 ? "1 channel, nothing kept" : "2 channels, nothing kept");
    }
}

static void testOpus()
{
    Recording r;
    r.format = 1;
    for (const int channels : {1, 2})
    {
        r.channels = channels;
        r.secondsBefore = 0.05f;
        checkOpus(r, channels == 1 ? "1 channel, 0.05 s kept" : "2 channels, 0.05 s kept");
        r.secondsBefore = 0;
        checkOpus(r, channels == 1 ? "1 channel, nothing kept" : "2 channels, nothing kept");
    }
}

// Writes [frames] frames at [rate] to an Opus file: silence, then a 1 kHz
// tone from [toneAt] on. Reads it back as a player does.
static void checkStart(int rate, int channels, long frames, long toneAt, const char *what)
{
    const std::string path = gDirectory + "/recording_test_start.opus";
    std::remove(path.c_str());
    ma_device_config config = ma_device_config_init(ma_device_type_capture);
    config.capture.format = ma_format_f32;
    config.capture.channels = (ma_uint32)channels;
    config.sampleRate = (ma_uint32)rate;

    WriteAudio::OpusOggWriter writer;
    if (writer.init(path.c_str(), config) != captureNoError)
    {
        CHECK(false, "%s: the writer did not open", what);
        return;
    }
    std::vector<float> buffer;
    for (long at = 0; at < frames; at += 441)
    {
        const long n = std::min(441L, frames - at);
        buffer.resize((size_t)n * channels);
        for (long i = 0; i < n; i++)
        {
            const long f = at + i;
            const float v = f < toneAt ? 0.0f : 0.5f * std::sin(2.0f * 3.14159265f * 1000.0f * (float)(f - toneAt) / (float)rate);
            for (int c = 0; c < channels; c++)
                buffer[(size_t)i * channels + c] = v;
        }
        writer.write(buffer.data(), (ma_uint64)n);
    }
    writer.close();

    const OpusFile file = readOpus(path, channels);
    if (!file.valid)
        return;
    // At 48 kHz the length is exact. The resampler may differ by a frame.
    const long long frames48 = std::llround((double)frames * 48000.0 / rate);
    const long long tone48 = std::llround((double)toneAt * 48000.0 / rate);
    CHECK(std::llabs(file.frames - frames48) <= (rate == 48000 ? 0 : 2),
          "%s: plays %lld frames, %lld recorded", what, file.frames, frames48);
    long long found = -1;
    for (size_t i = 0; i < file.audio.size() && found < 0; i++)
        if (std::fabs(file.audio[i]) > 0.1f)
            found = (long long)i;
    // A millisecond: the codec does not keep the samples.
    CHECK(found >= 0 && std::llabs(found - tone48) <= 48,
          "%s: the tone starts at frame %lld of what is played, at %lld of what was recorded",
          what, found, tone48);
}

static void testStart()
{
    checkStart(48000, 1, 7200, 4800, "48 kHz, 1 channel");
    checkStart(48000, 2, 9600, 4800, "48 kHz, 2 channels, whole packets");
    checkStart(44100, 1, 44100, 22050, "44.1 kHz");
    checkStart(22050, 2, 30000, 11025, "22.05 kHz, 2 channels");
    checkStart(48000, 1, 100, 50, "100 frames");
}

static void testPause()
{
    Recording r;
    r.channels = 2;
    r.secondsBefore = 0.05f;
    r.pauseFrom = 20; // during the silence, and still paused at the sound
    r.pauseTo = 52;
    checkWav(r, "paused from the silence on");

    r.secondsBefore = 0.1f; // 10 callbacks: some from before the pause
    r.pauseTo = 40;         // back during the silence
    checkWav(r, "paused during the silence");

    r.format = 1;
    r.channels = 1;
    r.secondsBefore = 0.05f;
    r.pauseTo = 52;
    checkOpus(r, "Opus, paused from the silence on");
}

// Gives [callbacks] loud callbacks of one channel to the capture, and adds
// their samples to [given]. [k] counts the samples over the calls.
static void feed(std::vector<float> &given, int callbacks, long &k)
{
    for (int i = 0; i < callbacks; i++)
    {
        std::vector<float> buffer(kFrames);
        for (auto &v : buffer)
            v = sample(k++, true);
        given.insert(given.end(), buffer.begin(), buffer.end());
        data_callback(&gDevice, nullptr, buffer.data(), kFrames);
    }
}

// Whether the file at [path] holds [expected]: sample by sample for a WAV
// file, as many frames for an Opus one.
static bool holds(const std::string &path, int format, const std::vector<float> &expected)
{
    if (format == 1)
    {
        const OpusFile file = readOpus(path, 1);
        return file.valid && file.frames == (long long)expected.size();
    }
    const std::vector<float> got = readWav(path);
    return got.size() == expected.size() &&
           (got.empty() || std::memcmp(got.data(), expected.data(), got.size() * 4) == 0);
}

static void testRestart()
{
    for (const int format : {0, 1})
    {
        if (!openCapture(1))
            return;
        const char *name = format == 1 ? "Opus" : "WAV";
        const std::string extension = format == 1 ? ".opus" : ".wav";
        const std::string a = gDirectory + "/recording_test_a" + extension;
        const std::string b = gDirectory + "/recording_test_b" + extension;
        std::remove(a.c_str());
        std::remove(b.c_str());

        std::vector<float> first, second, none;
        long k = 0;
        CHECK(gCapture.startRecording(a.c_str(), (RecordingFormat)format) == captureNoError,
              "%s: the first recording did not start", name);
        feed(first, 10, k);
        CHECK(gCapture.startRecording(b.c_str(), (RecordingFormat)format) == captureNoError,
              "%s: the second recording did not start", name);
        // Read while the second one is running: the first is closed already.
        CHECK(holds(a, format, first), "%s: the first file is not whole when the second recording starts", name);
        feed(second, 10, k);

        // One that does not start ends the one that is running too, and the
        // audio that comes after goes nowhere.
        const std::string nowhere = gDirectory + "/recording_test_no_such_directory/c" + extension;
        CHECK(gCapture.startRecording(nowhere.c_str(), (RecordingFormat)format) != captureNoError,
              "%s: a recording in no directory started", name);
        CHECK(!gCapture.isRecording, "%s: still recording after a recording that did not start", name);
        CHECK(holds(b, format, second), "%s: the second file is not whole after a recording that did not start",
              name);
        feed(none, 5, k);
        gCapture.stopRecording();
        CHECK(holds(b, format, second), "%s: the second file changed after it was closed", name);
        gCapture.dispose();
    }
}

static void testDevice()
{
    for (const int format : {0, 1})
    {
        if (!openCapture(1))
            return;
        const char *name = format == 1 ? "Opus" : "WAV";
        const std::string path = gDirectory + (format == 1 ? "/recording_test_device.opus" : "/recording_test_device.wav");
        std::remove(path.c_str());

        std::vector<float> given;
        long k = 0;
        CHECK(gCapture.startRecording(path.c_str(), (RecordingFormat)format) == captureNoError,
              "%s: the recording did not start", name);
        feed(given, 10, k);
        // What flutter_recorder_setLoopback() does.
        gCapture.setLoopback(true);
        CHECK(gCapture.reinitDevice() == captureNoError, "%s: the device did not open again", name);
        CHECK(gCapture.isRecording, "%s: the recording ended when the device was opened again", name);
        feed(given, 10, k);
        gCapture.setLoopback(false);
        CHECK(gCapture.reinitDevice() == captureNoError, "%s: the device did not open a third time", name);
        feed(given, 10, k);
        gCapture.stopRecording();
        CHECK(holds(path, format, given), "%s: the file does not hold the audio of before and after", name);
        gCapture.dispose();
    }
}

// An Opus writer that cannot start: no encoder for 3 channels, then a file
// that cannot be made. Neither leaves a file, and the writer starts after.
static void testOpen()
{
    const std::string path = gDirectory + "/recording_test_open.opus";
    std::remove(path.c_str());
    ma_device_config config = ma_device_config_init(ma_device_type_capture);
    config.capture.format = ma_format_f32;
    config.capture.channels = 3;
    config.sampleRate = 48000;

    WriteAudio::OpusOggWriter writer;
    CHECK(writer.init(path.c_str(), config) != captureNoError, "a writer of 3 channels opened");
    CHECK(!writer.isRecording(), "a writer that did not open is recording");
    FILE *left = std::fopen(path.c_str(), "rb");
    CHECK(left == nullptr, "a recording that did not start left a file");
    if (left != nullptr)
        std::fclose(left);
    std::vector<float> buffer((size_t)kFrames * 3, 0.25f);
    CHECK(writer.write(buffer.data(), kFrames) != captureNoError, "a writer that did not open takes audio");

    config.capture.channels = 1;
    const std::string nowhere = gDirectory + "/recording_test_no_such_directory/a.opus";
    CHECK(writer.init(nowhere.c_str(), config) == failedToInitializeRecording, "a file in no directory opened");
    CHECK(!writer.isRecording(), "a writer with no file is recording");

    CHECK(writer.init(path.c_str(), config) == captureNoError, "the writer did not open after two that failed");
    for (int i = 0; i < 10; i++)
        writer.write(buffer.data(), kFrames);
    writer.close();
    const OpusFile file = readOpus(path, 1);
    CHECK(file.valid && file.frames == 10 * kFrames, "the file after two that failed plays %lld frames, %d recorded",
          file.frames, 10 * kFrames);
}

// Gives [callbacks] callbacks of [buffer] one after the other, with no wait:
// the time of the silence detection is the audio it is given, 10 ms each.
// Stops after the first event when [untilEvent]. Returns the callbacks given.
static int give(const std::vector<float> &buffer, int callbacks, bool untilEvent = false)
{
    for (int i = 0; i < callbacks; i++)
    {
        std::vector<float> copy = buffer; // the callback may change its input
        data_callback(&gDevice, nullptr, copy.data(), kFrames);
        gCallback++;
        if (untilEvent && !gEvents.empty())
            return i + 1;
    }
    return callbacks;
}

static void testSilence()
{
    std::vector<float> loud(kFrames, 0.5f), quiet(kFrames, 0.0f);
    // What a silence of 0.2 s takes: 0.2 s from the callback the level goes
    // under the threshold at. After a sound the level is a mean of the last 4
    // callbacks, so that is up to 4 callbacks after the audio went quiet.
    const auto waitedRight = [](int callbacks) { return callbacks > 20 && callbacks <= 25; };

    for (const int soundBefore : {0, 30})
    {
        if (!openCapture(1))
            return;
        gCapture.setSilenceThresholdDb(kThresholdDb);
        gCapture.setSilenceDuration(0.2f);
        gCapture.setSilenceDetection(true);

        give(loud, soundBefore);
        gEvents.clear();
        const int waited = give(quiet, 100, true);
        give(quiet, 20);
        gCapture.dispose();

        CHECK(gEvents.size() == 1 && gEvents[0].silent, "after %d callbacks of sound: %zu events", soundBefore,
              gEvents.size());
        CHECK(waitedRight(waited),
              "after %d callbacks of sound: silence reported %d callbacks after the audio went quiet, 0.2 s to wait",
              soundBefore, waited);
    }

    // The time is the audio given, whatever a clock says meanwhile: 5 quiet
    // callbacks are 50 ms of silence, even when they come over 0.3 s.
    if (!openCapture(1))
        return;
    gCapture.setSilenceThresholdDb(kThresholdDb);
    gCapture.setSilenceDuration(0.2f);
    gCapture.setSilenceDetection(true);
    for (int i = 0; i < 5; i++)
    {
        give(quiet, 1);
        std::this_thread::sleep_for(std::chrono::milliseconds(75));
    }
    CHECK(gEvents.empty(), "%zu events after 50 ms of silence given over 0.3 s", gEvents.size());
    gCapture.dispose();

    // A level that comes back before silenceDuration: no silence started, so
    // none ends. The silence after it waits its whole time.
    if (!openCapture(1))
        return;
    gCapture.setSilenceThresholdDb(kThresholdDb);
    gCapture.setSilenceDuration(0.2f);
    gCapture.setSilenceDetection(true);
    give(loud, 10);
    give(quiet, 12);
    give(loud, 10);
    CHECK(gEvents.empty(), "%zu events for 0.12 s under the threshold, 0.2 s to wait%s", gEvents.size(),
          !gEvents.empty() && !gEvents[0].silent ? ": a sound, with no silence before it" : "");
    gEvents.clear();
    const int waited = give(quiet, 100, true);
    CHECK(gEvents.size() == 1 && gEvents[0].silent && waitedRight(waited),
          "after a short silence: %zu events, the silence %d callbacks after the audio went quiet", gEvents.size(),
          waited);
    give(loud, 10);
    CHECK(gEvents.size() == 2 && !gEvents[1].silent, "%zu events after a silence and a sound, expected 2",
          gEvents.size());
    give(loud, 10);
    give(quiet, 3);
    give(loud, 10);
    CHECK(gEvents.size() == 2, "%zu events after one silence and its sound, expected 2", gEvents.size());
    gCapture.dispose();

    // A silence that was reported ends at the next sound, also when a longer
    // silenceDuration was set while it lasted.
    if (!openCapture(1))
        return;
    gCapture.setSilenceThresholdDb(kThresholdDb);
    gCapture.setSilenceDuration(0.05f);
    gCapture.setSilenceDetection(true);
    give(quiet, 100, true);
    CHECK(gEvents.size() == 1 && gEvents[0].silent, "%zu events for a silence of 0.05 s", gEvents.size());
    gCapture.setSilenceDuration(5.0f);
    give(loud, 10);
    CHECK(gEvents.size() == 2 && !gEvents[1].silent, "%zu events: the silence did not end at the sound",
          gEvents.size());
    gCapture.dispose();
}

static void testLevel()
{
    if (!openCapture(2))
        return;
    gCapture.setSilenceThresholdDb(kThresholdDb);
    gCapture.setSilenceDuration(0.0f);
    gCapture.setSilenceDetection(true);

    // Each callback is silent in its first half and loud in its second.
    std::vector<float> buffer((size_t)kFrames * 2, 0.0f);
    for (size_t i = buffer.size() / 2; i < buffer.size(); i++)
        buffer[i] = 0.5f;
    for (int i = 0; i < 20; i++)
    {
        std::vector<float> copy = buffer;
        data_callback(&gDevice, nullptr, copy.data(), kFrames);
    }
    const float db = gCapture.getVolumeDb();
    gCapture.dispose();

    // Half of the samples at 0.5: a mean square of 0.125.
    const float expected = 10.0f * std::log10(0.125f);
    CHECK(std::fabs(db - expected) < 0.5f, "level %.2f dB, expected %.2f", db, expected);
    CHECK(gEvents.empty(), "%zu silence events for a callback that is half loud", gEvents.size());
}

// setSecondsOfAudioToWriteBefore() is reached from Dart with any double:
// a value that does not fit the frames of the buffer was cast out of range,
// and asked for gigabytes. Run with ASAN_OPTIONS=max_allocation_size_mb, so
// that an allocation of that kind fails the test.
static void testSeconds()
{
    if (!openCapture(2))
        return;
    const float max = Capture::kMaxSecondsOfAudioToWriteBefore;
    gCapture.setSecondsOfAudioToWriteBefore(1.5f);
    CHECK(gCapture.secondsOfAudioToWriteBefore == 1.5f, "1.5 s: %f", gCapture.secondsOfAudioToWriteBefore);
    const float ignored[] = {std::numeric_limits<float>::quiet_NaN(),
                             std::numeric_limits<float>::infinity(),
                             -std::numeric_limits<float>::infinity()};
    for (const float value : ignored)
    {
        gCapture.setSecondsOfAudioToWriteBefore(value);
        CHECK(gCapture.secondsOfAudioToWriteBefore == 1.5f, "%f changed the seconds to %f", value,
              gCapture.secondsOfAudioToWriteBefore);
    }
    gCapture.setSecondsOfAudioToWriteBefore(-3.0f);
    CHECK(gCapture.secondsOfAudioToWriteBefore == 0.0f, "-3 s: %f", gCapture.secondsOfAudioToWriteBefore);
    const float huge[] = {100000.0f, 1e30f, std::numeric_limits<float>::max()};
    for (const float value : huge)
    {
        gCapture.setSecondsOfAudioToWriteBefore(value);
        CHECK(gCapture.secondsOfAudioToWriteBefore == max, "%g s: %f", value,
              gCapture.secondsOfAudioToWriteBefore);
    }
    // The buffer of the maximum works: a recording keeps and writes with it.
    gCapture.setSecondsOfAudioToWriteBefore(0.0f);
    gCapture.dispose();
}

// What the test does to the recording before a callback of recordPhases().
enum class Action
{
    stop,         // stopRecording(), and no more callbacks
    pause,        // setPauseRecording(true)
    resume,       // setPauseRecording(false)
    sameSeconds,  // setSecondsOfAudioToWriteBefore() with the same value
    detectionOff, // setSilenceDetection(false)
    reopen,       // the device closed and opened again, as setLoopback() does
};

struct Phases
{
    int format = 0; // 0 WAV, 1 Ogg Opus
    int channels = 2;
    float secondsBefore = 5.0f;
    std::vector<std::pair<bool, long>> runs; // loud or not, callbacks
    std::vector<std::pair<long, Action>> actions;
};

// Records the runs of [p] with silence detection, the actions applied before
// their callbacks. Gives the path of the file, the samples it must hold, and
// the most the file grew by in one callback.
static bool recordPhases(const Phases &p, std::string &path, std::vector<float> &expected, long &maxGrowth)
{
    if (!openCapture(p.channels))
        return false;
    path = gDirectory + (p.format == 1 ? "/recording_test_phases.opus" : "/recording_test_phases.wav");
    std::remove(path.c_str());
    gCapture.setSilenceThresholdDb(kThresholdDb);
    gCapture.setSilenceDuration(0.0f);
    gCapture.setSilenceDetection(true);
    gCapture.setSecondsOfAudioToWriteBefore(p.secondsBefore);
    if (gCapture.startRecording(path.c_str(), (RecordingFormat)p.format) != captureNoError)
    {
        CHECK(false, "the recording did not start");
        return false;
    }

    std::vector<bool> loud;
    for (const auto &run : p.runs)
        loud.insert(loud.end(), run.second, run.first);
    const long total = (long)loud.size();
    std::vector<std::vector<float>> given;
    std::vector<bool> paused(total, false), detecting(total, true), reopened(total, false);
    bool isPaused = false, isDetecting = true;
    long k = 0, end = total;
    maxGrowth = 0;
    auto fileSize = [&path]() {
        struct stat info;
        return stat(path.c_str(), &info) == 0 ? (long)info.st_size : 0L;
    };
    for (gCallback = 0; gCallback < total; gCallback++)
    {
        bool stop = false;
        for (const auto &action : p.actions)
        {
            if (action.first != gCallback)
                continue;
            switch (action.second)
            {
            case Action::stop: stop = true; break;
            case Action::pause: gCapture.setPauseRecording(true); isPaused = true; break;
            case Action::resume: gCapture.setPauseRecording(false); isPaused = false; break;
            case Action::sameSeconds: gCapture.setSecondsOfAudioToWriteBefore(p.secondsBefore); break;
            case Action::detectionOff: gCapture.setSilenceDetection(false); isDetecting = false; break;
            case Action::reopen:
                CHECK(gCapture.reinitDevice() == captureNoError, "the device did not open again");
                reopened[gCallback] = true;
                break;
            }
        }
        if (stop)
        {
            end = gCallback;
            break;
        }
        paused[gCallback] = isPaused;
        detecting[gCallback] = isDetecting;
        std::vector<float> buffer((size_t)kFrames * p.channels);
        for (auto &v : buffer)
            v = sample(k++, loud[gCallback]);
        given.push_back(buffer);
        // What the callback writes. A pause, a stop or new seconds write
        // what is owed on the thread that calls them.
        const long before = fileSize();
        data_callback(&gDevice, nullptr, buffer.data(), kFrames);
        maxGrowth = std::max(maxGrowth, fileSize() - before);
    }
    gCapture.stopRecording();
    gCapture.dispose();

    // A callback is in a silence from the one that reported it to the one
    // that reported the sound. A silence that ends gives its last seconds,
    // up to the size of the buffer; the sound gives everything, except
    // while paused. A silence that ends with no sound, because the detection
    // is turned off or starts again with the device, gives nothing.
    std::vector<bool> silent(end, false);
    bool now = false;
    size_t e = 0;
    for (long c = 0; c < end; c++)
    {
        if (reopened[c])
            now = false;
        while (e < gEvents.size() && gEvents[e].callback <= c)
            now = gEvents[e++].silent;
        silent[c] = now && detecting[c];
    }
    const size_t capacity = (size_t)((double)gCapture.secondsOfAudioToWriteBefore * kRate) * p.channels;
    expected.clear();
    std::vector<float> quiet;
    for (long c = 0; c < end; c++)
    {
        if (reopened[c] || !detecting[c])
            quiet.clear();
        if (silent[c])
        {
            if (!paused[c])
                quiet.insert(quiet.end(), given[c].begin(), given[c].end());
            continue;
        }
        if (!quiet.empty())
        {
            const size_t keep = std::min(quiet.size(), capacity);
            if (!paused[c])
                expected.insert(expected.end(), quiet.end() - keep, quiet.end());
            quiet.clear();
        }
        if (!paused[c])
            expected.insert(expected.end(), given[c].begin(), given[c].end());
    }
    return true;
}

static void checkPhases(const Phases &p, const char *what)
{
    std::string path;
    std::vector<float> expected;
    long maxGrowth = 0;
    if (!recordPhases(p, path, expected, maxGrowth))
        return;
    if (p.format == 1)
    {
        const OpusFile file = readOpus(path, p.channels);
        const long long frames = (long long)(expected.size() / p.channels);
        CHECK(file.valid && file.frames == frames, "%s: plays %lld frames, %lld recorded", what, file.frames, frames);
        return;
    }
    const std::vector<float> got = readWav(path);
    size_t different = 0;
    const size_t common = std::min(got.size(), expected.size());
    while (different < common && std::memcmp(&got[different], &expected[different], 4) == 0)
        different++;
    CHECK(got.size() == expected.size() && different == common,
          "%s: %zu frames in the file, %zu expected, first difference at frame %zu",
          what, got.size() / p.channels, expected.size() / p.channels, different / p.channels);
    // A callback writes its own frames and up to four callbacks' worth of
    // the seconds kept; the rest of the bound is room for the buffering of
    // the file. Written at once, 5 s of 2 channels are 1.9 MB.
    const long bound = 5L * kFrames * p.channels * 4 + 256 * 1024;
    CHECK(maxGrowth <= bound, "%s: the file grew by %ld bytes in one callback", what, maxGrowth);
}

static void testPreRoll()
{
    // 6 s of silence, more than the 5 s kept; 5 s are written in about 170
    // callbacks of 10 ms.
    const long soundAt = 606;
    Phases p;
    p.runs = {{true, 6}, {false, 600}, {true, 250}};
    checkPhases(p, "5 s kept");

    p.runs = {{true, 6}, {false, 600}, {true, 50}, {false, 100}, {true, 300}};
    checkPhases(p, "a silence before the 5 s kept are written");

    p.runs = {{true, 6}, {false, 600}, {true, 250}};
    p.actions = {{soundAt + 50, Action::stop}};
    checkPhases(p, "stopped before the 5 s kept are written");

    p.actions = {{soundAt + 30, Action::pause}, {soundAt + 60, Action::resume}};
    checkPhases(p, "paused before the 5 s kept are written");

    p.actions = {{soundAt + 30, Action::sameSeconds}};
    checkPhases(p, "the seconds set again before the 5 s kept are written");

    p.actions = {{soundAt + 30, Action::detectionOff}};
    checkPhases(p, "silence detection off before the 5 s kept are written");

    // The same with a second silence going on, which is kept behind the
    // seconds that are still being written.
    p.runs = {{true, 6}, {false, 600}, {true, 20}, {false, 60}, {true, 400}};
    p.actions = {{soundAt + 50, Action::detectionOff}};
    checkPhases(p, "silence detection off in a silence, before the 5 s kept are written");

    p.actions = {{soundAt + 50, Action::reopen}};
    checkPhases(p, "the device opened again in a silence, before the 5 s kept are written");

    p.actions = {{606 - 100, Action::detectionOff}};
    checkPhases(p, "silence detection off in a silence, nothing left to write");

    p.actions = {};
    p.secondsBefore = 1000.0f; // the maximum: the 6 s of silence
    checkPhases(p, "the most seconds");

    p.secondsBefore = 5.0f;
    p.format = 1;
    p.channels = 1;
    p.runs = {{true, 6}, {false, 600}, {true, 50}, {false, 100}, {true, 300}};
    checkPhases(p, "Opus, a silence before the 5 s kept are written");
}

// The chunks the stream delivered, in order. Freed as Dart frees them.
static std::vector<std::vector<unsigned char>> gChunks;

static void onChunk(const unsigned char *data, const int length)
{
    gChunks.emplace_back(data, data + length);
    std::free(const_cast<unsigned char *>(data));
}

// Gives [frames] frames of [channels] channels to the capture, in callbacks
// of at most [per] frames, and adds them to [given]: the loud samples of
// sample(), or a tone of 440 Hz for [tone] (Opus takes the DC away).
static void feedFrames(std::vector<float> &given, int channels, long frames, long &k,
                       long per = kFrames, bool tone = false)
{
    std::vector<float> buffer;
    while (frames > 0)
    {
        const long n = std::min(frames, per);
        buffer.resize((size_t)n * channels);
        for (long f = 0; f < n; f++, k++)
            for (int c = 0; c < channels; c++)
                buffer[(size_t)f * channels + c] =
                    tone ? 0.5f * std::sin(2.0f * 3.14159265f * 440.0f * (float)k / kRate)
                         : sample(k * channels + c, true);
        given.insert(given.end(), buffer.begin(), buffer.end());
        data_callback(&gDevice, nullptr, buffer.data(), (ma_uint32)n);
        frames -= n;
    }
}

// The samples of the PCM chunks delivered.
static std::vector<float> streamed()
{
    std::vector<float> all;
    for (const auto &chunk : gChunks)
    {
        const size_t n = chunk.size() / sizeof(float);
        const size_t at = all.size();
        all.resize(at + n);
        std::memcpy(all.data() + at, chunk.data(), n * sizeof(float));
    }
    return all;
}

static void testTail()
{
    const size_t chunkFrames = 2048; // STREAM_BUFFER_SIZE of src/capture.cpp
    for (const int channels : {1, 2})
    {
        if (!openCapture(channels))
            return;
        nativeStreamDataCallback = onChunk;
        const size_t frameBytes = sizeof(float) * channels;
        std::vector<float> given;
        long k = 0;

        // Three chunks and 1312 frames, which come when the streaming stops.
        gChunks.clear();
        gCapture.startStreamingData(streamingFormatPcm);
        feedFrames(given, channels, 3 * (long)chunkFrames + 1312, k);
        CHECK(gChunks.size() == 3, "%d ch: %zu chunks before the stop, not 3", channels, gChunks.size());
        gCapture.stopStreamingData();
        CHECK(gChunks.size() == 4, "%d ch: %zu chunks after the stop, not 4", channels, gChunks.size());
        for (size_t i = 0; i < gChunks.size(); i++)
            CHECK(gChunks[i].size() == (i < 3 ? chunkFrames : 1312) * frameBytes,
                  "%d ch: chunk %zu has %zu bytes", channels, i, gChunks[i].size());
        CHECK(streamed() == given, "%d ch: the chunks do not hold the frames given", channels);

        // A whole number of chunks: the stop sends no empty one.
        gChunks.clear();
        given.clear();
        gCapture.startStreamingData(streamingFormatPcm);
        feedFrames(given, channels, 2 * (long)chunkFrames, k, 1024);
        gCapture.stopStreamingData();
        CHECK(gChunks.size() == 2, "%d ch: %zu chunks for two chunks of frames", channels, gChunks.size());
        CHECK(streamed() == given, "%d ch: whole chunks: the frames differ", channels);

        // Started again while streaming: the rest of the first stream comes
        // before the chunks of the second.
        gChunks.clear();
        given.clear();
        gCapture.startStreamingData(streamingFormatPcm);
        feedFrames(given, channels, 1000, k);
        gCapture.startStreamingData(streamingFormatPcm);
        CHECK(gChunks.size() == 1 && gChunks[0].size() == 1000 * frameBytes,
              "%d ch: started again: %zu chunks, not the 1000 frames of the first stream", channels, gChunks.size());
        feedFrames(given, channels, (long)chunkFrames, k);
        gCapture.stopStreamingData();
        CHECK(gChunks.size() == 2 && gChunks[1].size() == chunkFrames * frameBytes,
              "%d ch: started again: %zu chunks at the end, not 2", channels, gChunks.size());
        CHECK(streamed() == given, "%d ch: started again: the frames differ", channels);

        // The device opened again, as setLoopback() does: the stream goes on
        // with it, and no chunk is cut short.
        gChunks.clear();
        given.clear();
        gCapture.startStreamingData(streamingFormatPcm);
        feedFrames(given, channels, 1000, k);
        gCapture.setLoopback(true);
        CHECK(gCapture.reinitDevice() == captureNoError, "%d ch: the device did not open again", channels);
        CHECK(gChunks.empty(), "%d ch: %zu chunks sent when the device was opened again", channels, gChunks.size());
        CHECK(gCapture.isStreamingData, "%d ch: the streaming ended when the device was opened again", channels);
        feedFrames(given, channels, (long)chunkFrames - 1000, k);
        gCapture.setLoopback(false);
        CHECK(gCapture.reinitDevice() == captureNoError, "%d ch: the device did not open a third time", channels);
        gCapture.stopStreamingData();
        CHECK(gChunks.size() == 1 && gChunks[0].size() == chunkFrames * frameBytes,
              "%d ch: device opened again: %zu chunks, not one whole one", channels, gChunks.size());
        CHECK(streamed() == given, "%d ch: device opened again: the frames differ", channels);

        // Opus: packets of 20 ms; the last ones come when the streaming
        // stops, with as much silence after the audio as the encoder is late,
        // so that a decoder gives the end of it.
        OpusEncoderPipeline probe;
        CHECK(probe.init(ma_format_f32, channels, kRate) == captureNoError, "%d ch: no Opus encoder", channels);
        const long lookahead = probe.lookahead();
        const long packetFrames = 960;
        const long fed = 7 * kFrames;
        gChunks.clear();
        given.clear();
        gCapture.startStreamingData(streamingFormatOpus);
        feedFrames(given, channels, fed, k, kFrames, true);
        CHECK((long)gChunks.size() == fed / packetFrames, "%d ch: %zu Opus packets before the stop", channels,
              gChunks.size());
        gCapture.stopStreamingData();
        const long packets = (fed + lookahead + packetFrames - 1) / packetFrames;
        CHECK((long)gChunks.size() == packets, "%d ch: %zu Opus packets after the stop, not %ld (lookahead %ld)",
              channels, gChunks.size(), packets, lookahead);
        int error = 0;
        OpusDecoder *decoder = opus_decoder_create(kRate, channels, &error);
        CHECK(decoder != nullptr, "%d ch: no Opus decoder", channels);
        std::vector<float> decoded;
        std::vector<float> frame((size_t)5760 * channels);
        bool valid = decoder != nullptr;
        for (const auto &chunk : gChunks)
        {
            if (chunk.size() < 5)
            {
                valid = false;
                continue;
            }
            const uint32_t length = chunk[0] | (chunk[1] << 8) | (chunk[2] << 16) | ((uint32_t)chunk[3] << 24);
            const int n = length + 4 == chunk.size() && decoder != nullptr
                              ? opus_decode_float(decoder, chunk.data() + 4, (opus_int32)length, frame.data(), 5760, 0)
                              : -1;
            if (n != packetFrames)
            {
                valid = false;
                continue;
            }
            for (int i = 0; i < n; i++)
                decoded.push_back(frame[(size_t)i * channels]);
        }
        if (decoder != nullptr)
            opus_decoder_destroy(decoder);
        CHECK(valid, "%d ch: an Opus packet without its length, or one that does not decode to 20 ms", channels);
        // The last 10 ms of the tone, where a decoder gives them.
        double energy = 0;
        long counted = 0;
        for (long i = lookahead + fed - kFrames; i < lookahead + fed && i < (long)decoded.size(); i++, counted++)
            energy += (double)decoded[(size_t)i] * decoded[(size_t)i];
        CHECK(counted == kFrames && std::sqrt(energy / kFrames) > 0.1,
              "%d ch: the end of the tone is not in the Opus stream (%ld frames, RMS %.3f)", channels, counted,
              counted > 0 ? std::sqrt(energy / counted) : 0.0);

        gCapture.dispose();
        nativeStreamDataCallback = nullptr;
    }
}

int main(int argc, char **argv)
{
    if (argc < 2)
    {
        std::fprintf(stderr, "usage: recording_test <output directory> [case]\n");
        return 2;
    }
    gDirectory = argv[1];
    const struct
    {
        const char *name;
        void (*run)();
    } cases[] = {
        {"wav", testWav},
        {"opus", testOpus},
        {"start", testStart},
        {"open", testOpen},
        {"pause", testPause},
        {"restart", testRestart},
        {"device", testDevice},
        {"silence", testSilence},
        {"level", testLevel},
        {"seconds", testSeconds},
        {"preroll", testPreRoll},
        {"tail", testTail},
    };
    const char *only = argc > 2 ? argv[2] : nullptr;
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
