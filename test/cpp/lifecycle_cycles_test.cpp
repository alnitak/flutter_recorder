// Whole init / use / deinit cycles, with the real thread of miniaudio's null
// device calling data_callback(): everything the API offers is started and
// stopped in each cycle. What a cycle leaves behind shows as heap that grows
// from cycle to cycle, and as a leak at exit (leaks --atExit on macOS,
// LeakSanitizer on Linux).
//
// Each cycle: init; the callbacks registered for an engine; the device list
// and the filter parameter names, freed; start; silence detection with a
// pre-roll; PCM streaming; the visualization, whose packets are read and
// freed; AutoGain and echo cancellation, with a playback reference; a WAV
// recording, then an Ogg Opus one with Opus streaming; the callbacks retired
// while streaming (the chunks of that moment are the trampoline's to free)
// and registered again; loopback on and off (the device opened again);
// everything stopped; deinit; the callbacks retired.
//
// usage: lifecycle_cycles_test <cycles> <folder> [nofree]
//   nofree  keeps the stream chunks instead of freeing them: the control run,
//           whose leaks a leak detector must see.
// Prints "heap after cycle <n>: <bytes>" after cycles 1, 5, 10, 15, 20... and
// the last (bytes in use: malloc_zone_statistics on macOS, mallinfo2 on
// Linux; -1 elsewhere).
// exit 0: done; 1: a call failed; 2: a visualization packet was malformed;
// 3: a hang; 64: usage.
//
// Built by test/lifecycle_test.dart. By hand, from the package root, see
// test/helpers/native_harness.dart for the flags.
#include "plugin_harness.h"

#include <cmath>
#include <cstring>
#include <string>
#include <vector>

#if defined(__APPLE__)
#include <malloc/malloc.h>
#elif defined(__GLIBC__)
#include <malloc.h>
#endif

namespace {

constexpr int64_t kEngine = 7;
constexpr int kRate = 48000;
constexpr int kChannels = 2;

std::atomic<long> gProgress{0};
std::atomic<long> gChunks{0};
std::atomic<long> gSilence{0};
std::atomic<long> gPackets{0};
std::atomic<bool> gBadPacket{false};
bool gFree = true;

void onSilence(bool, float) { gSilence++; }

void onStream(const unsigned char *data, const int length) {
  gChunks++;
  // Read it, as recorder_io.dart copies it, then free it.
  volatile unsigned char sink = 0;
  for (int i = 0; i < length; i += 512)
    sink = sink ^ data[i];
  (void)sink;
  if (gFree)
    flutter_recorder_nativeFree(const_cast<unsigned char *>(data));
}

// Reads every sample of the packet, then frees it (dartVisualizationCallback_t
// in src/enums.h): the block is the receiver's, valid after the call.
void onVisualization(int channels, const float **wave, int waveSamples,
                     const float **fft, int fftSamples) {
  gPackets++;
  if (wave == nullptr || channels < 1 || channels > Analyzer::kMaxChannels) {
    gBadPacket = true;
    return;
  }
  float sum = 0;
  for (int c = 0; c < channels; c++) {
    if (waveSamples > 0 && wave[c] != nullptr)
      for (int i = 0; i < waveSamples; i++)
        sum += wave[c][i];
    if (fftSamples > 0 && fft != nullptr && fft[c] != nullptr)
      for (int i = 0; i < fftSamples; i++)
        sum += fft[c][i];
  }
  if (!std::isfinite(sum))
    gBadPacket = true;
  flutter_recorder_nativeFree(const_cast<float **>(wave));
}

void onNotification(int) {}

long long heapInUse() {
#if defined(__APPLE__)
  malloc_statistics_t stats;
  malloc_zone_statistics(nullptr, &stats);
  return static_cast<long long>(stats.size_in_use);
#elif defined(__GLIBC__) && (__GLIBC__ > 2 || __GLIBC_MINOR__ >= 33)
  return static_cast<long long>(mallinfo2().uordblks);
#else
  return -1;
#endif
}

void registerCallbacks() {
  flutter_recorder_setDartEventCallbackForEngine(onSilence, onStream, kEngine);
  flutter_recorder_setDartVisualizationCallbackForEngine(onVisualization,
                                                         kEngine);
  flutter_recorder_setDartDeviceNotificationCallbackForEngine(onNotification,
                                                              kEngine);
}

// What recorder_io.dart does for listCaptureDevices().
void listDevices() {
  constexpr int kCapacity = 16;
  char *names[kCapacity];
  int *ids[kCapacity];
  int *defaults[kCapacity];
  int count = 0;
  flutter_recorder_listCaptureDevices(names, ids, defaults, &count, kCapacity);
  flutter_recorder_freeListCaptureDevices(names, ids, defaults, count);
}

// What recorder_io.dart does for getFilterParamNames().
void paramNames(RecorderFilterType filter) {
  constexpr int kCapacity = 32;
  char *names[kCapacity];
  int count = 0;
  flutter_recorder_getFilterParamNames(filter, names, &count, kCapacity);
  for (int i = 0; i < count; i++)
    flutter_recorder_nativeFree(names[i]);
}

void step() { gProgress++; }

bool cycle(const std::string &folder, const std::vector<float> &reference) {
  flutter_recorder_prepareEngineInit(kEngine);
  if (flutter_recorder_init(-1, pcm_f32, kRate, kChannels, 0, 0) !=
      captureNoError)
    return false;
  registerCallbacks();
  listDevices();
  paramNames(autogain);
  paramNames(echoCancellation);
  step();

  if (flutter_recorder_start() != captureNoError)
    return false;
  flutter_recorder_setSilenceDetection(true);
  flutter_recorder_setSilenceThresholdDb(-30);
  flutter_recorder_setSilenceDuration(0.02f);
  flutter_recorder_setSecondsOfAudioToWriteBefore(0.05f);
  flutter_recorder_startStreamingData(streamingFormatPcm);
  if (flutter_recorder_setVisualizationEnabled(
          true, 256, VISUALIZATION_WAVE_AND_FFT, VISUALIZATION_CHANNEL_ALL) !=
      captureNoError)
    return false;
  if (flutter_recorder_addFilter(autogain) != captureNoError ||
      flutter_recorder_addFilter(echoCancellation) != captureNoError)
    return false;
  flutter_recorder_feedPlaybackData(reference.data(),
                                    reference.size() / kChannels, kChannels,
                                    pcm_f32);
  if (flutter_recorder_startRecording((folder + "/cycle.wav").c_str(),
                                      recordingFormatWav) != captureNoError)
    return false;
  harness::sleepUs(70000);
  step();

  if (flutter_recorder_startRecording((folder + "/cycle.opus").c_str(),
                                      recordingFormatOpusOgg) != captureNoError)
    return false;
  flutter_recorder_startStreamingData(streamingFormatOpus);
  harness::sleepUs(50000);
  // Retired while streaming: the chunks of the next callbacks find no
  // callable, and their trampoline frees them (M4).
  flutter_recorder_clearDartCallbackRegistrationsForEngine(kEngine);
  harness::sleepUs(50000);
  registerCallbacks();
  flutter_recorder_setVisualizationEnabled(
      true, 512, VISUALIZATION_FFT, VISUALIZATION_CHANNEL_MERGED);
  harness::sleepUs(30000);
  flutter_recorder_setPauseRecording(true);
  flutter_recorder_setPauseRecording(false);
  flutter_recorder_stopRecording();
  step();

  flutter_recorder_setLoopback(true); // opens the device again, as duplex
  harness::sleepUs(30000);
  flutter_recorder_setLoopback(false);
  step();

  flutter_recorder_removeFilter(autogain);
  flutter_recorder_removeFilter(echoCancellation);
  flutter_recorder_setVisualizationEnabled(false, 0, VISUALIZATION_WAVE, 0);
  flutter_recorder_stopStreamingData();
  flutter_recorder_setSilenceDetection(false);
  flutter_recorder_setSecondsOfAudioToWriteBefore(0);
  flutter_recorder_stop();
  flutter_recorder_deinit();
  flutter_recorder_clearDartCallbackRegistrations();
  step();
  return true;
}

} // namespace

int main(int argc, char **argv) {
  if (argc < 3 || atoi(argv[1]) < 1) {
    std::printf("usage: lifecycle_cycles_test <cycles> <folder> [nofree]\n");
    return 64;
  }
  const int cycles = atoi(argv[1]);
  const std::string folder = argv[2];
  gFree = !(argc > 3 && std::strcmp(argv[3], "nofree") == 0);
  setvbuf(stdout, nullptr, _IONBF, 0);

  std::vector<float> reference(480 * kChannels);
  for (size_t i = 0; i < reference.size(); i++)
    reference[i] = 0.1f * std::sin(static_cast<float>(i) * 0.05f);

  int code = 0;
  {
    harness::Watchdog watchdog(gProgress, 10, 3, "a cycle");
    for (int i = 1; i <= cycles; i++) {
      if (!cycle(folder, reference)) {
        std::printf("cycle %d: a call failed\n", i);
        code = 1;
        break;
      }
      if (i == 1 || i % 5 == 0 || i == cycles)
        std::printf("heap after cycle %d: %lld\n", i, heapInUse());
    }
  }
  if (code == 0 && gBadPacket) {
    std::printf("a visualization packet was malformed\n");
    code = 2;
  }
  std::printf("%d cycles: %ld stream chunks, %ld silence events, %ld "
              "visualization packets\n",
              cycles, gChunks.load(), gSilence.load(), gPackets.load());
  return code;
}
