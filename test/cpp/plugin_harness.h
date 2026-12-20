// Shared by the C++ harnesses that link the whole plugin (see
// test/helpers/native_harness.dart): the C API, the audio callback and the
// global Capture, with miniaudio built with its null backend alone, so no
// device is opened by the OS and no microphone permission is asked.

#ifndef FLUTTER_RECORDER_TEST_PLUGIN_HARNESS_H
#define FLUTTER_RECORDER_TEST_PLUGIN_HARNESS_H

#include "miniaudio.h"

#include "analyzer.h"
#include "capture.h"
#include "engine_lifecycle.h"
#include "flutter_recorder.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <thread>

extern Capture &capture; // src/flutter_recorder.cpp
void data_callback(ma_device *pDevice, void *pOutput, const void *pInput,
                   ma_uint32 frameCount);

#if defined(__APPLE__)
// Defined in src/flutter_recorder_miniaudio_objc.mm, which is not linked here.
extern "C" int setIosAudioSessionPreset(int) { return 0; }
#endif

namespace harness {

/// The period Capture::init() asks miniaudio for.
constexpr int kFrames = 1024;

/// What data_callback() reads of the ma_device it is given.
inline ma_device *fakeDevice(int sampleRate) {
  static ma_device device;
  device.pUserData = &capture;
  device.sampleRate = sampleRate;
  return &device;
}

inline void sleepUs(long us) {
  std::this_thread::sleep_for(std::chrono::microseconds(us));
}

/// Ends the process with [exitCode] when [progress] does not move for
/// [seconds]: a hang becomes a failure the Dart test can report.
class Watchdog {
 public:
  Watchdog(const std::atomic<long> &progress, int seconds, int exitCode,
           const char *what)
      : mThread([this, &progress, seconds, exitCode, what] {
          long last = -1;
          int still = 0;
          while (mRun.load()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            const long now = progress.load();
            still = now == last ? still + 1 : 0;
            last = now;
            if (still >= seconds * 10) {
              std::printf("HANG: %s, no progress for %d s at step %ld\n", what,
                          seconds, now);
              std::fflush(stdout);
              std::_Exit(exitCode);
            }
          }
        }) {}

  ~Watchdog() {
    mRun.store(false);
    mThread.join();
  }

 private:
  std::atomic<bool> mRun{true};
  std::thread mThread;
};

/// A small linear congruential generator: the same sequence on every
/// platform, so a failure can be replayed with its seed.
class Random {
 public:
  explicit Random(unsigned seed) : mState(seed) {}
  unsigned next() {
    mState = mState * 1664525u + 1013904223u;
    return mState >> 8;
  }
  /// A value in [low, high].
  long between(long low, long high) {
    return low + static_cast<long>(next() % static_cast<unsigned>(high - low + 1));
  }

 private:
  unsigned mState;
};

} // namespace harness

#endif // FLUTTER_RECORDER_TEST_PLUGIN_HARNESS_H
