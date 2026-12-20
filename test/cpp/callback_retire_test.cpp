// Retiring the Dart callbacks while the Analyzer worker runs.
//
// One thread plays the audio thread and feeds the Analyzer; the main thread
// registers a visualization callback, enables the visualization, waits a
// random time, and retires the callbacks, again and again. The retirement
// used to stop the analyzer while it held the callback gate, and the worker
// waits for that gate before each packet: both threads then waited forever.
//
// usage: callback_retire_test <engine|all|finalizer|concurrent> <iterations>
//                             <feed period, us> <seed>
//   engine      flutter_recorder_clearDartCallbackRegistrationsForEngine
//   all         flutter_recorder_clearDartCallbackRegistrations
//   finalizer   flutter_recorder_retireDartCallbacksFinalizer
//   concurrent  the engine form, with another thread stopping and starting
//               the visualization at the same time (the Dart thread)
// exit 0: done; 1: wrong state; 2: no progress for 5 s (a deadlock).
//
// Built by test/callback_retire_test.dart. By hand, from the package root,
// see test/helpers/native_harness.dart for the flags.
#include "plugin_harness.h"

#include <cstring>
#include <vector>

namespace {

constexpr int64_t kEngine = 7;
constexpr int kWindow = 8192; // the largest: the worker computes longest
constexpr int kChannels = 8;

std::atomic<long> gDelivered{0};

void onVisualization(int, const float **wave, int, const float **, int) {
  gDelivered.fetch_add(1);
  // The packet is the receiver's, as for recorder_io.dart.
  flutter_recorder_nativeFree(const_cast<float **>(wave));
}

CaptureErrors enable() {
  return Analyzer::instance().setVisualizationEnabled(
      true, kWindow, VISUALIZATION_WAVE_AND_FFT, VISUALIZATION_CHANNEL_ALL,
      kChannels);
}

} // namespace

int main(int argc, char **argv) {
  if (argc < 5) {
    std::fprintf(stderr, "usage: %s <mode> <iterations> <feedUs> <seed>\n", argv[0]);
    return 64;
  }
  const char *mode = argv[1];
  const int iterations = std::atoi(argv[2]);
  const long feedUs = std::atol(argv[3]);
  harness::Random random(static_cast<unsigned>(std::atoi(argv[4])));
  const bool concurrent = std::strcmp(mode, "concurrent") == 0;

  std::atomic<bool> run{true};
  std::atomic<long> progress{0};
  harness::Watchdog watchdog(progress, 5, 2, "retiring the callbacks");

  // The audio thread: what data_callback() does with each f32 block.
  std::thread audio([&] {
    std::vector<float> block(static_cast<size_t>(harness::kFrames) * kChannels);
    for (size_t i = 0; i < block.size(); i++) {
      block[i] = 0.25f * static_cast<float>((i * 7919) % 200) / 100.0f - 0.25f;
    }
    while (run.load()) {
      Analyzer::instance().onAudioData(block.data(), harness::kFrames, kChannels);
      harness::sleepUs(feedUs);
    }
  });

  // The Dart thread, in the concurrent mode: stop() and
  // setVisualizationEnabled() while the platform thread retires.
  std::thread dart;
  if (concurrent) {
    dart = std::thread([&] {
      harness::Random r(12345);
      while (run.load()) {
        if (r.next() % 2 == 0) {
          Analyzer::instance().setVisualizationEnabled(false);
        } else {
          enable();
        }
        harness::sleepUs(r.between(500, 5000));
      }
    });
  }

  int status = 0;
  for (int i = 0; i < iterations && status == 0; i++) {
    progress.store(i);
    flutter_recorder_setDartVisualizationCallbackForEngine(onVisualization, kEngine);
    if (enable() != captureNoError) {
      std::printf("FAIL: the visualization could not be enabled\n");
      status = 1;
      break;
    }
    harness::sleepUs(random.between(2000, 20000));

    if (std::strcmp(mode, "all") == 0) {
      flutter_recorder_clearDartCallbackRegistrations();
    } else if (std::strcmp(mode, "finalizer") == 0) {
      flutter_recorder_retireDartCallbacksFinalizer(
          reinterpret_cast<void *>(static_cast<intptr_t>(kEngine)));
    } else if (!flutter_recorder_clearDartCallbackRegistrationsForEngine(kEngine)) {
      std::printf("FAIL: engine %lld did not own the registration\n",
                  static_cast<long long>(kEngine));
      status = 1;
    }
    // Retiring the callbacks stops the visualization. Not checked in the
    // concurrent mode, where the other thread may have enabled it again.
    if (!concurrent && Analyzer::instance().isVisualizationEnabled()) {
      std::printf("FAIL: the visualization is still enabled after the retirement\n");
      status = 1;
    }
  }
  progress.store(iterations + 1);
  run.store(false);
  audio.join();
  if (dart.joinable()) dart.join();
  Analyzer::instance().setVisualizationEnabled(false);

  if (status == 0) {
    std::printf("%s: %d retirements, %ld packets delivered\n", mode, iterations,
                gDelivered.load());
  }
  return status;
}
