#ifndef ANALYZER_H
#define ANALYZER_H

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

#include "dart_callback_gate.h"
#include "enums.h"
#include "miniaudio.h"
#include "pffft/pffft.h"

/// Audio visualizer and frequency analyzer backed by PFFFT and miniaudio.
///
/// Captures audio samples from the audio thread into a lock-free SPSC ring buffer,
/// applies windowing (Blackman), runs real FFT transforms via PFFFT on a dedicated
/// worker thread, applies frequency smoothing, and delivers each window to Dart.
///
/// Native platforms: each packet is a copy in a block of its own, which Dart
/// frees (see dartVisualizationCallback_t): Dart reads it after the call, when
/// the analyzer may already be stopped. Web: the FFT runs in the audio
/// callback and the main thread reads the analyzer's double buffers directly,
/// for as long as the run that sent them is the current one (isRun()).
class Analyzer {
 public:
  static constexpr int kMaxChannels = 8;
  static constexpr size_t kRingBufferSize = 65536;

  static Analyzer &instance();

  Analyzer();
  ~Analyzer();

  Analyzer(const Analyzer &) = delete;
  Analyzer &operator=(const Analyzer &) = delete;

  /// Start or stop visualization.
  ///
  /// Safe to call from several threads: the Dart thread, the platform thread
  /// and the finalizer (through the callback retirement), and the teardown
  /// thread all stop it. Never from the audio thread or the worker: stopping
  /// waits for both.
  ///
  /// [enabled] whether visualization is enabled.
  /// [windowSize] power of two from 128 to 8192 (default 256).
  /// [kind] wave only, FFT only, or wave and FFT.
  /// [channel] VISUALIZATION_CHANNEL_MERGED (-1), VISUALIZATION_CHANNEL_ALL (-2), or specific channel index.
  /// [captureChannels] active capture channel count of the recorder.
  CaptureErrors setVisualizationEnabled(
      bool enabled,
      int windowSize = 256,
      VisualizationKind kind = VISUALIZATION_WAVE_AND_FFT,
      int channel = VISUALIZATION_CHANNEL_MERGED,
      int captureChannels = 1);

  /// Stop the visualization, unless Dart callbacks are registered.
  ///
  /// For the thread that has retired the callbacks of an engine and released
  /// the callback gate: another engine may have registered its own since, and
  /// enabled the visualization. Not with the gate held, see
  /// setVisualizationEnabled().
  void disableIfRetired();

  /// True if visualization is currently active.
  bool isVisualizationEnabled() const;

  /// Set the FFT smoothing, each factor in [0.0, 1.0]: [decay] for a bin
  /// that falls, [attack] for a bin that rises. 0 follows the new magnitude
  /// at once, 1 never moves. With [attack] equal to [decay] this is the
  /// smoothing of the W3C Web Audio API AnalyserNode.
  ///
  /// A value outside the range is clamped. If either is NaN or infinite the
  /// call changes nothing.
  void setSmoothing(float decay, float attack = 0.0f);

  /// Set FFT decibel range [minDecibels, maxDecibels] for magnitude normalization.
  /// Conforms to W3C Web Audio API (default: minDecibels = -100.0f, maxDecibels = -30.0f).
  ///
  /// The call changes nothing if either is NaN or infinite, or if
  /// [minDecibels] is not below [maxDecibels].
  void setMinMaxDecibels(float minDecibels, float maxDecibels);

  /// Set the Dart notification callback.
  void setDataCallback(dartVisualizationCallback_t callback);

  /// Set the Dart notification callback scoped to a specific FlutterEngine.
  void setDataCallbackForEngine(dartVisualizationCallback_t callback, int64_t engine_id);

  /// Called from the audio thread for each captured block.
  void onAudioData(const float *data, unsigned int frames, int channels);

  /// Web only: claim the dispatch before a window is analyzed and sent to the
  /// main thread. While it is claimed nothing new is analyzed, so the window
  /// that was sent stays untouched until the main thread has read it.
  bool tryBeginDispatch() {
    bool expected = false;
    return m_dispatchInFlight.compare_exchange_strong(
        expected, true, std::memory_order_acq_rel);
  }

  /// Web only, on the main thread: whether the window sent by the run
  /// [serial] can still be read. False when the visualization has since been
  /// disabled or enabled again, and the buffers of that run freed with it.
  bool isRun(uint32_t serial) const {
    return m_running.load(std::memory_order_acquire) &&
           m_serial.load(std::memory_order_relaxed) == serial;
  }

  /// Web only, on the main thread: release the dispatch claimed by the run
  /// [serial], once its window has been delivered. A run that is over
  /// releases nothing: the claim may by now be the one of the next run.
  void finishDispatch(uint32_t serial) {
    if (isRun(serial)) {
      m_dispatchInFlight.store(false, std::memory_order_release);
    }
  }

  int windowSize() const { return m_windowSize; }
  VisualizationKind kind() const { return m_kind; }
  int channelSelection() const { return m_channelSelection; }

 private:
  void workerThreadFunc();
  bool processWindow(size_t readIdx, int nextPingPong);
  void computeFftMagnitudes(int channelIdx, int pingPong);
  void dispatchToDart(int pingPong);
  void cleanupBuffers();
  void disableLocked();

  // Held for the whole of setVisualizationEnabled() and disableIfRetired(),
  // so that two threads cannot start or stop the worker, or free the buffers,
  // at the same time. Never taken by the audio thread or the worker. Taken
  // before the callback gate, never with it held.
  std::mutex m_controlMutex;

  // m_running and m_inFlightAudioCallbacks are the handshake between
  // onAudioData() and disableLocked(): each thread writes one and then reads
  // the other, which needs sequentially consistent operations on both.
  std::atomic<bool> m_running{false};
  std::atomic<bool> m_shouldStop{false};
  // Web: see tryBeginDispatch().
  std::atomic<bool> m_dispatchInFlight{false};
  // Web: changes every time the visualization is enabled, see isRun().
  std::atomic<uint32_t> m_serial{0};
  std::atomic<int> m_inFlightAudioCallbacks{0};

  int m_windowSize{256};
  VisualizationKind m_kind{VISUALIZATION_WAVE_AND_FFT};
  int m_channelSelection{VISUALIZATION_CHANNEL_MERGED};
  int m_captureChannels{1};
  int m_activeChannels{1};
  // The smoothing of a bin that falls, and of a bin that rises.
  std::atomic<float> m_fftDecay{0.8f};
  std::atomic<float> m_fftAttack{0.0f};
  std::atomic<float> m_minDecibels{-100.0f};
  std::atomic<float> m_maxDecibels{-30.0f};

  // PFFFT setup and precomputed window table
  PFFFT_Setup *m_pffftSetup{nullptr};
  float *m_windowTable{nullptr};

  // Miniaudio channel converter for downmixing multi-channel to mono
  bool m_hasChannelConverter{false};
  ma_channel_converter m_channelConverter;
  std::vector<float> m_scratchConverted;

  // Lock-free ring buffer per channel: one writer (the audio thread), one
  // reader (the worker on native platforms). The writer does not wait for
  // the reader, so it can come round to a window while the worker copies
  // it. The samples are relaxed atomics, which makes that no data race, and
  // the reader tells a window that was written over by m_writeLimit, as in
  // a seqlock: the writer publishes the end of a block there before it
  // writes the block, then the block in m_writeIndex once written.
  std::unique_ptr<std::atomic<float>[]> m_ringBuffer[kMaxChannels];
  std::atomic<size_t> m_writeIndex{0};
  std::atomic<size_t> m_writeLimit{0};
  std::atomic<size_t> m_readIndex{0};

  // SIMD Aligned processing buffers (per active channel)
  float *m_windowedInput[kMaxChannels]{nullptr};
  float *m_fftOutput[kMaxChannels]{nullptr};
  float *m_fftWork[kMaxChannels]{nullptr};

  // Double-buffered export buffers to prevent tearing during asynchronous Dart delivery
  float *m_waveBuffers[kMaxChannels][2]{{nullptr, nullptr}};
  float *m_fftBuffers[kMaxChannels][2]{{nullptr, nullptr}};
  float *m_fftSmoothed[kMaxChannels]{nullptr};
  std::atomic<int> m_pingPongIndex{0};

  // Web only: the pointer arrays the main thread reads.
  const float *m_wavePtrsExport[kMaxChannels]{nullptr};
  const float *m_fftPtrsExport[kMaxChannels]{nullptr};

  std::atomic<uint64_t> m_callbackGeneration{dart_callbacks::kNoGeneration};
  std::atomic<dartVisualizationCallback_t> m_callback{nullptr};
  std::thread m_workerThread;
};

#endif // ANALYZER_H
