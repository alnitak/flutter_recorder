#ifndef FLUTTER_RECORDER_H
#define FLUTTER_RECORDER_H

#include "common.h"
#include "enums.h"

#include <stdbool.h>
#include <stdint.h>

// The C API of the plugin: called from Dart over FFI on the native platforms,
// and through the WebAssembly module on the web.
//
// Threads. The calls are expected from one thread at a time, the Dart
// isolate. init, deinit, start, stop and setLoopback also take a lock of their
// own, because the teardown of a destroyed engine and the exit of the process
// close the device from other threads. The entry points of engine_lifecycle.h
// are the ones meant for other threads. The callbacks registered here are
// called from other threads: silence and stream from the audio thread, device
// notifications from whichever thread the backend reports on, visualization
// from the Analyzer worker. Dart registers NativeCallable.listener functions,
// which run later on the isolate: whatever a callback receives by pointer
// must stay valid after the call, so it is either a value or a block the
// receiver owns.
//
// Memory. What this API allocates for the caller, the caller frees: a stream
// chunk, a visualization packet and the names of getFilterParamNames with
// flutter_recorder_nativeFree(); the entries of listCaptureDevices with
// flutter_recorder_freeListCaptureDevices(). The arrays the caller passes in
// stay the caller's.
//
// Before init. listCaptureDevices, the callback setters, the silence options,
// setSecondsOfAudioToWriteBefore, setLoopback, the FFT settings and the filter
// calls can be made before init: what they set is used by the next init.
// start and startRecording return captureNotInited; the streaming calls,
// setPauseRecording and stopRecording do nothing.

#ifdef __cplusplus
extern "C"
{
#endif

    /// Web only: starts the Web Worker that relays the silence, stream and
    /// device events to the page.
    FFI_PLUGIN_EXPORT void flutter_recorder_createWorkerInWasm();

    /// Registers the functions called for a change of silence and for each
    /// stream chunk, for no engine in particular (see the ForEngine form).
    /// The previous registration is retired.
    FFI_PLUGIN_EXPORT void flutter_recorder_setDartEventCallback(
        dartSilenceChangedCallback_t silence_changed_callback,
        dartStreamDataCallback_t stream_data_callback);

    /// As flutter_recorder_setDartEventCallback(), owned by [engine_id]: only
    /// that engine's lifecycle calls can retire it.
    FFI_PLUGIN_EXPORT void flutter_recorder_setDartEventCallbackForEngine(
        dartSilenceChangedCallback_t silence_changed_callback,
        dartStreamDataCallback_t stream_data_callback,
        int64_t engine_id);

    /// Registers the function called with each visualization packet (see
    /// dartVisualizationCallback_t in enums.h for who frees it).
    FFI_PLUGIN_EXPORT void flutter_recorder_setDartVisualizationCallback(
        dartVisualizationCallback_t callback);

    FFI_PLUGIN_EXPORT void flutter_recorder_setDartVisualizationCallbackForEngine(
        dartVisualizationCallback_t callback,
        int64_t engine_id);

    /// Registers the function called with each device notification, a
    /// RecorderDeviceNotificationType.
    FFI_PLUGIN_EXPORT void flutter_recorder_setDartDeviceNotificationCallback(
        dartDeviceNotificationCallback_t callback);

    FFI_PLUGIN_EXPORT void flutter_recorder_setDartDeviceNotificationCallbackForEngine(
        dartDeviceNotificationCallback_t callback,
        int64_t engine_id);

    // Engine lifecycle exports: documented in engine_lifecycle.h.
    FFI_PLUGIN_EXPORT void flutter_recorder_prepareEngineInit(int64_t owner_engine_id);
    FFI_PLUGIN_EXPORT uint64_t flutter_recorder_currentEngineShutdownEpoch(void);
    FFI_PLUGIN_EXPORT bool flutter_recorder_prepareEngineInitForRequest(int64_t owner_engine_id, uint64_t shutdown_epoch);
    FFI_PLUGIN_EXPORT bool flutter_recorder_clearDartCallbackRegistrationsForEngine(int64_t engine_id);
    FFI_PLUGIN_EXPORT void flutter_recorder_clearDartCallbackRegistrations(void);
    FFI_PLUGIN_EXPORT bool flutter_recorder_requestEngineTeardownForEngine(int64_t engine_id);
    FFI_PLUGIN_EXPORT void flutter_recorder_retireDartCallbacksFinalizer(void *token);

    /// Frees a block this API allocated for the caller: a stream chunk, a
    /// visualization packet, a name of flutter_recorder_getFilterParamNames().
    FFI_PLUGIN_EXPORT void flutter_recorder_nativeFree(void *pointer);

    /// Fills the first entries of [devicesName], [deviceId] and [isDefault],
    /// each an array of [capacity] pointers, with one capture device each,
    /// and their number in [n_devices]; a device past [capacity] is left out.
    /// Each entry is a block of its own: free them with
    /// flutter_recorder_freeListCaptureDevices().
    FFI_PLUGIN_EXPORT void flutter_recorder_listCaptureDevices(
        char **devicesName,
        int **deviceId,
        int **isDefault,
        int *n_devices,
        int capacity);

    /// Frees the [n_devices] entries flutter_recorder_listCaptureDevices()
    /// wrote, not the arrays that hold them.
    FFI_PLUGIN_EXPORT void flutter_recorder_freeListCaptureDevices(
        char **devicesName,
        int **deviceId,
        int **isDefault,
        int n_devices);

    /// Opens the capture device [deviceID], an index of the list of
    /// flutter_recorder_listCaptureDevices() or -1 for the default one, with a
    /// PCMFormat, [sampleRate] and [channels]; the presets are the native
    /// values of the Dart enums. An initialized device is closed first.
    FFI_PLUGIN_EXPORT enum CaptureErrors flutter_recorder_init(
        int deviceID,
        int pcmFormat,
        unsigned int sampleRate,
        unsigned int channels,
        int androidInputPreset,
        int iosInputPreset);

    /// Stops the visualization, a recording (whose file is closed) and the
    /// streaming, closes the device, and forgets the silence, stream and
    /// visualization callbacks. The filters and the options are kept.
    FFI_PLUGIN_EXPORT void flutter_recorder_deinit();

    FFI_PLUGIN_EXPORT int flutter_recorder_isInited();

    FFI_PLUGIN_EXPORT int flutter_recorder_isDeviceStarted();

    FFI_PLUGIN_EXPORT enum CaptureErrors flutter_recorder_start();

    /// Stops the visualization, a recording (whose file is closed) and the
    /// device. The device stays initialized.
    FFI_PLUGIN_EXPORT void flutter_recorder_stop();

    /// Starts sending the captured audio to the stream callback, as a
    /// StreamingFormat: PCM chunks of 2048 frames in the device's format, or
    /// one Opus packet of 20 ms per call, prefixed with its length (4 bytes,
    /// little-endian). Each is a block the receiver frees.
    FFI_PLUGIN_EXPORT void flutter_recorder_startStreamingData(int streamingFormat);

    /// Stops the streaming. What is left is sent first, from this call: the
    /// PCM frames that do not fill a chunk as a last, shorter chunk; for Opus
    /// the last packets, padded with silence. startStreamingData() does the
    /// same with a stream running, before the first chunk of the new one.
    FFI_PLUGIN_EXPORT void flutter_recorder_stopStreamingData();

    FFI_PLUGIN_EXPORT void flutter_recorder_setSilenceDetection(bool enable);

    FFI_PLUGIN_EXPORT void flutter_recorder_setSilenceThresholdDb(float silenceThresholdDb);

    FFI_PLUGIN_EXPORT void flutter_recorder_setSilenceDuration(float silenceDuration);

    /// The seconds of audio kept while silent, to write before the sound that
    /// ends the silence. Clamped to [0, 60]; NaN and infinities change nothing.
    FFI_PLUGIN_EXPORT void flutter_recorder_setSecondsOfAudioToWriteBefore(float secondsOfAudioToWriteBefore);

    /// Records to [path] (UTF-8, copied by the call) as a RecordingFormat. A
    /// recording in progress is stopped first.
    FFI_PLUGIN_EXPORT enum CaptureErrors flutter_recorder_startRecording(const char *path, int recordingFormat);

    FFI_PLUGIN_EXPORT void flutter_recorder_setPauseRecording(bool pause);

    FFI_PLUGIN_EXPORT void flutter_recorder_stopRecording();

    /// Writes the level of the last block captured, in dB, into [volumeDb]:
    /// -100 when the recorder is not initialized.
    FFI_PLUGIN_EXPORT void flutter_recorder_getVolumeDb(float *volumeDb);

    /// Starts or stops the visualization: windows of [windowSize] samples (a
    /// power of two from 128 to 8192) of a VisualizationKind, for a channel
    /// index, VISUALIZATION_CHANNEL_MERGED or VISUALIZATION_CHANNEL_ALL, sent
    /// to the visualization callback. Enabled again, it restarts with the new
    /// settings.
    FFI_PLUGIN_EXPORT enum CaptureErrors flutter_recorder_setVisualizationEnabled(
        bool enabled,
        int windowSize,
        int kind,
        int channel);

    FFI_PLUGIN_EXPORT int flutter_recorder_isVisualizationEnabled();

    /// Smooths the FFT data over time, for a less shaky visualization: each
    /// new magnitude is `factor * old + (1 - factor) * new`.
    ///
    /// [smooth] is the factor for a bin that falls (the decay), [attack] the
    /// factor for a bin that rises. Both are clamped to the [0.0 ~ 1.0] range.
    /// 0 = no smooth
    /// 1 = full smooth
    /// The call changes nothing if either is NaN or infinite.
    FFI_PLUGIN_EXPORT void flutter_recorder_setFftSmoothing(float smooth, float attack);

    FFI_PLUGIN_EXPORT void flutter_recorder_setFftDecibelRange(float minDecibels, float maxDecibels);

    /// Opens the device as duplex, its playback fed with what it captures, or
    /// as capture only. An initialized device is opened again.
    FFI_PLUGIN_EXPORT void flutter_recorder_setLoopback(bool enable);

    FFI_PLUGIN_EXPORT int flutter_recorder_isLoopbackEnabled();

    /////////////////////////
    /// FILTERS
    /////////////////////////
    FFI_PLUGIN_EXPORT int flutter_recorder_isFilterActive(enum RecorderFilterType filterType);
    FFI_PLUGIN_EXPORT enum CaptureErrors flutter_recorder_addFilter(enum RecorderFilterType filterType);
    FFI_PLUGIN_EXPORT enum CaptureErrors flutter_recorder_removeFilter(enum RecorderFilterType filterType);
    /// Fills the first entries of [names], an array of [capacity] pointers,
    /// with the names of the parameters of [filterType], and their number in
    /// [paramsCount]; a parameter past [capacity] is left out. Each name is
    /// a block of its own: free it with flutter_recorder_nativeFree().
    FFI_PLUGIN_EXPORT void flutter_recorder_getFilterParamNames(enum RecorderFilterType filterType, char **names, int *paramsCount, int capacity);
    FFI_PLUGIN_EXPORT void flutter_recorder_setFilterParams(enum RecorderFilterType filterType, int attributeId, float value);
    FFI_PLUGIN_EXPORT float flutter_recorder_getFilterParams(enum RecorderFilterType filterType, int attributeId);
    /// Gives the echo canceller what is being played, as its reference:
    /// [frameCount] frames of [channels] channels in a PCMFormat, copied by the
    /// call. The web binding does not call it.
    FFI_PLUGIN_EXPORT void flutter_recorder_feedPlaybackData(const void *data, unsigned int frameCount, unsigned int channels, int pcmFormat);

#ifdef __cplusplus
}
#endif

#endif // FLUTTER_RECORDER_H
