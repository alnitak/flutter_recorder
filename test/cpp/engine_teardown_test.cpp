// An engine torn down while the next one initializes the recorder.
//
// Engine A owns the recorder and captures (the null device has a real
// thread). It is destroyed: its plugin class requests the teardown, which
// runs flutter_recorder_deinit() on a thread of its own. Engine B then
// initializes the recorder at once, or after a short random delay, as
// RecorderFfi.init() does, and starts it; in the "dart" form it first finds
// the device still initialized and deinitializes it, as Recorder.init() does.
// The teardown of A must not touch the device of B: B's recorder stays
// initialized, and nothing aborts or hangs. Then the roles swap.
//
// usage: engine_teardown_test <plain|dart|viz> <iterations> <max delay, us>
//                             <seed>
//   plain  B calls prepareEngineInit, init and start
//   dart   B calls what Recorder.init() calls when it finds the device
//          initialized first: retire all, stop, deinit
//   viz    plain, with the visualization on in A
// exit 0: done; 1: init failed; 3: B's device was disposed by A's teardown;
// 2: no progress for 10 s (a hang). An assertion of miniaudio aborts.
//
// Built by test/engine_teardown_test.dart. By hand, from the package root,
// see test/helpers/native_harness.dart for the flags.
#include "plugin_harness.h"

#include <cstring>

namespace {

void onVisualization(int, const float **wave, int, const float **, int) {
  flutter_recorder_nativeFree(const_cast<float **>(wave));
}

} // namespace

int main(int argc, char **argv) {
  if (argc < 5) {
    std::fprintf(stderr, "usage: %s <mode> <iterations> <maxDelayUs> <seed>\n",
                 argv[0]);
    return 64;
  }
  const char *mode = argv[1];
  const int iterations = std::atoi(argv[2]);
  const long maxDelayUs = std::atol(argv[3]);
  harness::Random random(static_cast<unsigned>(std::atoi(argv[4])));
  const bool dart = std::strcmp(mode, "dart") == 0;
  const bool viz = std::strcmp(mode, "viz") == 0;
  setvbuf(stdout, nullptr, _IONBF, 0);

  std::atomic<long> progress{0};
  harness::Watchdog watchdog(progress, 10, 2, "an engine torn down");

  int64_t owner = 7;
  flutter_recorder_prepareEngineInit(owner);
  if (flutter_recorder_init(-1, pcm_f32, 48000, 2, 0, 0) != captureNoError) {
    std::printf("FAIL: the first init\n");
    return 1;
  }
  flutter_recorder_start();

  for (int i = 0; i < iterations; i++) {
    progress.store(i);
    if (viz) {
      flutter_recorder_setDartVisualizationCallbackForEngine(onVisualization,
                                                             owner);
      flutter_recorder_setVisualizationEnabled(true, 1024,
                                               VISUALIZATION_WAVE_AND_FFT,
                                               VISUALIZATION_CHANNEL_ALL);
    }

    // The owner is destroyed: Android onDetachedFromEngine, iOS detach,
    // macOS dealloc.
    if (!flutter_recorder_requestEngineTeardownForEngine(owner)) {
      std::printf("FAIL: the teardown of engine %lld was refused\n",
                  static_cast<long long>(owner));
      return 1;
    }
    const long delay = maxDelayUs > 0 ? random.between(0, maxDelayUs) : 0;
    if (delay > 0) harness::sleepUs(delay);

    // The next engine.
    owner = owner == 7 ? 8 : 7;
    if (dart && flutter_recorder_isInited()) {
      flutter_recorder_clearDartCallbackRegistrations();
      flutter_recorder_stopRecording();
      flutter_recorder_stopStreamingData();
      flutter_recorder_stop();
      flutter_recorder_deinit();
    }
    flutter_recorder_prepareEngineInit(owner);
    const CaptureErrors error =
        flutter_recorder_init(-1, pcm_f32, 48000, 2, 0, 0);
    if (error != captureNoError) {
      std::printf("FAIL: init of engine %lld at step %d: %d\n",
                  static_cast<long long>(owner), i, error);
      return 1;
    }
    flutter_recorder_start();

    // Long enough for a teardown that was still to come to have run.
    harness::sleepUs(random.between(0, 2000));
    if (!flutter_recorder_isInited()) {
      std::printf("FAIL: the device of engine %lld was disposed by the "
                  "teardown of the previous one, at step %d\n",
                  static_cast<long long>(owner), i);
      return 3;
    }
  }

  flutter_recorder_setVisualizationEnabled(false, 0, 0, 0);
  flutter_recorder_stop();
  flutter_recorder_deinit();
  std::printf("%s: %d engines torn down\n", mode, iterations);
  return 0;
}
