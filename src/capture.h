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

  ma_device_config deviceConfig;

  /// Wheter or not the callback is detecting silence.
  bool isDetectingSilence;

  /// The threshold for detecting silence.
  float silenceThresholdDb;

  /// The duration of silence in seconds after which the silence is considered
  /// silence.
  float silenceDuration;

  /// The most seconds setSecondsOfAudioToWriteBefore() keeps.
  static constexpr float kMaxSecondsOfAudioToWriteBefore = 60.0f;

  /// The seconds of a silence written when a sound starts again, as applied:
  /// in [0, kMaxSecondsOfAudioToWriteBefore].
  float secondsOfAudioToWriteBefore;

  ///
  WriteAudio::Wav wav;

  /// true when the capture device is recording.
  bool isRecording;

  /// true when the capture device is paused.
  bool isRecordingPaused;

  /// true when the capture device is streaming data.
  bool isStreamingData;

  /// The selected format for recording.
  RecordingFormat recordingFormat;

  /// The selected format for streaming.
  StreamingFormat streamingFormat;

  /// Opus encoder pipeline used while streaming.
  std::unique_ptr<OpusEncoderPipeline> streamOpusPipeline;

  /// Opus Ogg writer used while recording.
  WriteAudio::OpusOggWriter opusWriter;

  /// the number of bytes per sample
  int bytesPerSample = 0;

  /// true when native loopback to speaker is enabled in duplex mode.
  /// The audio thread reads it.
  std::atomic<bool> isLoopbackEnabled;

  void setLoopback(bool enable);
  bool isLoopback() const;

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

  /// Set by reinitDevice(): the recording stays open while the device is
  /// closed and opened again.
  bool mKeepRecording;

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
