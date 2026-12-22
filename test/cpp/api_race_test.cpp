// The audio callback against the exported API.
//
// One thread calls the real data_callback() in a loop, as miniaudio's device
// thread does, alternating half a second of tone and half of silence so that
// the silence detection changes state; now and then it also reports a device
// notification, as miniaudio does from its own thread. The main thread calls
// the exported C API, as the Dart isolate (or the platform thread) does. Run
// it under ThreadSanitizer: any report is a failure. Under AddressSanitizer it
// checks that every stream chunk is freed, and with the function that
// matches its allocation.
//
// usage: api_race_test <callbacks|stream|record|filters|viz> <seconds> <folder>
// The main thread goes on past <seconds> until it has made kMinRounds rounds
// (a sanitizer build on a slow machine is slow), for at most kMaxSeconds.
//   callbacks  register and retire the Dart callbacks while streaming, with
//              silence detection on (a hot restart, an engine that goes away)
//   stream     start and stop the streaming, PCM and Opus
//   record     start, pause and stop WAV and Ogg Opus recordings, with the
//              silence options changing in between
//   filters    add, set and remove the filters, feed playback data
//   viz        enable the visualization with other window sizes, kinds and
//              channels, and disable it; the audio thread is not paced, so it
//              comes round the analyzer's ring while the worker reads it. The
//              signal is a ramp: a window that mixes two laps is reported.
// exit 0: done; 1: wrong result; 2: no progress for 10 s; 64: usage.
//
// Built by test/capture_threading_test.dart. By hand, from the package root,
// see test/helpers/native_harness.dart for the flags.
#include "plugin_harness.h"

#include <cmath>
#include <cstring>
#include <string>
#include <vector>

namespace {

constexpr int64_t kEngine = 7;
constexpr int kRate = 48000;
constexpr int kChannels = 2;

std::atomic<long> gStream{0};
std::atomic<long> gSilence{0};
std::atomic<long> gNotification{0};
std::atomic<long> gViz{0};
std::atomic<long> gTorn{0};

// The ramp of the viz scenario: frame n of the audio thread is
// (n mod 65536) / 65536 on every channel, a value a float holds exactly.
constexpr float kRampStep = 1.0f / 65536.0f;

void onSilence(bool, float) { gSilence.fetch_add(1); }

void onStream(const unsigned char *data, const int) {
  gStream.fetch_add(1);
  // What recorder_io.dart does once it has copied the chunk.
  flutter_recorder_nativeFree(const_cast<unsigned char *>(data));
}

void onNotification(int) { gNotification.fetch_add(1); }

void onVisualization(int channels, const float **wave, int waveSamples,
                     const float **, int) {
  gViz.fetch_add(1);
  for (int c = 0; c < channels; c++) {
    if (wave[c] == nullptr) continue;
    for (int i = 1; i < waveSamples; i++) {
      const float step = wave[c][i] - wave[c][i - 1];
      if (std::fabs(step - kRampStep) > 1e-6f &&
          std::fabs(step - (kRampStep - 1.0f)) > 1e-6f) {
        gTorn.fetch_add(1);
        break;
      }
    }
  }
  // The packet is the receiver's, as for recorder_io.dart.
  flutter_recorder_nativeFree(const_cast<float **>(wave));
}

void registerCallbacks() {
  flutter_recorder_setDartEventCallbackForEngine(onSilence, onStream, kEngine);
  flutter_recorder_setDartDeviceNotificationCallbackForEngine(onNotification,
                                                              kEngine);
  flutter_recorder_setDartVisualizationCallbackForEngine(onVisualization,
                                                         kEngine);
}

} // namespace

int main(int argc, char **argv) {
  if (argc < 4) {
    std::fprintf(stderr, "usage: %s <scenario> <seconds> <folder>\n", argv[0]);
    return 64;
  }
  const std::string scenario = argv[1];
  const double seconds = std::atof(argv[2]);
  const std::string folder = argv[3];
  if (scenario != "callbacks" && scenario != "stream" &&
      scenario != "record" && scenario != "filters" && scenario != "viz") {
    std::fprintf(stderr, "unknown scenario %s\n", scenario.c_str());
    return 64;
  }

  flutter_recorder_prepareEngineInit(kEngine);
  if (flutter_recorder_init(-1, pcm_f32, kRate, kChannels, 0, 0) !=
      captureNoError) {
    std::printf("FAIL: init\n");
    return 1;
  }
  registerCallbacks();
  ma_device *device = harness::fakeDevice(kRate);

  std::atomic<bool> run{true};
  std::atomic<long> progress{0};
  harness::Watchdog watchdog(progress, 10, 2, scenario.c_str());

  std::thread audio([&] {
    std::vector<float> tone(static_cast<size_t>(harness::kFrames) * kChannels);
    std::vector<float> quiet(tone.size(), 0.0f);
    std::vector<float> block(tone.size());
    for (size_t i = 0; i < tone.size(); i++) {
      tone[i] = 0.5f * std::sin(0.05f * static_cast<float>(i));
    }
    ma_device_notification notification;
    std::memset(&notification, 0, sizeof(notification));
    notification.type = ma_device_notification_type_rerouted;
    const bool ramp = scenario == "viz";
    unsigned frame = 0;
    for (long n = 0; run.load(std::memory_order_relaxed); n++) {
      if (ramp) {
        for (int i = 0; i < harness::kFrames; i++, frame++) {
          const float value = static_cast<float>(frame & 0xFFFF) * kRampStep;
          for (int c = 0; c < kChannels; c++) block[i * kChannels + c] = value;
        }
      } else {
        const std::vector<float> &source = (n / 24) % 2 == 0 ? tone : quiet;
        std::memcpy(block.data(), source.data(), block.size() * sizeof(float));
      }
      data_callback(device, nullptr, block.data(), harness::kFrames);
      // Not in the viz scenario: a notification passes the callback gate,
      // whose shared lock takes a mutex inside, and for ThreadSanitizer that
      // orders the worker's reads before the audio thread's next writes.
      if (!ramp && n % 16 == 0) Capture::notification_callback(&notification);
    }
  });

  std::vector<float> playback(480 * kChannels, 0.1f);
  // Enough rounds to have raced, whatever the speed of the build: on until
  // kMinRounds past <seconds>, up to kMaxSeconds.
  constexpr long kMinRounds = 10;
  constexpr double kMaxSeconds = 60;
  long rounds = 0;
  const auto start = std::chrono::steady_clock::now();
  const auto end = start + std::chrono::duration<double>(seconds);
  const auto limit = start + std::chrono::duration<double>(kMaxSeconds);
  for (;; rounds++) {
    const auto now = std::chrono::steady_clock::now();
    if ((now >= end && rounds >= kMinRounds) || now >= limit)
      break;
    progress.store(rounds);
    if (scenario == "callbacks") {
      flutter_recorder_startStreamingData(rounds % 4 == 3 ? streamingFormatOpus
                                                          : streamingFormatPcm);
      flutter_recorder_setSilenceDetection(true);
      flutter_recorder_setSilenceThresholdDb(-30);
      flutter_recorder_setSilenceDuration(0.05f);
      harness::sleepUs(300);
      // A hot restart, or the engine going away, then the next isolate.
      switch (rounds % 3) {
        case 0: flutter_recorder_clearDartCallbackRegistrationsForEngine(kEngine); break;
        case 1: flutter_recorder_clearDartCallbackRegistrations(); break;
        default:
          flutter_recorder_retireDartCallbacksFinalizer(
              reinterpret_cast<void *>(static_cast<intptr_t>(kEngine)));
          break;
      }
      harness::sleepUs(300);
      registerCallbacks();
    } else if (scenario == "stream") {
      flutter_recorder_startStreamingData(rounds % 2 ? streamingFormatPcm
                                                     : streamingFormatOpus);
      harness::sleepUs(500);
      flutter_recorder_stopStreamingData();
    } else if (scenario == "record") {
      flutter_recorder_setSilenceDetection(rounds % 3 != 0);
      flutter_recorder_setSilenceThresholdDb(-30);
      flutter_recorder_setSilenceDuration(0.02f);
      flutter_recorder_setSecondsOfAudioToWriteBefore(rounds % 4 ? 0.05f : 0.0f);
      const bool wav = rounds % 2 != 0;
      const std::string path = folder + (wav ? "/r.wav" : "/r.opus");
      flutter_recorder_startRecording(
          path.c_str(), wav ? recordingFormatWav : recordingFormatOpusOgg);
      harness::sleepUs(400);
      flutter_recorder_setPauseRecording(true);
      flutter_recorder_setPauseRecording(false);
      float db;
      flutter_recorder_getVolumeDb(&db);
      harness::sleepUs(400);
      flutter_recorder_stopRecording();
    } else if (scenario == "viz") {
      static const int sizes[] = {128, 256, 1024, 8192};
      flutter_recorder_setVisualizationEnabled(
          true, sizes[rounds % 4], static_cast<int>(rounds % 3),
          rounds % 2 ? VISUALIZATION_CHANNEL_MERGED : VISUALIZATION_CHANNEL_ALL);
      flutter_recorder_setFftSmoothing(0.5f, 0.1f);
      flutter_recorder_setFftDecibelRange(-90, -20);
      harness::sleepUs(20000);
      if (rounds % 2) flutter_recorder_setVisualizationEnabled(false, 0, 0, 0);
    } else {
      flutter_recorder_addFilter(autogain);
      flutter_recorder_addFilter(echoCancellation);
      flutter_recorder_setFilterParams(autogain, 0, 0.2f + 0.01f * (rounds % 10));
      flutter_recorder_setFilterParams(echoCancellation, 0,
                                       100.0f + (rounds % 5) * 20.0f);
      flutter_recorder_feedPlaybackData(playback.data(), 480, kChannels, pcm_f32);
      (void)flutter_recorder_getFilterParams(autogain, 0);
      (void)flutter_recorder_isFilterActive(autogain);
      harness::sleepUs(300);
      flutter_recorder_removeFilter(rounds % 2 ? autogain : echoCancellation);
      flutter_recorder_removeFilter(rounds % 2 ? echoCancellation : autogain);
    }
  }
  run.store(false);
  audio.join();

  flutter_recorder_setVisualizationEnabled(false, 0, 0, 0);
  flutter_recorder_stopStreamingData();
  flutter_recorder_stopRecording();
  flutter_recorder_deinit();
  flutter_recorder_clearDartCallbackRegistrations();

  std::printf("%s: %ld rounds, %ld stream, %ld silence, %ld notification, "
              "%ld visualization events, %ld torn windows\n",
              scenario.c_str(), rounds, gStream.load(), gSilence.load(),
              gNotification.load(), gViz.load(), gTorn.load());
  if (rounds < kMinRounds) {
    std::printf("FAIL: too few rounds in %.0f s\n", kMaxSeconds);
    return 1;
  }
  const bool streams = scenario == "callbacks" || scenario == "stream";
  if (streams && gStream.load() == 0) {
    std::printf("FAIL: no stream chunk was delivered\n");
    return 1;
  }
  if (scenario == "callbacks" && (gSilence.load() == 0 || gNotification.load() == 0)) {
    std::printf("FAIL: no silence or notification event was delivered\n");
    return 1;
  }
  if (scenario == "viz" && gViz.load() == 0) {
    std::printf("FAIL: no visualization packet was delivered\n");
    return 1;
  }
  if (gTorn.load() != 0) {
    std::printf("FAIL: a window mixed samples of two laps of the ring\n");
    return 1;
  }
  return 0;
}
