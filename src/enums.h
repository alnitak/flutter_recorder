#ifndef ENUMS_H
#define ENUMS_H

/// Possible capture errors
typedef enum CaptureErrors
{
    /// No error
    captureNoError = 0,
    /// The capture device has failed to initialize.
    captureInitFailed = 1,
    /// The capture device has not yet been initialized.
    captureNotInited = 2,
    /// Failed to start the device.
    failedToStartDevice = 3,
    /// Failed to initialize wav recording.
    failedToInitializeRecording = 4,
    /// Invalid arguments while initializing wav recording.
    invalidArgs = 5,
    /// Failed to write wav file.
    failedToWriteWav = 6,
    /// Filter not found
    filterNotFound = 7,
    /// The filter has already been added.
    filterAlreadyAdded = 8,
    /// Error getting filter parameter.
    filterParameterGetError = 9
} CaptureErrorsInternal_t;

typedef enum PCMFormat
{
    pcm_u8,
    pcm_s16,
    pcm_s24,
    pcm_s32,
    pcm_f32
} PCMFormatInternal_t;

typedef enum RecorderFilterType
{
    autogain,
    echoCancellation
} FilterType_t;

typedef enum RecordingFormat
{
    recordingFormatWav,
    recordingFormatOpusOgg
} RecordingFormat;

typedef enum StreamingFormat
{
    streamingFormatPcm,
    streamingFormatOpus
} StreamingFormat;

typedef enum VisualizationKind
{
    VISUALIZATION_WAVE = 0,
    VISUALIZATION_FFT = 1,
    VISUALIZATION_WAVE_AND_FFT = 2
} VisualizationKind;

#define VISUALIZATION_CHANNEL_MERGED -1
#define VISUALIZATION_CHANNEL_ALL -2

typedef enum RecorderDeviceNotificationType
{
    recorderDeviceStarted = 0,
    recorderDeviceStopped = 1,
    recorderDeviceRerouted = 2,
    recorderDeviceInterruptionBegan = 3,
    recorderDeviceInterruptionEnded = 4,
    recorderDeviceUnlocked = 5
} RecorderDeviceNotificationType;

/// One visualization packet: [channelCount] channels, each with [waveSamples]
/// samples of the waveform and [fftSamples] FFT bins (0 when the kind leaves
/// them out; the pointer of such a channel is then null).
///
/// Native platforms: the two pointer arrays and the samples are one block,
/// allocated with malloc and starting at [waveDataPerChannel]. The receiver
/// owns it, and frees it with flutter_recorder_nativeFree(waveDataPerChannel)
/// once it has read it. The web delivers packets through
/// _wasmRecorderVisualizationCallback instead, from the analyzer's buffers.
typedef void (*dartVisualizationCallback_t)(
    int channelCount,
    const float **waveDataPerChannel,
    int waveSamples,
    const float **fftDataPerChannel,
    int fftSamples);

typedef void (*dartDeviceNotificationCallback_t)(int eventType);

#endif // ENUMS_H