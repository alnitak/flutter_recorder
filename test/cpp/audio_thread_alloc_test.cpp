// What the audio thread allocates.
//
// The real data_callback() is called with 1024-frame blocks on this thread,
// one scenario at a time, and every allocation this thread makes inside it
// is counted: on macOS with libmalloc's malloc_logger hook, on Linux (glibc)
// by interposing malloc and its family; operator new goes through malloc on
// both. Each scenario is set up on this thread, as the control calls do,
// and measured from its first callback: what a filter or a writer prepares
// at its first callback is allocated on the audio thread too. Expected: no
// allocation, except the block handed to Dart for each stream chunk (Dart
// frees it later): a streaming scenario may allocate one block per chunk
// delivered, and nothing else.
//
// usage: audio_thread_alloc_test <scenario|all> <folder>
//   nothing autogain echo echo_reference wav opus preroll_wav preroll_opus
//   silence visualization stream_pcm stream_opus
// exit 0: no unexpected allocation; 1: some; 64: usage.
//
// Built by test/capture_threading_test.dart, without sanitizers (they
// replace the allocator). By hand, from the package root, see
// test/helpers/native_harness.dart for the flags.
#include "plugin_harness.h"

#include <cerrno>
#include <cmath>
#include <cstring>
#include <functional>
#include <pthread.h>
#include <string>
#include <vector>

namespace counter {

std::atomic<bool> on{false};
pthread_t thread;
std::atomic<long> allocations{0};
std::atomic<long> bytes{0};

inline void count(size_t size) {
  if (on.load(std::memory_order_relaxed) && pthread_equal(pthread_self(), thread)) {
    allocations.fetch_add(1, std::memory_order_relaxed);
    bytes.fetch_add(static_cast<long>(size), std::memory_order_relaxed);
  }
}

} // namespace counter

#if defined(__APPLE__)
extern "C" {
typedef void(malloc_logger_t)(uint32_t type, uintptr_t arg1, uintptr_t arg2,
                              uintptr_t arg3, uintptr_t result,
                              uint32_t num_hot_frames_to_skip);
extern malloc_logger_t *malloc_logger;
}

namespace {
// type: 2 allocates, 4 frees; a realloc is both, with its size in arg3.
void logger(uint32_t type, uintptr_t, uintptr_t arg2, uintptr_t arg3, uintptr_t,
            uint32_t) {
  if (type & 2) counter::count((type & 4) ? arg3 : arg2);
}
} // namespace
#elif defined(__linux__)
extern "C" {
void *__libc_malloc(size_t);
void *__libc_calloc(size_t, size_t);
void *__libc_realloc(void *, size_t);
void *__libc_memalign(size_t, size_t);
void __libc_free(void *);

void *malloc(size_t size) {
  counter::count(size);
  return __libc_malloc(size);
}
void *calloc(size_t count, size_t size) {
  counter::count(count * size);
  return __libc_calloc(count, size);
}
void *realloc(void *pointer, size_t size) {
  counter::count(size);
  return __libc_realloc(pointer, size);
}
void free(void *pointer) { __libc_free(pointer); }
void *memalign(size_t alignment, size_t size) {
  counter::count(size);
  return __libc_memalign(alignment, size);
}
void *aligned_alloc(size_t alignment, size_t size) {
  counter::count(size);
  return __libc_memalign(alignment, size);
}
int posix_memalign(void **out, size_t alignment, size_t size) {
  counter::count(size);
  void *pointer = __libc_memalign(alignment, size);
  if (pointer == nullptr) return ENOMEM;
  *out = pointer;
  return 0;
}
}
#else
#error "audio_thread_alloc_test counts allocations on macOS and Linux only"
#endif

namespace {

constexpr int64_t kEngine = 7;
constexpr int kRate = 48000;
constexpr int kChannels = 2;

std::atomic<long> gChunks{0};

void onSilence(bool, float) {}

void onStream(const unsigned char *data, const int) {
  gChunks.fetch_add(1);
  flutter_recorder_nativeFree(const_cast<unsigned char *>(data));
}

void onVisualization(int, const float **wave, int, const float **, int) {
  flutter_recorder_nativeFree(const_cast<float **>(wave));
}

std::vector<float> gSound;
std::vector<float> gQuiet;
std::vector<float> gReference;
ma_device *gDevice = nullptr;
std::vector<float> gWork;

/// One callback with [input], counted when [counted].
void callback(const std::vector<float> &input, bool counted) {
  gWork = input; // the filters change the block in place
  counter::on.store(counted);
  data_callback(gDevice, nullptr, gWork.data(), harness::kFrames);
  counter::on.store(false);
}

bool open() {
  // The filters and the silence options outlive deinit().
  flutter_recorder_deinit();
  flutter_recorder_removeFilter(autogain);
  flutter_recorder_removeFilter(echoCancellation);
  flutter_recorder_setSilenceDetection(false);
  flutter_recorder_setSecondsOfAudioToWriteBefore(0.0f);
  flutter_recorder_prepareEngineInit(kEngine);
  if (flutter_recorder_init(-1, pcm_f32, kRate, kChannels, 0, 0) !=
      captureNoError) {
    std::printf("FAIL: init\n");
    return false;
  }
  flutter_recorder_setDartEventCallbackForEngine(onSilence, onStream, kEngine);
  flutter_recorder_setDartVisualizationCallbackForEngine(onVisualization,
                                                         kEngine);
  gDevice = harness::fakeDevice(kRate);
  return true;
}

struct Scenario {
  const char *name;
  /// Opens what the scenario measures.
  std::function<void(const std::string &folder)> setUp;
  /// The block of callback [i] of the measured run.
  std::function<const std::vector<float> &(int i)> input;
  /// Called before each callback, on this thread, not counted.
  std::function<void()> before;
  int callbacks;
  bool streams;
};

const std::vector<float> &sound(int) { return gSound; }

void noop() {}

/// Silence, then sound: the audio kept from before the sound is written over
/// the callbacks that follow it.
const std::vector<float> &silenceThenSound(int i) {
  return i < 40 ? gQuiet : gSound;
}

void preroll(const std::string &path, int format) {
  flutter_recorder_setSilenceDetection(true);
  flutter_recorder_setSilenceThresholdDb(-40.0f);
  flutter_recorder_setSilenceDuration(0.1f);
  flutter_recorder_setSecondsOfAudioToWriteBefore(1.0f);
  flutter_recorder_startRecording(path.c_str(), format);
}

std::vector<Scenario> scenarios() {
  auto feed = [] {
    flutter_recorder_feedPlaybackData(gReference.data(), harness::kFrames,
                                      kChannels, pcm_f32);
  };
  return {
      {"nothing", [](const std::string &) {}, sound, noop, 200, false},
      {"autogain",
       [](const std::string &) { flutter_recorder_addFilter(autogain); },
       sound, noop, 200, false},
      {"echo",
       [](const std::string &) { flutter_recorder_addFilter(echoCancellation); },
       sound, noop, 200, false},
      {"echo_reference",
       [](const std::string &) { flutter_recorder_addFilter(echoCancellation); },
       sound, feed, 200, false},
      {"wav",
       [](const std::string &folder) {
         flutter_recorder_startRecording((folder + "/a.wav").c_str(),
                                         recordingFormatWav);
       },
       sound, noop, 200, false},
      {"opus",
       [](const std::string &folder) {
         flutter_recorder_startRecording((folder + "/a.opus").c_str(),
                                         recordingFormatOpusOgg);
       },
       sound, noop, 200, false},
      {"preroll_wav",
       [](const std::string &folder) {
         preroll(folder + "/p.wav", recordingFormatWav);
       },
       silenceThenSound, noop, 120, false},
      {"preroll_opus",
       [](const std::string &folder) {
         preroll(folder + "/p.opus", recordingFormatOpusOgg);
       },
       silenceThenSound, noop, 120, false},
      {"silence",
       [](const std::string &) { flutter_recorder_setSilenceDetection(true); },
       silenceThenSound, noop, 120, false},
      {"visualization",
       [](const std::string &) {
         flutter_recorder_setVisualizationEnabled(
             true, 256, VISUALIZATION_WAVE_AND_FFT, VISUALIZATION_CHANNEL_ALL);
       },
       sound, noop, 200, false},
      {"stream_pcm",
       [](const std::string &) {
         flutter_recorder_startStreamingData(streamingFormatPcm);
       },
       sound, noop, 200, true},
      {"stream_opus",
       [](const std::string &) {
         flutter_recorder_startStreamingData(streamingFormatOpus);
       },
       sound, noop, 200, true},
  };
}

bool run(const Scenario &scenario, const std::string &folder) {
  if (!open()) return false;
  scenario.setUp(folder);
  counter::allocations.store(0);
  counter::bytes.store(0);
  gChunks.store(0);
  for (int i = 0; i < scenario.callbacks; i++) {
    scenario.before();
    callback(scenario.input(i), true);
  }
  const long allocations = counter::allocations.load();
  const long bytes = counter::bytes.load();
  const long chunks = gChunks.load();
  flutter_recorder_deinit();

  // A streaming scenario allocates the block of each chunk it delivers.
  const long unexpected = scenario.streams ? allocations - chunks : allocations;
  std::printf("%-14s %4d callbacks: %5ld allocations, %8ld bytes", scenario.name,
              scenario.callbacks, allocations, bytes);
  if (scenario.streams) std::printf(", %ld chunks delivered", chunks);
  std::printf("%s\n", unexpected == 0 ? "" : "  FAIL");
  if (scenario.streams && chunks == 0) {
    std::printf("FAIL: %s delivered no chunk\n", scenario.name);
    return false;
  }
  return unexpected == 0;
}

} // namespace

int main(int argc, char **argv) {
  if (argc < 3) {
    std::fprintf(stderr, "usage: %s <scenario|all> <folder>\n", argv[0]);
    return 64;
  }
  const std::string which = argv[1];
  const std::string folder = argv[2];
  setvbuf(stdout, nullptr, _IONBF, 0);

  gSound.resize(static_cast<size_t>(harness::kFrames) * kChannels);
  for (size_t i = 0; i < gSound.size(); i++) {
    gSound[i] = 0.3f * std::sin(0.03f * static_cast<float>(i));
  }
  gQuiet.assign(gSound.size(), 0.0f);
  gReference.assign(gSound.size(), 0.1f);
  gWork.reserve(gSound.size());

  counter::thread = pthread_self();
#if defined(__APPLE__)
  malloc_logger = logger;
#endif

  bool ok = true;
  bool found = false;
  for (const Scenario &scenario : scenarios()) {
    if (which != "all" && which != scenario.name) continue;
    found = true;
    ok = run(scenario, folder) && ok;
  }
  if (!found) {
    std::fprintf(stderr, "unknown scenario %s\n", which.c_str());
    return 64;
  }
  return ok ? 0 : 1;
}
