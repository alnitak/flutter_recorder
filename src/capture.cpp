#include "capture.h"
#include "circular_buffer.h"

#include "analyzer.h"
#include "event_callbacks.h"
#include "fast_mutex.h"
#include <atomic>
#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdlib>
#include <cstring>
#include <memory.h>
#include <memory>

#ifdef _IS_ANDROID_
#include <android/log.h>
#include <jni.h>

#define LOG_TAG "FlutterRecorder"
#endif

// The period asked of the device, in frames: 1024 frames are 23.2 ms at
// 44.1 kHz. miniaudio calls back with blocks of exactly this size.
#define BUFFER_SIZE 1024                     // Buffer length in frames
#define STREAM_BUFFER_SIZE (BUFFER_SIZE * 2) // Buffer length in frames
#define MOVING_AVERAGE_SIZE 4                // Moving average window size
// Whether the level is under the threshold. It starts as not silent, so that
// the first silence is reported after silenceDuration, as every other one.
std::atomic<bool> is_silent{false};
bool delayed_silence_started = false;  // Whether the silence is delayed
// The frames the device gave since the level went under the threshold. The
// time of the silence detection is counted in them and not read from a clock:
// the clock of the system can be set while a silence lasts, and the audio
// thread of a browser has no other one.
static ma_uint64 silence_frames = 0;
std::atomic<float> energy_db{-100.0f}; // Current energy

/// The last seconds of a silence, kept while recording, and then the audio
/// owed to the file (see [pre_roll_owed]).
std::unique_ptr<CircularBuffer<float>> circularBuffer;

/// The samples at the head of [circularBuffer] owed to the file of the
/// recording: the audio kept from before a silence ended, and the audio that
/// came after it while that was being written. The audio thread writes them
/// a bounded part per callback, so that one callback never writes seconds of
/// audio; anything else it records goes behind them, so that the file keeps
/// the order. Under recordMutex.
static size_t pre_roll_owed = 0;

/// Where owed audio is copied to on its way to the writer, a block at a
/// time: whole frames, allocated with [circularBuffer].
static std::vector<float> pre_roll_scratch;

/// Owed audio is written at up to this many times the rate it comes in.
static constexpr size_t kPreRollDrainRate = 4;

/// The frames of [pre_roll_scratch].
static constexpr size_t kPreRollScratchFrames = 1024;

/// the buffer used for streaming.
std::unique_ptr<std::vector<unsigned char>> streamBuffer;

/// Held by the audio thread while it uses [streamBuffer] and the Opus pipeline
/// of the stream, and by startStreamingData() and stopStreamingData() while
/// they replace them.
FastMutex streamMutex;

/// Sends what a stream that ends holds and has not sent: the PCM frames that
/// do not fill a chunk, as a last, shorter chunk; for Opus the frames that do
/// not fill a packet, followed by as much silence as the encoder is late, so
/// that a decoder gives the end of the audio. Called with [streamMutex] held,
/// before the stream is replaced or stopped: nothing of a stream started in
/// its place is sent before it.
static void sendRestOfStream(std::vector<unsigned char> *buffer,
                             OpusEncoderPipeline *pipeline) {
  // The packets of the Opus pipeline go through its onPacket, which loads
  // the callback itself.
  if (pipeline != nullptr && pipeline->frames() > 0)
    pipeline->flush(pipeline->lookahead());
  if (buffer == nullptr || buffer->empty())
    return;
  auto *sendChunk = nativeStreamDataCallback.load();
  if (sendChunk != nullptr) {
    // A copy for Dart, which frees it (the trampoline frees it if it cannot
    // hand it over).
    auto *chunk = static_cast<unsigned char *>(std::malloc(buffer->size()));
    if (chunk != nullptr) {
      std::memcpy(chunk, buffer->data(), buffer->size());
      sendChunk(chunk, static_cast<int>(buffer->size()));
    }
  }
  buffer->clear();
}

/// Held by the audio thread while it uses [circularBuffer] and the writers of
/// the recording, and by the calls that start, pause or stop the recording
/// or replace the buffer.
FastMutex recordMutex;

/// Starts the silence detection again from no silence, with no sound that
/// ended the one going on: what was kept of it is dropped. The audio owed to
/// the file, which comes before it in the buffer, stays there. What is
/// recorded next goes behind it, and [pre_roll_owed] counts everything the
/// buffer holds. Called with [recordMutex] held.
static void forgetSilence() {
  if (delayed_silence_started && circularBuffer)
    circularBuffer->keepOldest((unsigned int)pre_roll_owed);
  is_silent = false;
  delayed_silence_started = false;
}

static CaptureErrors setAndroidInputPreset(ma_device_config *config,
                                           int androidInputPreset) {
  switch (androidInputPreset) {
  case 0:
    return captureNoError;
  case 1:
#ifdef _IS_ANDROID_
    config->aaudio.inputPreset = ma_aaudio_input_preset_generic;
    config->opensl.recordingPreset = ma_opensl_recording_preset_generic;
#endif
    return captureNoError;
  case 2:
#ifdef _IS_ANDROID_
    config->aaudio.inputPreset = ma_aaudio_input_preset_camcorder;
    config->opensl.recordingPreset = ma_opensl_recording_preset_camcorder;
#endif
    return captureNoError;
  case 3:
#ifdef _IS_ANDROID_
    config->aaudio.inputPreset = ma_aaudio_input_preset_voice_recognition;
    config->opensl.recordingPreset =
        ma_opensl_recording_preset_voice_recognition;
#endif
    return captureNoError;
  case 4:
#ifdef _IS_ANDROID_
    config->aaudio.inputPreset = ma_aaudio_input_preset_voice_communication;
    config->opensl.recordingPreset =
        ma_opensl_recording_preset_voice_communication;
#endif
    return captureNoError;
  case 5:
#ifdef _IS_ANDROID_
    config->aaudio.inputPreset = ma_aaudio_input_preset_unprocessed;
    config->opensl.recordingPreset =
        ma_opensl_recording_preset_voice_unprocessed;
#endif
    return captureNoError;
  default:
    return captureInitFailed;
  }
}

// Function to convert energy to decibels
float energy_to_db(float energy) {
  return 10.0f * log10f(energy + 1e-10f); // Add a small value to avoid log(0)
}

void calculateEnergy(float *captured, ma_uint32 frameCount,
                     ma_uint32 channels) {
  static float moving_average[MOVING_AVERAGE_SIZE] = {
      0};                       // Moving average window
  static int average_index = 0; // Circular buffer index
  float sum = 0.0f;

  // Calculate the average energy of the current buffer, over every sample
  // of every channel.
  const ma_uint32 sampleCount = frameCount * channels;
  if (sampleCount == 0)
    return;
  for (ma_uint32 i = 0; i < sampleCount; i++) {
    sum += captured[i] * captured[i];
  }
  float average_energy = sum / sampleCount;

  // Update the moving average window
  moving_average[average_index] = average_energy;
  average_index =
      (average_index + 1) % MOVING_AVERAGE_SIZE; // Circular buffer cycle

  // Calculate the moving average
  float moving_average_sum = 0.0f;
  for (int i = 0; i < MOVING_AVERAGE_SIZE; i++) {
    moving_average_sum += moving_average[i];
  }
  float smoothed_energy = moving_average_sum / MOVING_AVERAGE_SIZE;

  // Convert energy to decibels
  energy_db = energy_to_db(smoothed_energy);
}

/// Writes [frameCount] frames to the file of the recording, in its format.
/// Called by the audio thread with [recordMutex] held.
static void writeRecording(Capture *userData, void *frames,
                           ma_uint64 frameCount) {
  if (userData->recordingFormat == recordingFormatOpusOgg) {
    userData->opusWriter.write(frames, frameCount);
  } else {
    userData->wav.write(frames, frameCount);
  }
}

/// Writes up to [maxSamples] samples (whole frames) of the audio owed to the
/// file (see [pre_roll_owed]). Called with [recordMutex] held, by the audio
/// thread and by the calls that pause, stop or change the recording, which
/// write all of it.
static void writeOwedAudio(Capture *userData, size_t maxSamples) {
  const size_t channels = userData->deviceConfig.capture.channels;
  if (pre_roll_owed == 0 || !circularBuffer || channels == 0 ||
      pre_roll_scratch.empty()) {
    pre_roll_owed = 0;
    return;
  }
  size_t left = std::min(pre_roll_owed, maxSamples);
  while (left > 0) {
    const unsigned int popped = circularBuffer->pop(
        pre_roll_scratch.data(),
        (unsigned int)std::min(left, pre_roll_scratch.size()));
    if (popped == 0) {
      pre_roll_owed = 0;
      return;
    }
    writeRecording(userData, pre_roll_scratch.data(), popped / channels);
    pre_roll_owed -= popped;
    left -= popped;
  }
}

static void writeAllOwedAudio(Capture *userData) {
  writeOwedAudio(userData, pre_roll_owed);
}

/// Tells the listener that a silence started or ended, with the current
/// level. The pointer is loaded once: the callbacks can be retired from
/// another thread between a test and a call.
static void reportSilence(bool isSilent) {
  if (auto *onSilence = nativeSilenceChangedCallback.load())
    onSilence(isSilent, energy_db.load());
}

/// Called by the audio thread at each callback of [frameCount] frames at
/// [sampleRate], with [recordMutex] held.
///
/// The level is in one of three states: over the threshold, under it for
/// less than silenceDuration ([is_silent] alone), under it for longer
/// ([delayed_silence_started] too). Only the last one is a silence for the
/// listener, which is told when it starts and when it ends.
void detectSilence(Capture *userData, ma_uint32 frameCount,
                   ma_uint32 sampleRate) {
  // Check if the signal is below the silence threshold
  if (energy_db < userData->silenceThresholdDb) {
    if (!is_silent.load()) {
      // The level went under the threshold: the wait starts.
      silence_frames = 0;
      is_silent = true;
    } else if (!delayed_silence_started) {
      silence_frames += frameCount;
      const double elapsed =
          sampleRate > 0 ? (double)silence_frames / sampleRate : 0.0;
      if (elapsed >= userData->silenceDuration) {
        // Transition: Sound -> Silence. The buffer starts empty, unless it
        // still holds audio owed to the file: the silence goes behind it.
        if (circularBuffer && pre_roll_owed == 0)
          circularBuffer->clear();
        delayed_silence_started = true;
        reportSilence(true);
      }
    }
  } else if (is_silent.load()) {
    const bool wasReported = delayed_silence_started;
    is_silent = false;
    delayed_silence_started = false;
    // When the level comes back before silenceDuration no silence was
    // reported: nothing has changed for the listener, and nothing was kept.
    if (wasReported) {
      // Transition: Silence -> Sound. What the buffer holds, the last seconds
      // of the silence, is owed to the file: data_callback() writes it over
      // the next callbacks. Nothing of it is kept while the recording is
      // paused.
      if (userData->isRecording && circularBuffer) {
        if (userData->isRecordingPaused) {
          circularBuffer->clear();
          pre_roll_owed = 0;
        } else {
          pre_roll_owed = (size_t)circularBuffer->size();
        }
      }
      reportSilence(false);
    }
  }
}

void Capture::notification_callback(const ma_device_notification *pNotification) {
  if (pNotification == nullptr)
    return;

  if (auto *notify = nativeDeviceNotificationCallback.load())
    notify((int)pNotification->type);
}

// A "frame" is one sample for each channel. For example, in a stereo stream (2
// channels),
// one frame is 2 samples: one for the left, one for the right.
void data_callback(ma_device *pDevice, void *pOutput, const void *pInput,
                   ma_uint32 frameCount) {
  if (pDevice == nullptr || pInput == nullptr || frameCount == 0)
    return;

  Capture *userData = (Capture *)pDevice->pUserData;
  if (userData == nullptr || !userData->isInited())
    return;

  void *captured = const_cast<void *>(pInput);

  // If loopback is enabled and in duplex mode, copy captured mic audio into
  // pOutput for speaker playback
  if (pOutput != nullptr) {
    if (userData->isLoopbackEnabled) {
      memcpy(
          pOutput, captured,
          frameCount * userData->deviceConfig.playback.channels *
              ma_get_bytes_per_sample(userData->deviceConfig.playback.format));
    } else {
      memset(
          pOutput, 0,
          frameCount * userData->deviceConfig.playback.channels *
              ma_get_bytes_per_sample(userData->deviceConfig.playback.format));
    }
  }

  // Apply filters (e.g. EchoCancellation uses pOutput as far-end reference).
  // The lock keeps the list and its filters alive while they run here: a
  // filter can be added, removed or replaced at any time.
  if (userData->mFilters != nullptr) {
    std::lock_guard<FastMutex> lock(userData->mFilters->mutex);
    for (auto &filter : userData->mFilters->filters) {
      if (filter && filter->filter)
        filter->filter->processDuplex(captured, pOutput, frameCount,
                                      userData->deviceConfig.capture.channels,
                                      userData->deviceConfig.capture.format);
    }
  }

  // The level, the visualization and the audio kept from before a sound are
  // defined only for f32 capture: any other format is not read as float.
  float *capturedFloat = nullptr;
  if (userData->deviceConfig.capture.format == ma_format_f32) {
    capturedFloat = static_cast<float *>(captured);
    calculateEnergy(capturedFloat, frameCount,
                    userData->deviceConfig.capture.channels);
    Analyzer::instance().onAudioData(capturedFloat, frameCount,
                                     userData->deviceConfig.capture.channels);
  }

  // Stream the audio data? The lock keeps the buffer and the Opus pipeline
  // alive while they are used here: the streaming can be started or stopped
  // at any time.
  {
    std::lock_guard<FastMutex> lock(streamMutex);
    // Loaded once: the callbacks can be retired between a test and a call.
    auto *sendChunk = nativeStreamDataCallback.load();
    if (userData->isStreamingData && sendChunk != nullptr) {
      if (userData->streamingFormat == streamingFormatOpus) {
        if (userData->streamOpusPipeline) {
          userData->streamOpusPipeline->push(pInput, frameCount);
        }
      } else if (streamBuffer) {
        // Chunks of STREAM_BUFFER_SIZE frames. The buffer, reserved for one
        // chunk, never holds more: it is filled up to a chunk, which is sent,
        // and filled again with the rest of the block.
        const size_t frameSize = static_cast<size_t>(userData->bytesPerSample) *
                                 userData->deviceConfig.capture.channels;
        const size_t chunkSize = STREAM_BUFFER_SIZE * frameSize;
        const unsigned char *data = static_cast<const unsigned char *>(pInput);
        size_t left = chunkSize == 0 ? 0 : frameCount * frameSize;
        while (left > 0) {
          const size_t take = std::min(left, chunkSize - streamBuffer->size());
          streamBuffer->insert(streamBuffer->end(), data, data + take);
          data += take;
          left -= take;
          if (streamBuffer->size() < chunkSize)
            break;
          // A copy for Dart, which frees it with flutter_recorder_nativeFree
          // (the trampoline frees it if it cannot hand it over).
          auto *chunk = static_cast<unsigned char *>(std::malloc(chunkSize));
          if (chunk != nullptr) {
            memcpy(chunk, streamBuffer->data(), chunkSize);
            sendChunk(chunk, static_cast<int>(chunkSize));
          }
          streamBuffer->clear();
        }
      }
    }
  }

  // The lock keeps the writers and the circular buffer alive while they are
  // used here: the recording can be started or stopped at any time.
  std::lock_guard<FastMutex> lock(recordMutex);

  // Detect silence only when using float32
  if (userData->isDetectingSilence &&
      userData->deviceConfig.capture.format == ma_format_f32) {
    // The rate the device gives the frames at. The one that was asked for
    // stands in for a device that does not tell its own.
    detectSilence(userData, frameCount,
                  pDevice->sampleRate > 0 ? pDevice->sampleRate
                                          : userData->deviceConfig.sampleRate);
  }
  // Nothing is kept or written while the recording is paused.
  if (!userData->isRecording || userData->isRecordingPaused)
    return;

  const size_t samples =
      (size_t)frameCount * userData->deviceConfig.capture.channels;
  // Audio owed from before a silence ended comes first, a few callbacks'
  // worth at a time.
  writeOwedAudio(userData, samples * kPreRollDrainRate);

  if (userData->isDetectingSilence && delayed_silence_started) {
    // Keep the audio of a silence, every channel of it: the last seconds
    // are written when a sound starts.
    if (userData->secondsOfAudioToWriteBefore > 0 && circularBuffer &&
        capturedFloat != nullptr)
      circularBuffer->push(capturedFloat, (unsigned int)samples);
  } else if (pre_roll_owed > 0 && capturedFloat != nullptr) {
    // Behind the audio still owed, so that the file keeps the order. The
    // buffer has room: more than this callback was just written out of it.
    circularBuffer->push(capturedFloat, (unsigned int)samples);
    pre_roll_owed += samples;
  } else {
    writeRecording(userData, captured, frameCount);
  }
}

// /////////////////////////////
// Capture class Implementation
// /////////////////////////////
Capture::Capture()
    : isDetectingSilence(false), silenceThresholdDb(-40.0f),
      silenceDuration(2.0f), secondsOfAudioToWriteBefore(0.0f),
      isRecording(false), isRecordingPaused(false), isStreamingData(false),
      recordingFormat(recordingFormatWav), streamingFormat(streamingFormatPcm),
      isLoopbackEnabled(false), mFilters(nullptr), mInited(false),
      mReopening(false), mUsesContext(false), mEnumContextInited(false) {
  // No device yet: no channels and no sample rate, until init().
  deviceConfig = ma_device_config_init(ma_device_type_capture);
}

Capture::~Capture() { dispose(); }

std::vector<CaptureDevice> Capture::listCaptureDevices() {
#ifdef _IS_ANDROID_
  __android_log_print(ANDROID_LOG_INFO, LOG_TAG,
                      "***************** LIST DEVICES START\n");
#else
  printf("***************** LIST DEVICES START\n");
#endif
  std::vector<CaptureDevice> ret;
  if (!mEnumContextInited) {
    ma_context_config contextConfig = ma_context_config_init();
#if defined(MA_HAS_COREAUDIO)
    // Listing must leave the AVAudioSession alone, as init() does.
    contextConfig.coreaudio.sessionCategory = ma_ios_session_category_none;
    contextConfig.coreaudio.noAudioSessionActivate = true;
    contextConfig.coreaudio.noAudioSessionDeactivate = true;
#endif
    if ((result = ma_context_init(NULL, 0, &contextConfig, &mEnumContext)) !=
        MA_SUCCESS) {
      printf("Failed to initialize context %d\n", result);
      return ret;
    }
    mEnumContextInited = true;
  }

  if ((result = ma_context_get_devices(&mEnumContext, &pPlaybackInfos,
                                       &playbackCount, &pCaptureInfos,
                                       &captureCount)) != MA_SUCCESS) {
    printf("Failed to get devices %d\n", result);
    return ret;
  }

  // Loop over each device info and do something with it. Here we just print
  // the name with their index. You may want
  // to give the user the opportunity to choose which device they'd prefer.
  for (ma_uint32 i = 0; i < captureCount; i++) {
#ifdef _IS_ANDROID_
    __android_log_print(
        ANDROID_LOG_INFO, LOG_TAG, "************ Device: %s %d - %s",
        pCaptureInfos[i].isDefault ? " X" : "-", i, pCaptureInfos[i].name);
#else
    printf("************ Device: %s %d - %s\n",
           pCaptureInfos[i].isDefault ? " X" : "-", i, pCaptureInfos[i].name);
#endif
    CaptureDevice cd;
    cd.name = strdup(pCaptureInfos[i].name);
    cd.isDefault = pCaptureInfos[i].isDefault;
    cd.id = i;
    ret.push_back(cd);
  }
#ifdef _IS_ANDROID_
  __android_log_print(ANDROID_LOG_INFO, LOG_TAG,
                      "***************** LIST DEVICES END\n");
#else
  printf("***************** LIST DEVICES END\n");
#endif
  return ret;
}

#if defined(__APPLE__)
extern "C" int setIosAudioSessionPreset(int preset);
#endif

CaptureErrors Capture::init(Filters *filters, int deviceID, PCMFormat pcmFormat,
                            unsigned int sampleRate, unsigned int channels,
                            int androidInputPreset, int iosInputPreset) {
  if (mInited) {
    dispose();
  }

  // The audio thread reads the analyzer at every callback, so it is built
  // here, before there is a device. Built on its first use, the audio thread
  // could reach it while another thread is still building it, and wait. On
  // the AudioWorklet thread of the web build a wait aborts the module.
  Analyzer::instance();

  // A new capture starts from no silence.
  {
    std::lock_guard<FastMutex> lock(recordMutex);
    forgetSilence();
  }

  mFilters = filters;
  mDeviceID = deviceID;
  mPcmFormat = pcmFormat;
  mSampleRate = sampleRate;
  mChannels = channels;
  mAndroidInputPreset = androidInputPreset;
  mIosInputPreset = iosInputPreset;

#if defined(__APPLE__)
  if (iosInputPreset > 0) {
    if (setIosAudioSessionPreset(iosInputPreset) != 0) {
      return captureInitFailed;
    }
  }
#endif

  // Only native loopback plays through this device, so only loopback needs a
  // duplex one. Echo cancellation does not: without loopback the duplex output
  // is silence, which the filter appended to its reference next to what
  // feedPlaybackData() supplies. The reference then filled at twice the
  // microphone's rate and stayed the 2 s its FIFO keeps behind it.
  bool isDuplex = isLoopbackEnabled;
  deviceConfig = ma_device_config_init(isDuplex ? ma_device_type_duplex
                                                : ma_device_type_capture);
  mUsesContext = false;
  deviceConfig.periodSizeInFrames = BUFFER_SIZE;
  if (deviceID != -1) {
    auto devices = listCaptureDevices();
    bool found = deviceID >= 0 && deviceID < (int)devices.size();
    for (auto &device : devices)
      free(device.name);
    if (!found)
      return captureInitFailed;
    mCaptureDeviceId = pCaptureInfos[deviceID].id;
    deviceConfig.capture.pDeviceID = &mCaptureDeviceId;
  }
  ma_format format;
  switch (pcmFormat) {
  case PCMFormat::pcm_u8:
    format = ma_format_u8;
    bytesPerSample = 1;
    break;
  case PCMFormat::pcm_s16:
    format = ma_format_s16;
    bytesPerSample = 2;
    break;
  case PCMFormat::pcm_s24:
    format = ma_format_s24;
    bytesPerSample = 3;
    break;
  case PCMFormat::pcm_s32:
    format = ma_format_s32;
    bytesPerSample = 4;
    break;
  case PCMFormat::pcm_f32:
    format = ma_format_f32;
    bytesPerSample = 4;
    break;
  default:
    return captureInitFailed;
  }
  deviceConfig.capture.format = format;
  deviceConfig.capture.channels = channels;
  if (isDuplex) {
    deviceConfig.playback.format = format;
    deviceConfig.playback.channels = channels;
    deviceConfig.playback.pDeviceID = NULL;
  }
  deviceConfig.sampleRate = sampleRate;
  deviceConfig.dataCallback = data_callback;
  deviceConfig.notificationCallback = notification_callback;
  deviceConfig.pUserData = this;

  CaptureErrors presetResult =
      setAndroidInputPreset(&deviceConfig, androidInputPreset);
  if (presetResult != captureNoError) {
    return presetResult;
  }

#if defined(_IS_ANDROID_) && defined(MA_HAS_OPENSL)
  if (deviceID == -1 && deviceConfig.opensl.recordingPreset ==
                            ma_opensl_recording_preset_voice_communication) {
    ma_backend backend = ma_backend_opensl;
    ma_context_config contextConfig = ma_context_config_init();
    // On some Android/OEM AAudio voice communication paths, requestStart()
    // succeeds but the STARTING -> STARTED transition is reported late. OpenSL
    // supports the same recording preset without that AAudio state race.
    __android_log_print(
        ANDROID_LOG_WARN, LOG_TAG,
        "Using OpenSL backend for voiceCommunication input preset.");

    if (ma_context_init(&backend, 1, &contextConfig, &context) != MA_SUCCESS) {
      printf("Failed to initialize capture context.\n");
      return captureInitFailed;
    }
    mUsesContext = true;
    if (ma_device_init(&context, &deviceConfig, &device) != MA_SUCCESS) {
      printf("Failed to initialize capture device.\n");
      ma_context_uninit(&context);
      mUsesContext = false;
      return captureInitFailed;
    }
  } else
#endif
#if defined(MA_HAS_COREAUDIO)
  {
    // Use explicit context with noAudioSessionActivate to let audio_session
    // manage AVAudioSession
    ma_context_config contextConfig = ma_context_config_init();
    contextConfig.coreaudio.sessionCategory = ma_ios_session_category_none;
    contextConfig.coreaudio.noAudioSessionActivate = true;
    contextConfig.coreaudio.noAudioSessionDeactivate = true;

    if (ma_context_init(NULL, 0, &contextConfig, &context) != MA_SUCCESS) {
      printf("Failed to initialize capture context.\n");
      return captureInitFailed;
    }
    mUsesContext = true;
    if (ma_device_init(&context, &deviceConfig, &device) != MA_SUCCESS) {
      printf("Failed to initialize capture device.\n");
      ma_context_uninit(&context);
      mUsesContext = false;
      return captureInitFailed;
    }
  }
#else
  {
    if (ma_device_init(NULL, &deviceConfig, &device) != MA_SUCCESS) {
      printf("Failed to initialize capture device.\n");
      return captureInitFailed;
    }
  }
#endif

  mInited = true;
  mFilters = filters;
  return captureNoError;
}

void Capture::dispose() {
  if (!mInited)
    return;
  mInited = false;

  stop();
  // reinitDevice() keeps the streaming and the recording for the device it
  // opens next: the stream is not ended, and no chunk is cut short.
  if (!mReopening)
    stopStreamingData();

  ma_device_uninit(&device);
  if (mUsesContext) {
    ma_context_uninit(&context);
    mUsesContext = false;
  }

  Analyzer::instance().setVisualizationEnabled(false);
  if (!mReopening)
    closeRecording();
}

bool Capture::isInited() { return mInited; }

bool Capture::isDeviceStarted() {
  ma_device_state result = ma_device_get_state(&device);
  return result == ma_device_state_started;
}

CaptureErrors Capture::start() {
  if (!mInited)
    return captureNotInited;

  result = ma_device_start(&device);
  if (result != MA_SUCCESS) {
#ifdef _IS_ANDROID_
    __android_log_print(ANDROID_LOG_ERROR, LOG_TAG,
                        "Failed to start device: %d (%s).", result,
                        ma_result_description(result));
#else
    printf("Failed to start device: %d (%s).\n", result,
           ma_result_description(result));
#endif
    return failedToStartDevice;
  }
  return captureNoError;
}

void Capture::stop() { ma_device_stop(&device); }

void Capture::startStreamingData(StreamingFormat streamingFormat) {
  // Built before the lock is taken, and the previous ones destroyed after it
  // is released: the audio thread waits for this lock.
  std::unique_ptr<OpusEncoderPipeline> pipeline;
  std::unique_ptr<std::vector<unsigned char>> buffer;
  bool ready = true;
  if (streamingFormat == streamingFormatOpus) {
    pipeline = std::make_unique<OpusEncoderPipeline>();
    if (pipeline->init(deviceConfig.capture.format,
                       deviceConfig.capture.channels,
                       deviceConfig.sampleRate) != captureNoError) {
      pipeline.reset();
      ready = false;
    } else {
      pipeline->onPacket = [](const unsigned char *packet, int packetSize) {
        // Loaded once: the callbacks can be retired between a test and a call.
        auto *sendChunk = nativeStreamDataCallback.load();
        if (sendChunk == nullptr)
          return;
        // Freed by Dart with flutter_recorder_nativeFree, or by the trampoline.
        auto *data = static_cast<unsigned char *>(std::malloc(packetSize + 4));
        if (data == nullptr)
          return;
        data[0] = static_cast<unsigned char>(packetSize & 0xFF);
        data[1] = static_cast<unsigned char>((packetSize >> 8) & 0xFF);
        data[2] = static_cast<unsigned char>((packetSize >> 16) & 0xFF);
        data[3] = static_cast<unsigned char>((packetSize >> 24) & 0xFF);
        std::memcpy(data + 4, packet, packetSize);
        sendChunk(data, packetSize + 4);
      };
    }
  } else {
    // One chunk: the audio thread fills it and empties it.
    buffer = std::make_unique<std::vector<unsigned char>>();
    buffer->reserve(STREAM_BUFFER_SIZE * static_cast<size_t>(bytesPerSample) *
                    deviceConfig.capture.channels);
  }

  {
    std::lock_guard<FastMutex> lock(streamMutex);
    // A stream that is running ends here: what it holds is sent before any
    // chunk of the new one.
    if (isStreamingData)
      sendRestOfStream(streamBuffer.get(), streamOpusPipeline.get());
    this->streamingFormat = streamingFormat;
    streamBuffer.swap(buffer);
    streamOpusPipeline.swap(pipeline);
    // As before: a pipeline that fails to start streams nothing.
    if (ready)
      isStreamingData = true;
  }
}

void Capture::stopStreamingData() {
  std::unique_ptr<OpusEncoderPipeline> pipeline;
  std::unique_ptr<std::vector<unsigned char>> buffer;
  {
    std::lock_guard<FastMutex> lock(streamMutex);
    if (isStreamingData)
      sendRestOfStream(streamBuffer.get(), streamOpusPipeline.get());
    isStreamingData = false;
    streamBuffer.swap(buffer);
    streamOpusPipeline.swap(pipeline);
  }
  // Destroyed here, without the lock.
}

void Capture::setSilenceDetection(bool enable) {
  // The audio thread reads and changes the state of the detection with this
  // lock held.
  std::lock_guard<FastMutex> lock(recordMutex);
  // Turned on, it starts from no silence; turned off, a silence going on
  // ends here, and the recording goes on.
  if (enable != isDetectingSilence)
    forgetSilence();
  this->isDetectingSilence = enable;
}

void Capture::setSilenceThresholdDb(float silenceThresholdDb) {
  // The audio thread reads the value with this lock held.
  std::lock_guard<FastMutex> lock(recordMutex);
  this->silenceThresholdDb = silenceThresholdDb;
}

void Capture::setSilenceDuration(float silenceDuration) {
  // The audio thread reads the value with this lock held.
  std::lock_guard<FastMutex> lock(recordMutex);
  this->silenceDuration = silenceDuration;
}

void Capture::setSecondsOfAudioToWriteBefore(
    float secondsOfAudioToWriteBefore) {
  // A NaN or an infinity changes nothing, as for the filter parameters; the
  // rest is kept in [0, kMaxSecondsOfAudioToWriteBefore].
  if (!std::isfinite(secondsOfAudioToWriteBefore))
    return;
  const float seconds = std::min(std::max(secondsOfAudioToWriteBefore, 0.0f),
                                 kMaxSecondsOfAudioToWriteBefore);
  // Whole frames, so that the oldest audio leaves the buffer a frame at a
  // time and the channels stay in their order. The buffers are built before
  // the lock is taken: the audio thread waits only for them to be swapped.
  const size_t channels = deviceConfig.capture.channels;
  const size_t frames = (size_t)((double)seconds * deviceConfig.sampleRate);
  auto buffer = std::make_unique<CircularBuffer<float>>(
      (unsigned int)(frames * channels));
  std::vector<float> scratch(frames > 0 ? kPreRollScratchFrames * channels : 0);
  {
    std::lock_guard<FastMutex> lock(recordMutex);
    // The audio still owed is written before its buffer goes.
    if (isRecording)
      writeAllOwedAudio(this);
    pre_roll_owed = 0;
    this->secondsOfAudioToWriteBefore = seconds;
    circularBuffer.swap(buffer);
    pre_roll_scratch.swap(scratch);
  }
  // The old buffers are freed here, without the lock.
}

CaptureErrors Capture::startRecording(const char *path,
                                      RecordingFormat recordingFormat) {
  if (!mInited)
    return captureNotInited;
  // A recording that is running ends here, as stopRecording() ends it: its
  // file is closed before the next one is opened. When the next one does not
  // open there is no recording.
  closeRecording();
  // The audio thread uses the writers only while isRecording is set: the
  // file is opened, and the buffer of the audio kept from before a sound
  // built, before the lock it waits for is taken.
  CaptureErrors result = captureNoError;
  if (recordingFormat == recordingFormatOpusOgg) {
    result = opusWriter.init(path, deviceConfig);
  } else {
    result = wav.init(path, deviceConfig);
  }
  if (result != captureNoError)
    return result;
  setSecondsOfAudioToWriteBefore(secondsOfAudioToWriteBefore);
  std::lock_guard<FastMutex> lock(recordMutex);
  this->recordingFormat = recordingFormat;
  isRecording = true;
  isRecordingPaused = false;
  return captureNoError;
}

void Capture::setPauseRecording(bool pause) {
  std::lock_guard<FastMutex> lock(recordMutex);
  if (!mInited || !isRecording)
    return;
  // What was recorded before the pause and is still owed goes to the file
  // now: nothing is written while paused.
  if (pause)
    writeAllOwedAudio(this);
  isRecordingPaused = pause;
}

void Capture::stopRecording() {
  if (!mInited || !isRecording)
    return;
  closeRecording();
}

void Capture::closeRecording() {
  {
    std::lock_guard<FastMutex> lock(recordMutex);
    // The audio still owed is part of the recording.
    if (isRecording)
      writeAllOwedAudio(this);
    pre_roll_owed = 0;
    isRecording = false;
    circularBuffer.reset();
  }
  // The audio thread uses the writers only while isRecording is set, which
  // it reads under the lock. From here on it leaves them alone, so they are
  // closed without holding it back.
  wav.close();
  opusWriter.close();
}

float Capture::getVolumeDb() { return energy_db; }

CaptureErrors Capture::reinitDevice() {
  if (!mInited)
    return captureNoError;

  bool wasStarted = isDeviceStarted();
  bool wasVisEnabled = Analyzer::instance().isVisualizationEnabled();
  int visWindowSize = Analyzer::instance().windowSize();
  VisualizationKind visKind = Analyzer::instance().kind();
  int visChannel = Analyzer::instance().channelSelection();

  if (wasStarted) {
    stop();
  }

  // The recording and the streaming go on with the device that is opened
  // here: the audio has the same format. Without a device they end.
  mReopening = true;
  CaptureErrors err = init(mFilters, mDeviceID, mPcmFormat, mSampleRate,
                           mChannels, mAndroidInputPreset, mIosInputPreset);
  mReopening = false;
  if (err != captureNoError) {
    stopStreamingData();
    closeRecording();
    return err;
  }

  if (wasVisEnabled) {
    Analyzer::instance().setVisualizationEnabled(true, visWindowSize, visKind,
                                                 visChannel, mChannels);
  }

  if (wasStarted) {
    return start();
  }

  return captureNoError;
}

void Capture::setLoopback(bool enable) { isLoopbackEnabled = enable; }

bool Capture::isLoopback() const { return isLoopbackEnabled; }
