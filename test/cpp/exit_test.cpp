// The process ends while the recorder is initialized, without deinit(): an
// app that quits (on macOS when its last window is closed), or dart:io
// exit(). The static objects of the plugin are destroyed then, while the
// device may still call data_callback() on its own thread (the null device
// has a real one). The process must end normally, and a WAV recording that
// was still open must be closed: the Dart test reads its header.
//
// usage: exit_test <inited|capturing> <folder>
//   inited     init, then return from main
//   capturing  init and start, with AutoGain, the visualization, PCM
//              streaming, silence detection and a WAV recording to
//              <folder>/exit.wav; return from main 300 ms later
// exit 0: the process ended normally; 1: a call failed; 64: usage. A crash
// or an abort at exit is another exit code; a hang is killed by the Dart
// test.
//
// Built by test/exit_test.dart. By hand, from the package root, see
// test/helpers/native_harness.dart for the flags.
#include "plugin_harness.h"

#include <string>

namespace {

constexpr int64_t kEngine = 7;
constexpr int kRate = 48000;
constexpr int kChannels = 2;

void onSilence(bool, float) {}

void onStream(const unsigned char *data, const int) {
  // What recorder_io.dart does once it has copied the chunk.
  flutter_recorder_nativeFree(const_cast<unsigned char *>(data));
}

void onVisualization(int, const float **wave, int, const float **, int) {
  flutter_recorder_nativeFree(const_cast<float **>(wave));
}

} // namespace

int main(int argc, char **argv) {
  if (argc < 3) {
    std::fprintf(stderr, "usage: %s <inited|capturing> <folder>\n", argv[0]);
    return 64;
  }
  const std::string mode = argv[1];
  const std::string folder = argv[2];
  if (mode != "inited" && mode != "capturing") {
    std::fprintf(stderr, "unknown mode %s\n", mode.c_str());
    return 64;
  }

  flutter_recorder_prepareEngineInit(kEngine);
  if (flutter_recorder_init(-1, pcm_f32, kRate, kChannels, 0, 0) !=
      captureNoError) {
    std::printf("FAIL: init\n");
    return 1;
  }
  flutter_recorder_setDartEventCallbackForEngine(onSilence, onStream, kEngine);
  flutter_recorder_setDartVisualizationCallbackForEngine(onVisualization,
                                                         kEngine);

  if (mode == "capturing") {
    flutter_recorder_start();
    if (flutter_recorder_addFilter(autogain) != captureNoError ||
        flutter_recorder_setVisualizationEnabled(
            true, 256, 0, VISUALIZATION_CHANNEL_ALL) != captureNoError) {
      std::printf("FAIL: filter or visualization\n");
      return 1;
    }
    flutter_recorder_startStreamingData(streamingFormatPcm);
    flutter_recorder_setSilenceDetection(true);
    const std::string path = folder + "/exit.wav";
    if (flutter_recorder_startRecording(path.c_str(), recordingFormatWav) !=
        captureNoError) {
      std::printf("FAIL: startRecording\n");
      return 1;
    }
    harness::sleepUs(300000);
  }

  std::printf("returning from main\n");
  std::fflush(stdout);
  return 0;
}
