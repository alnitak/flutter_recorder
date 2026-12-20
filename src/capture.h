#ifndef CAPTURE_H
#define CAPTURE_H

#include "common.h"
#include "enums.h"
#include "miniaudio.h"
#include "wav.h"
#include "opus_ogg_writer.h"
#include "opus_encoder_pipeline.h"

#include "filters/filters.h"
#include <atomic>
#include <string>
#include <vector>

struct CaptureDevice {
  char *name;
  unsigned int isDefault;
  unsigned int id;
};

/// The capture device, and what the audio thread does with each block:
/// data_callback() in capture.cpp runs on the audio thread (miniaudio's
/// device thread). The other members are called from the control thread.
/// Each field the audio thread uses names the lock that protects it
/// (streamMutex and recordMutex are in capture.cpp), or is atomic; the
/// threading model of AGENTS.md lists the rest.
class Capture {
public:
  Capture();
  ~Capture();

  static void notification_callback(const ma_device_notification *pNotification);

  /// stores a list of available capture devices
  /// detected by miniaudio
  std::vector<CaptureDevice> listCaptureDevices();

  /// @brief initialize the capture with a [deviceID]. A list of devices
  ///     can be acquired with [listCaptureDevices].
  ///     If [deviceID] is -1, the default will be used
  /// @param filters the filters
  /// @param deviceID the device ID chosen to be initialized
  /// @param pcmFormat the PCM format
  /// @param sampleRate the sample rate
  /// @param channels the number of channels
  /// @param androidInputPreset Android input preset. 0 leaves it unset.
  /// @param iosInputPreset iOS input preset. 0 leaves it unset.
  /// @return `captureNoError` if no error or else `captureInitFailed`
  CaptureErrors init(Filters *filters, int deviceID, PCMFormat pcmFormat,
                     unsigned int sampleRate, unsigned int channels,
                     int androidInputPreset, int iosInputPreset);

  /// @brief Must be called when there is no more need of the capture or when
  /// closing the app
  void dispose();

  bool isInited();

  bool isDeviceStarted();

  CaptureErrors start();

  void stop();

  void startStreamingData(StreamingFormat streamingFormat);
  void stopStreamingData();

  void setSilenceDetection(bool enable);

  void setSilenceThresholdDb(float silenceThresholdDb);
  void setSilenceDuration(float silenceDuration);
  void setSecondsOfAudioToWriteBefore(float secondsOfAudioToWriteBefore);

  CaptureErrors startRecording(const char *path, RecordingFormat recordingFormat);

  void setPauseRecording(bool pause);

  void stopRecording();

  float getVolumeDb();

  /// Written by init() while no device runs; the audio thread reads it.
  ma_device_config deviceConfig;

  /// Whether the callback is detecting silence. Under recordMutex.
  bool isDetectingSilence;

  /// The threshold for detecting silence, in dB. Under recordMutex.
  float silenceThresholdDb;

  /// How long, in seconds, the level must stay under the threshold to be a
  /// silence. Under recordMutex.
  float silenceDuration;

  /// The most seconds setSecondsOfAudioToWriteBefore() keeps.
  static constexpr float kMaxSecondsOfAudioToWriteBefore = 60.0f;

  /// The seconds of a silence written when a sound starts again, as applied:
  /// in [0, kMaxSecondsOfAudioToWriteBefore]. Under recordMutex.
  float secondsOfAudioToWriteBefore;

  /// The WAV writer. The audio thread writes with recordMutex held, while
  /// isRecording is set.
  WriteAudio::Wav wav;

  /// true while recording. Under recordMutex.
  bool isRecording;

  /// true while the recording is paused. Under recordMutex.
  bool isRecordingPaused;

  /// true while streaming. Under streamMutex.
  bool isStreamingData;

  /// The format of the recording. Under recordMutex.
  RecordingFormat recordingFormat;

  /// The format of the streaming. Under streamMutex.
  StreamingFormat streamingFormat;

  /// The Opus encoder of the streaming. Under streamMutex: built before the
  /// lock is taken, destroyed after it is released.
  std::unique_ptr<OpusEncoderPipeline> streamOpusPipeline;

  /// The Ogg Opus writer. As wav: written with recordMutex held.
  WriteAudio::OpusOggWriter opusWriter;

  /// the number of bytes per sample
  int bytesPerSample = 0;

  /// true when native loopback to speaker is enabled in duplex mode.
  /// The audio thread reads it.
  std::atomic<bool> isLoopbackEnabled;

  void setLoopback(bool enable);
  bool isLoopback() const;

  /// The filters the audio thread runs, with Filters::mutex held. Set by
  /// init().
  Filters *mFilters;

  CaptureErrors reinitDevice();

private:
  /// Makes the audio thread stop writing the recording, then closes the
  /// writers.
  void closeRecording();

  // The miniaudio structures start zeroed, as miniaudio expects of a device
  // that was never initialized (its state reads uninitialized), wherever the
  // Capture lives.
  ma_context context{};
  ma_device_info *pPlaybackInfos = nullptr;
  ma_uint32 playbackCount = 0;
  ma_device_info *pCaptureInfos = nullptr;
  ma_uint32 captureCount = 0;
  ma_result result = MA_SUCCESS;
  ma_device device{};

  int mDeviceID = 0;
  PCMFormat mPcmFormat = pcm_u8;
  unsigned int mSampleRate = 0;
  unsigned int mChannels = 0;
  int mAndroidInputPreset = 0;
  int mIosInputPreset = 0;

  /// true when the capture device is initialized. The audio thread reads it.
  std::atomic<bool> mInited;

  /// Set by reinitDevice() while it closes the device and opens it again:
  /// the recording and the streaming go on with the device it opens.
  bool mReopening;

  /// true when the capture owns an explicit miniaudio context.
  bool mUsesContext;

  /// The context devices are listed on, initialized on the first listing and
  /// kept: one initialized on every listing was never uninitialized, and on
  /// WASAPI each kept a thread of its own. Left to the OS at exit.
  ma_context mEnumContext{};
  bool mEnumContextInited;

  /// The chosen input device's id, copied out of the device list, which the
  /// next listing replaces.
  ma_device_id mCaptureDeviceId{};
};

#endif // CAPTURE_H
