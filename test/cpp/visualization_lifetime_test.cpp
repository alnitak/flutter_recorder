// The lifetime of a visualization packet.
//
// The Dart callback is a NativeCallable.listener: the native call only
// queues its arguments and returns, and the Dart function reads the packet
// later, from the event loop. This harness does the same: the callback queues
// the pointers, and they are read after a call that used to free the memory
// they point to: disabling the visualization, enabling it again with another
// window size, or flutter_recorder_stop(). Each packet is then freed with
// flutter_recorder_nativeFree, as recorder_io.dart does.
//
// usage: visualization_lifetime_test <off|resize|stop>
// exit 0: every queued packet was readable and held the signal fed; 1: not.
// Build it with AddressSanitizer (test/visualization_lifetime_test.dart):
// a packet that points to freed memory is a heap-use-after-free there, and on
// Linux LeakSanitizer reports a packet that is never freed.
#include "plugin_harness.h"

#include <cstring>
#include <mutex>
#include <vector>

namespace {

struct Packet {
  int channels;
  const float **wave;
  int waveSamples;
  const float **fft;
  int fftSamples;
};

std::mutex gQueueMutex;
std::vector<Packet> gQueue; // the isolate's event queue

void listener(int channels, const float **wave, int waveSamples,
              const float **fft, int fftSamples) {
  std::lock_guard<std::mutex> lock(gQueueMutex);
  gQueue.push_back({channels, wave, waveSamples, fft, fftSamples});
}

std::vector<Packet> takeQueue() {
  std::lock_guard<std::mutex> lock(gQueueMutex);
  std::vector<Packet> taken;
  taken.swap(gQueue);
  return taken;
}

constexpr float kSignal = 0.25f;

// What recorder_io.dart does with a packet: copy, then free.
bool readAndFree(const Packet &p) {
  bool ok = p.wave != nullptr && p.channels == 1;
  for (int c = 0; ok && c < p.channels; c++) {
    for (int i = 0; i < p.waveSamples; i++) {
      if (p.wave[c][i] != kSignal) {
        std::printf("FAIL: wave sample %d is %g, not %g\n", i, p.wave[c][i], kSignal);
        ok = false;
        break;
      }
    }
    for (int i = 0; ok && i < p.fftSamples; i++) {
      if (!(p.fft[c][i] >= 0.0f && p.fft[c][i] <= 1.0f)) {
        std::printf("FAIL: fft bin %d is %g\n", i, p.fft[c][i]);
        ok = false;
      }
    }
  }
  flutter_recorder_nativeFree(const_cast<float **>(p.wave));
  return ok;
}

} // namespace

int main(int argc, char **argv) {
  if (argc < 2) {
    std::fprintf(stderr, "usage: %s <off|resize|stop>\n", argv[0]);
    return 64;
  }
  const char *mode = argv[1];
  std::atomic<bool> run{true};
  std::thread audio([&] {
    std::vector<float> block(harness::kFrames, kSignal);
    while (run.load()) {
      Analyzer::instance().onAudioData(block.data(), harness::kFrames, 1);
      harness::sleepUs(500);
    }
  });

  flutter_recorder_setDartVisualizationCallback(listener);
  flutter_recorder_setVisualizationEnabled(true, 8192, VISUALIZATION_WAVE_AND_FFT,
                                           VISUALIZATION_CHANNEL_MERGED);
  // The isolate is busy in one task: packets queue up.
  harness::sleepUs(100000);
  // The task ends with one synchronous FFI call.
  if (std::strcmp(mode, "resize") == 0) {
    flutter_recorder_setVisualizationEnabled(true, 128, VISUALIZATION_WAVE_AND_FFT,
                                             VISUALIZATION_CHANNEL_MERGED);
  } else if (std::strcmp(mode, "stop") == 0) {
    flutter_recorder_stop();
  } else {
    flutter_recorder_setVisualizationEnabled(false, 0, 0, 0);
  }

  // Back in the event loop, the queued packets are delivered.
  const std::vector<Packet> pending = takeQueue();
  bool ok = !pending.empty();
  if (!ok) std::printf("FAIL: no packet was queued\n");
  for (const Packet &p : pending) ok = readAndFree(p) && ok;

  run.store(false);
  audio.join();
  flutter_recorder_setVisualizationEnabled(false, 0, 0, 0);
  for (const Packet &p : takeQueue()) ok = readAndFree(p) && ok;

  std::printf("%s: %zu queued packet(s) read after the call returned\n", mode,
              pending.size());
  return ok ? 0 : 1;
}
