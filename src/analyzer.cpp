#include "analyzer.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>

#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#include <pthread.h>
#ifdef MA_ENABLE_AUDIO_WORKLETS
#include <emscripten/threading.h>
#include <emscripten/webaudio.h>
#endif
#endif

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

Analyzer &Analyzer::instance() {
  // Never destroyed. Built after the global Capture, a static instance would
  // be destroyed before it at exit, while the device can still call
  // onAudioData() and the closing of the device stops the visualization.
  static Analyzer *const instance = new Analyzer();
  return *instance;
}

namespace {

/// Writes [value] to a sample of the ring. Relaxed: the order is given by
/// the indices around the block (see Analyzer::m_ringBuffer).
inline void putSample(std::atomic<float> *ring, size_t index, float value) {
  ring[index & (Analyzer::kRingBufferSize - 1)].store(value,
                                                       std::memory_order_relaxed);
}

void clearRing(std::atomic<float> *ring) {
  for (size_t i = 0; i < Analyzer::kRingBufferSize; i++) {
    ring[i].store(0.0f, std::memory_order_relaxed);
  }
}

} // namespace

Analyzer::Analyzer() {
  for (int c = 0; c < kMaxChannels; c++) {
    m_ringBuffer[c].reset(new std::atomic<float>[kRingBufferSize]);
    clearRing(m_ringBuffer[c].get());
  }
}

Analyzer::~Analyzer() {
  setVisualizationEnabled(false);
}

bool Analyzer::isVisualizationEnabled() const {
  return m_running.load(std::memory_order_acquire);
}

void Analyzer::setSmoothing(float decay, float attack) {
  // A NaN would pass the clamps below, and once in the smoothed magnitudes it
  // stays there until the visualization is enabled again.
  if (!std::isfinite(decay) || !std::isfinite(attack)) return;
  if (decay < 0.0f) decay = 0.0f;
  if (decay > 1.0f) decay = 1.0f;
  if (attack < 0.0f) attack = 0.0f;
  if (attack > 1.0f) attack = 1.0f;
  m_fftDecay.store(decay, std::memory_order_relaxed);
  m_fftAttack.store(attack, std::memory_order_relaxed);
}

void Analyzer::setMinMaxDecibels(float minDecibels, float maxDecibels) {
  // An infinite range turns every bin into NaN: its inverse is zero, and it
  // multiplies an infinite distance from the minimum.
  if (!std::isfinite(minDecibels) || !std::isfinite(maxDecibels)) return;
  if (minDecibels < maxDecibels) {
    m_minDecibels.store(minDecibels, std::memory_order_relaxed);
    m_maxDecibels.store(maxDecibels, std::memory_order_relaxed);
  }
}

void Analyzer::setDataCallbackForEngine(dartVisualizationCallback_t callback, int64_t engine_id) {
  if (callback == nullptr) {
    m_callbackGeneration.store(dart_callbacks::kNoGeneration, std::memory_order_release);
    m_callback.store(nullptr, std::memory_order_release);
    return;
  }
  dart_callbacks::Registration registration;
  uint64_t gen = registration.claim(engine_id);
  m_callbackGeneration.store(gen, std::memory_order_release);
  m_callback.store(callback, std::memory_order_release);
}

void Analyzer::setDataCallback(dartVisualizationCallback_t callback) {
  setDataCallbackForEngine(callback, dart_callbacks::kNoEngineId);
}

CaptureErrors Analyzer::setVisualizationEnabled(
    bool enabled,
    int windowSize,
    VisualizationKind kind,
    int channel,
    int captureChannels) {
  std::lock_guard<std::mutex> lock(m_controlMutex);
  if (!enabled) {
    disableLocked();
    return captureNoError;
  }

  // Validate windowSize: must be power of two between 128 and 8192
  if (windowSize < 128 || windowSize > 8192 ||
      (windowSize & (windowSize - 1)) != 0) {
    return invalidArgs;
  }

  if (captureChannels <= 0 || captureChannels > kMaxChannels) {
    return invalidArgs;
  }

  // Stop previous instance if running
  disableLocked();

  m_windowSize = windowSize;
  m_kind = kind;
  m_channelSelection = channel;
  m_captureChannels = captureChannels;

  // Determine active channels count
  if (m_channelSelection == VISUALIZATION_CHANNEL_ALL) {
    m_activeChannels = m_captureChannels;
  } else {
    m_activeChannels = 1;
  }

  // Initialize miniaudio channel converter if needed (for downmixing multi-channel to mono)
  if (m_channelSelection == VISUALIZATION_CHANNEL_MERGED && m_captureChannels > 1) {
    ma_channel_converter_config config = ma_channel_converter_config_init(
        ma_format_f32,
        m_captureChannels,
        NULL,
        1,
        NULL,
        ma_channel_mix_mode_default);
    ma_result res = ma_channel_converter_init(&config, NULL, &m_channelConverter);
    if (res != MA_SUCCESS) {
      return captureInitFailed;
    }
    m_hasChannelConverter = true;
  } else {
    m_hasChannelConverter = false;
  }

  // Initialize PFFFT setup
  if (m_kind != VISUALIZATION_WAVE) {
    m_pffftSetup = pffft_new_setup(m_windowSize, PFFFT_REAL);
    if (m_pffftSetup == nullptr) {
      cleanupBuffers();
      return captureInitFailed;
    }

    // Precompute Blackman window table
    m_windowTable = static_cast<float *>(
        pffft_aligned_malloc(m_windowSize * sizeof(float)));
    if (m_windowTable == nullptr) {
      cleanupBuffers();
      return captureInitFailed;
    }

    const float alpha = 0.16f;
    const float a0 = 0.5f * (1.0f - alpha);
    const float a1 = 0.5f;
    const float a2 = 0.5f * alpha;
    const float denom = static_cast<float>(m_windowSize - 1);
    for (int i = 0; i < m_windowSize; i++) {
      m_windowTable[i] = a0 -
                         a1 * cosf(2.0f * static_cast<float>(M_PI) * static_cast<float>(i) / denom) +
                         a2 * cosf(4.0f * static_cast<float>(M_PI) * static_cast<float>(i) / denom);
    }
  }

  // Allocate per-channel processing and double-buffered export memory
  const size_t fftBins = static_cast<size_t>(m_windowSize / 2);
  for (int c = 0; c < m_activeChannels; c++) {
    clearRing(m_ringBuffer[c].get());

    for (int p = 0; p < 2; p++) {
      m_waveBuffers[c][p] = static_cast<float *>(
          pffft_aligned_malloc(m_windowSize * sizeof(float)));
      if (m_waveBuffers[c][p] == nullptr) {
        cleanupBuffers();
        return captureInitFailed;
      }
      std::memset(m_waveBuffers[c][p], 0, m_windowSize * sizeof(float));

      if (m_kind != VISUALIZATION_WAVE) {
        m_fftBuffers[c][p] = static_cast<float *>(
            pffft_aligned_malloc(fftBins * sizeof(float)));
        if (m_fftBuffers[c][p] == nullptr) {
          cleanupBuffers();
          return captureInitFailed;
        }
        std::memset(m_fftBuffers[c][p], 0, fftBins * sizeof(float));
      }
    }

    if (m_kind != VISUALIZATION_WAVE) {
      m_windowedInput[c] = static_cast<float *>(
          pffft_aligned_malloc(m_windowSize * sizeof(float)));
      m_fftOutput[c] = static_cast<float *>(
          pffft_aligned_malloc(m_windowSize * sizeof(float)));
      m_fftWork[c] = static_cast<float *>(
          pffft_aligned_malloc(m_windowSize * sizeof(float)));
      m_fftSmoothed[c] = static_cast<float *>(
          pffft_aligned_malloc(fftBins * sizeof(float)));

      if (!m_windowedInput[c] || !m_fftOutput[c] || !m_fftWork[c] || !m_fftSmoothed[c]) {
        cleanupBuffers();
        return captureInitFailed;
      }
      std::memset(m_fftSmoothed[c], 0, fftBins * sizeof(float));
    }
  }

  m_scratchConverted.reserve(8192);

  m_writeIndex.store(0, std::memory_order_relaxed);
  m_writeLimit.store(0, std::memory_order_relaxed);
  m_readIndex.store(0, std::memory_order_relaxed);
  m_pingPongIndex.store(0, std::memory_order_relaxed);
  m_shouldStop.store(false, std::memory_order_relaxed);
  m_dispatchInFlight.store(false, std::memory_order_relaxed);
  m_serial.fetch_add(1, std::memory_order_relaxed);
  m_running.store(true, std::memory_order_release);

#ifndef __EMSCRIPTEN__
  m_workerThread = std::thread(&Analyzer::workerThreadFunc, this);
#endif

  return captureNoError;
}

void Analyzer::disableIfRetired() {
  // An engine enables the visualization after it has registered, and enabling
  // waits for this lock: with no registration here, what runs is what the
  // retired one left.
  std::lock_guard<std::mutex> lock(m_controlMutex);
  if (dart_callbacks::currentGeneration() != dart_callbacks::kNoGeneration) {
    return;
  }
  disableLocked();
}

void Analyzer::disableLocked() {
  if (!m_running.load(std::memory_order_seq_cst)) {
    return;
  }
  m_running.store(false, std::memory_order_seq_cst);
  m_shouldStop.store(true, std::memory_order_release);
  m_dispatchInFlight.store(false, std::memory_order_release);

  if (m_workerThread.joinable()) {
    m_workerThread.join();
  }

  // An audio callback that saw m_running true has counted itself in before
  // reading it again: wait for it to leave before the buffers go.
  while (m_inFlightAudioCallbacks.load(std::memory_order_seq_cst) > 0) {
    std::this_thread::yield();
  }

  cleanupBuffers();
}

void Analyzer::cleanupBuffers() {
  if (m_pffftSetup != nullptr) {
    pffft_destroy_setup(m_pffftSetup);
    m_pffftSetup = nullptr;
  }

  if (m_windowTable != nullptr) {
    pffft_aligned_free(m_windowTable);
    m_windowTable = nullptr;
  }

  if (m_hasChannelConverter) {
    ma_channel_converter_uninit(&m_channelConverter, NULL);
    m_hasChannelConverter = false;
  }

  for (int c = 0; c < kMaxChannels; c++) {
    for (int p = 0; p < 2; p++) {
      if (m_waveBuffers[c][p] != nullptr) {
        pffft_aligned_free(m_waveBuffers[c][p]);
        m_waveBuffers[c][p] = nullptr;
      }
      if (m_fftBuffers[c][p] != nullptr) {
        pffft_aligned_free(m_fftBuffers[c][p]);
        m_fftBuffers[c][p] = nullptr;
      }
    }

    if (m_windowedInput[c] != nullptr) {
      pffft_aligned_free(m_windowedInput[c]);
      m_windowedInput[c] = nullptr;
    }
    if (m_fftOutput[c] != nullptr) {
      pffft_aligned_free(m_fftOutput[c]);
      m_fftOutput[c] = nullptr;
    }
    if (m_fftWork[c] != nullptr) {
      pffft_aligned_free(m_fftWork[c]);
      m_fftWork[c] = nullptr;
    }
    if (m_fftSmoothed[c] != nullptr) {
      pffft_aligned_free(m_fftSmoothed[c]);
      m_fftSmoothed[c] = nullptr;
    }
  }
}

void Analyzer::onAudioData(const float *data, unsigned int frames, int channels) {
  if (!m_running.load(std::memory_order_acquire) || data == nullptr ||
      frames == 0 || channels <= 0) {
    return;
  }

  m_inFlightAudioCallbacks.fetch_add(1, std::memory_order_seq_cst);
  if (!m_running.load(std::memory_order_seq_cst)) {
    m_inFlightAudioCallbacks.fetch_sub(1, std::memory_order_release);
    return;
  }

  const size_t writeIdx = m_writeIndex.load(std::memory_order_relaxed);
  // Announce the block before writing it: a reader that finds one of its
  // samples in a window finds this limit too (the fences pair up).
  m_writeLimit.store(writeIdx + frames, std::memory_order_relaxed);
  std::atomic_thread_fence(std::memory_order_release);

  if (m_channelSelection == VISUALIZATION_CHANNEL_MERGED) {
    // The converter reads m_captureChannels samples per frame, whatever the
    // block holds.
    if (channels > 1 && m_hasChannelConverter && channels == m_captureChannels) {
      if (m_scratchConverted.size() < frames) {
        m_scratchConverted.resize(frames);
      }
      ma_channel_converter_process_pcm_frames(
          &m_channelConverter, m_scratchConverted.data(), data, frames);
      for (unsigned int i = 0; i < frames; i++) {
        putSample(m_ringBuffer[0].get(), writeIdx + i, m_scratchConverted[i]);
      }
    } else if (channels > 1) {
      const float scale = 1.0f / static_cast<float>(channels);
      for (unsigned int i = 0; i < frames; i++) {
        float sum = 0.0f;
        for (int c = 0; c < channels; c++) {
          sum += data[i * channels + c];
        }
        putSample(m_ringBuffer[0].get(), writeIdx + i, sum * scale);
      }
    } else {
      for (unsigned int i = 0; i < frames; i++) {
        putSample(m_ringBuffer[0].get(), writeIdx + i, data[i]);
      }
    }
  } else if (m_channelSelection == VISUALIZATION_CHANNEL_ALL) {
    const int count = (channels < m_activeChannels) ? channels : m_activeChannels;
    for (int c = 0; c < count; c++) {
      for (unsigned int i = 0; i < frames; i++) {
        putSample(m_ringBuffer[c].get(), writeIdx + i, data[i * channels + c]);
      }
    }
  } else if (m_channelSelection >= 0) {
    const int targetCh = (m_channelSelection < channels) ? m_channelSelection : 0;
    for (unsigned int i = 0; i < frames; i++) {
      putSample(m_ringBuffer[0].get(), writeIdx + i, data[i * channels + targetCh]);
    }
  }

  m_writeIndex.store(writeIdx + frames, std::memory_order_release);

#ifdef __EMSCRIPTEN__
  const size_t totalWritten = writeIdx + frames;
  if (totalWritten >= static_cast<size_t>(m_windowSize)) {
    // Not while the main thread still has the last window to read.
    if (tryBeginDispatch()) {
      const size_t targetReadIdx = totalWritten - m_windowSize;
      const int pingPong = m_pingPongIndex.load(std::memory_order_relaxed);
      const int nextPingPong = 1 - pingPong;
      processWindow(targetReadIdx, nextPingPong);
      m_pingPongIndex.store(nextPingPong, std::memory_order_release);
      m_readIndex.store(totalWritten, std::memory_order_release);
      dispatchToDart(nextPingPong);
    }
  }
#endif

  m_inFlightAudioCallbacks.fetch_sub(1, std::memory_order_release);
}

void Analyzer::workerThreadFunc() {
  while (!m_shouldStop.load(std::memory_order_relaxed)) {
    const size_t writeIdx = m_writeIndex.load(std::memory_order_acquire);
    const size_t readIdx = m_readIndex.load(std::memory_order_relaxed);
    const size_t available = writeIdx - readIdx;

    if (available < static_cast<size_t>(m_windowSize)) {
      std::this_thread::sleep_for(std::chrono::milliseconds(3));
      continue;
    }

    // Always inspect the latest window so visualization stays in sync with real-time audio
    const size_t targetReadIdx = writeIdx - m_windowSize;

    const int pingPong = m_pingPongIndex.load(std::memory_order_relaxed);
    const int nextPingPong = 1 - pingPong;

    // The audio thread came round to the window while it was copied: take
    // the latest window again.
    if (!processWindow(targetReadIdx, nextPingPong)) {
      continue;
    }

    m_pingPongIndex.store(nextPingPong, std::memory_order_release);
    m_readIndex.store(writeIdx, std::memory_order_release);

    dispatchToDart(nextPingPong);

    // Throttle worker thread to ~60-100 fps (12 ms) to match display refresh and avoid Dart event queue pressure
    std::this_thread::sleep_for(std::chrono::milliseconds(12));
  }
}

/// Copies the window that starts at [readIdx] out of the ring into the
/// buffers of [nextPingPong], and computes its FFT. Returns false, with the
/// FFT state untouched, when the audio thread wrote over part of the window
/// during the copy.
bool Analyzer::processWindow(size_t readIdx, int nextPingPong) {
  for (int c = 0; c < m_activeChannels; c++) {
    const std::atomic<float> *ring = m_ringBuffer[c].get();
    float *wave = m_waveBuffers[c][nextPingPong];
    for (int i = 0; i < m_windowSize; i++) {
      wave[i] = ring[(readIdx + i) & (kRingBufferSize - 1)].load(
          std::memory_order_relaxed);
    }
  }
  // A sample of a block written after the copy started brings the limit
  // published before that block (seqlock). The window is intact while no
  // block has reached kRingBufferSize past its start.
  std::atomic_thread_fence(std::memory_order_acquire);
  if (m_writeLimit.load(std::memory_order_relaxed) - readIdx > kRingBufferSize) {
    return false;
  }

  for (int c = 0; c < m_activeChannels; c++) {
    // If FFT is enabled, compute real forward transform and magnitudes
    if (m_kind != VISUALIZATION_WAVE && m_pffftSetup != nullptr && m_windowTable != nullptr) {
      for (int i = 0; i < m_windowSize; i++) {
        m_windowedInput[c][i] =
            m_waveBuffers[c][nextPingPong][i] * m_windowTable[i];
      }

      pffft_transform_ordered(
          m_pffftSetup,
          m_windowedInput[c],
          m_fftOutput[c],
          m_fftWork[c],
          PFFFT_FORWARD);

      computeFftMagnitudes(c, nextPingPong);
    }
  }
  return true;
}

/// Computes FFT magnitudes normalized to [0.0, 1.0] conforming to the
/// W3C Web Audio API specification for AnalyserNode:
/// - FFT Windowing and Smoothing over Time:
///   https://www.w3.org/TR/webaudio/#fft-windowing-and-smoothing-over-time
/// - AnalyserNode.getByteFrequencyData:
///   https://www.w3.org/TR/webaudio/#dom-analysernode-getbytefrequencydata
///
/// Algorithm:
/// 1. Normalized linear DFT magnitude: |X[k]| = sqrt(real^2 + imag^2) / N
///    (for DC bin 0: |X[0]| = |real[0]| / N).
/// 2. Temporal smoothing on linear magnitude:
///    X_smoothed[k] = tau * X_smoothed_prev[k] + (1 - tau) * |X[k]|
///    where tau is the attack for a bin that rises and the decay for a bin
///    that falls. The W3C smoothing has one tau: attack equal to decay.
/// 3. Conversion to decibels:
///    dB[k] = 20 * log10(X_smoothed[k])
/// 4. Linear scaling from [minDecibels, maxDecibels] to [0.0, 1.0]:
///    val = (dB[k] - minDecibels) / (maxDecibels - minDecibels), clamped to [0.0, 1.0].
void Analyzer::computeFftMagnitudes(int channelIdx, int pingPong) {
  const int numBins = m_windowSize / 2;
  const float norm = 1.0f / static_cast<float>(m_windowSize);
  const float decay = m_fftDecay.load(std::memory_order_relaxed);
  const float attack = m_fftAttack.load(std::memory_order_relaxed);
  const float minDb = m_minDecibels.load(std::memory_order_relaxed);
  const float maxDb = m_maxDecibels.load(std::memory_order_relaxed);
  const float range = maxDb - minDb;
  const float invRange = (range > 0.0f) ? (1.0f / range) : 1.0f;

  // Magnitude threshold corresponding to minDecibels (e.g. 10^(-100/20) = 1e-5)
  // Any magnitude below or equal to minMag yields val = 0.0f.
  const float minMag = powf(10.0f, minDb / 20.0f);

  // A bin that rises moves by the attack, a bin that falls by the decay.
  auto smoothToward = [&](float prev, float mag) {
    const float tau = mag > prev ? attack : decay;
    return tau * prev + (1.0f - tau) * mag;
  };

  // DC component (bin 0)
  const float dcMag = fabsf(m_fftOutput[channelIdx][0]) * norm;
  m_fftSmoothed[channelIdx][0] = smoothToward(m_fftSmoothed[channelIdx][0], dcMag);

  const float dcSmoothed = m_fftSmoothed[channelIdx][0];
  if (dcSmoothed <= minMag) {
    m_fftBuffers[channelIdx][pingPong][0] = 0.0f;
  } else {
    const float dcDb = 20.0f * log10f(dcSmoothed);
    float val = (dcDb - minDb) * invRange;
    if (val < 0.0f) val = 0.0f;
    else if (val > 1.0f) val = 1.0f;
    m_fftBuffers[channelIdx][pingPong][0] = val;
  }

  // Frequency bins 1 to numBins - 1
  for (int k = 1; k < numBins; k++) {
    const float real = m_fftOutput[channelIdx][2 * k];
    const float imag = m_fftOutput[channelIdx][2 * k + 1];
    const float mag = sqrtf(real * real + imag * imag) * norm;

    // Temporal smoothing on linear magnitude.
    m_fftSmoothed[channelIdx][k] = smoothToward(m_fftSmoothed[channelIdx][k], mag);

    const float smoothedMag = m_fftSmoothed[channelIdx][k];
    if (smoothedMag <= minMag) {
      m_fftBuffers[channelIdx][pingPong][k] = 0.0f;
    } else {
      const float db = 20.0f * log10f(smoothedMag);
      float val = (db - minDb) * invRange;
      if (val < 0.0f) val = 0.0f;
      else if (val > 1.0f) val = 1.0f;
      m_fftBuffers[channelIdx][pingPong][k] = val;
    }
  }
}

#ifdef __EMSCRIPTEN__
static void dispatchVisualizationMainThread(int analyzer, int serial, int activeChannels, int wavePtrs, int waveSamples, int fftPtrs, int fftSamples) {
  Analyzer &source = *reinterpret_cast<Analyzer *>(static_cast<uintptr_t>(analyzer));
  // The visualization may have been disabled or enabled again while this was
  // queued, and the buffers freed with it: deliver only to the run that sent
  // it. Disabling happens on this thread too, so it cannot interleave with
  // the read below.
  if (!source.isRun(static_cast<uint32_t>(serial))) {
    return;
  }
  EM_ASM({
    if (typeof _wasmRecorderVisualizationCallback === 'function') {
      _wasmRecorderVisualizationCallback($0, $1, $2, $3, $4);
    }
  }, activeChannels, wavePtrs, waveSamples, fftPtrs, fftSamples);
  source.finishDispatch(static_cast<uint32_t>(serial));
}
#endif

void Analyzer::dispatchToDart(int pingPong) {
  const int waveSamples = (m_kind != VISUALIZATION_FFT) ? m_windowSize : 0;
  const int fftSamples = (m_kind != VISUALIZATION_WAVE) ? (m_windowSize / 2) : 0;

#ifdef __EMSCRIPTEN__
  // The main thread reads the analyzer's own buffers, while the run serial
  // says they are still the ones of this run (see dispatchVisualizationMainThread).
  for (int c = 0; c < m_activeChannels; c++) {
    m_wavePtrsExport[c] =
        (m_kind != VISUALIZATION_FFT) ? m_waveBuffers[c][pingPong] : nullptr;
    m_fftPtrsExport[c] =
        (m_kind != VISUALIZATION_WAVE) ? m_fftBuffers[c][pingPong] : nullptr;
  }
  const int self = (int)(uintptr_t)this;
  const int serial = static_cast<int>(m_serial.load(std::memory_order_relaxed));
#ifdef MA_ENABLE_AUDIO_WORKLETS
  if (!emscripten_is_main_browser_thread()) {
    emscripten_audio_worklet_post_function_sig(
        EMSCRIPTEN_AUDIO_MAIN_THREAD, (void *)dispatchVisualizationMainThread, "iiiiiii",
        self, serial, m_activeChannels, (int)(uintptr_t)m_wavePtrsExport, waveSamples,
        (int)(uintptr_t)m_fftPtrsExport, fftSamples);
    return;
  }
#endif
  dispatchVisualizationMainThread(self, serial, m_activeChannels, (int)(uintptr_t)m_wavePtrsExport,
                                  waveSamples, (int)(uintptr_t)m_fftPtrsExport, fftSamples);
#else
  // The Dart callable is a NativeCallable.listener: Dart reads the packet
  // after this call has returned, when the analyzer may have been stopped
  // and its buffers freed. So the packet is a copy, in one block that Dart
  // frees (see dartVisualizationCallback_t).
  const int channels = m_activeChannels;
  const size_t pointerBytes = 2 * static_cast<size_t>(channels) * sizeof(float *);
  const size_t sampleCount =
      static_cast<size_t>(channels) * static_cast<size_t>(waveSamples + fftSamples);
  void *block = std::malloc(pointerBytes + sampleCount * sizeof(float));
  if (block == nullptr) {
    return;
  }
  const float **wave = static_cast<const float **>(block);
  const float **fft = wave + channels;
  float *samples = reinterpret_cast<float *>(static_cast<char *>(block) + pointerBytes);
  for (int c = 0; c < channels; c++) {
    wave[c] = nullptr;
    fft[c] = nullptr;
    if (waveSamples > 0) {
      std::memcpy(samples, m_waveBuffers[c][pingPong], waveSamples * sizeof(float));
      wave[c] = samples;
      samples += waveSamples;
    }
    if (fftSamples > 0) {
      std::memcpy(samples, m_fftBuffers[c][pingPong], fftSamples * sizeof(float));
      fft[c] = samples;
      samples += fftSamples;
    }
  }

  dart_callbacks::InvocationPass pass;
  const uint64_t gen = m_callbackGeneration.load(std::memory_order_acquire);
  const auto cb = m_callback.load(std::memory_order_acquire);
  if (!pass.isLive(gen) || cb == nullptr) {
    std::free(block);
    return;
  }
  cb(channels, wave, waveSamples, fft, fftSamples);
#endif
}