#include "miniaudio.h"

#include "flutter_recorder.h"
#include "engine_lifecycle.h"
#include "dart_callback_gate.h"
#include "event_callbacks.h"
#include "capture.h"
#include "analyzer.h"
#include "filters/filters.h"

#include <algorithm>
#include <atomic>
#include <deque>
#include <memory>
#include <mutex>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <thread>

#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#include <pthread.h>
#ifdef MA_ENABLE_AUDIO_WORKLETS
#include <emscripten/threading.h>
#include <emscripten/webaudio.h>
#endif
#endif

// Never destroyed: the device is closed at exit by deinitAtExit(), before any
// static object goes away. A destructor would close it later, among the
// static objects of the other files that the audio thread uses, and on
// Windows after the device's thread has been ended (see deinitAtExit()).
Capture &capture = *new Capture();
std::unique_ptr<Filters> mFilters = std::make_unique<Filters>(0);

std::atomic<dartSilenceChangedCallback_t> nativeSilenceChangedCallback{nullptr};
std::atomic<dartStreamDataCallback_t> nativeStreamDataCallback{nullptr};
std::atomic<dartDeviceNotificationCallback_t> nativeDeviceNotificationCallback{nullptr};

namespace {
  // The Dart callables of the events, and the generation of their
  // registration: written with the callback gate held exclusively, read by
  // the trampolines with an InvocationPass.
  dartSilenceChangedCallback_t dartSilenceChangedCallback = nullptr;
  dartStreamDataCallback_t dartStreamDataCallback = nullptr;
  dartDeviceNotificationCallback_t dartDeviceNotificationCallback = nullptr;
  uint64_t g_eventCallbackGeneration = dart_callbacks::kNoGeneration;

  std::mutex engine_lifecycle_mutex;
  int64_t nativeInitOwnerEngineId = dart_callbacks::kNoEngineId;
  uint64_t engineInitGeneration = 0;
  uint64_t engineShutdownEpoch = 0;
  // The thread of the last teardown request, under engine_lifecycle_mutex.
  // Joined by the next request, by flutter_recorder_init and at exit.
  std::thread teardownThread;

  // Serializes what opens, starts, stops and closes the capture device:
  // flutter_recorder_init, _deinit, _start, _stop, _setLoopback and the
  // teardown thread, which run on the Dart thread or on a thread of their
  // own. Never taken by the audio thread. Taken before
  // engine_lifecycle_mutex, never after it.
  std::mutex device_lifecycle_mutex;

  /// Holds device_lifecycle_mutex, except on the web. There the calls all
  /// come from the main thread, and no teardown thread runs. In the
  /// multi-threaded build opening the device suspends the call
  /// (emscripten_sleep in ma_device_init) and gives the main thread back to
  /// the page, which can make another of these calls before the first one has
  /// ended: it would lock the mutex again on the same thread, which aborts
  /// the module.
  class DeviceLock {
  public:
#ifdef __EMSCRIPTEN__
    DeviceLock() {}
#else
    DeviceLock() : mLock(device_lifecycle_mutex) {}

  private:
    std::lock_guard<std::mutex> mLock;
#endif
  };

  void deinitLocked();

  /// Waits for the thread of the last teardown request, if there is one.
  /// Call it with no lock held: that thread takes both.
  void joinTeardownThread() {
    std::thread finished;
    {
      std::lock_guard<std::mutex> guard(engine_lifecycle_mutex);
      finished = std::move(teardownThread);
    }
    if (finished.joinable())
      finished.join();
  }

  /// Joins the teardown thread at exit, before the globals above it, which
  /// that thread uses, are destroyed.
  struct TeardownThreadJoiner {
    ~TeardownThreadJoiner() { joinTeardownThread(); }
  } teardownThreadJoiner;

  void clearDartCallbackPointersLocked() {
    dartSilenceChangedCallback = nullptr;
    nativeSilenceChangedCallback = nullptr;
    dartStreamDataCallback = nullptr;
    nativeStreamDataCallback = nullptr;
    dartDeviceNotificationCallback = nullptr;
    nativeDeviceNotificationCallback = nullptr;
    // With the gate held too: later it could be the callable of an engine
    // that has registered since.
    Analyzer::instance().setDataCallback(nullptr);
  }

  /// Stops the visualization once its callable has been retired. Call it
  /// after the Registration has been released: stopping joins the Analyzer
  /// worker, and the worker takes the gate shared before every packet, so
  /// joining it with the gate held waits forever. By then another engine may
  /// have registered: its visualization is left alone.
  void stopVisualizationAfterRetire() {
    Analyzer::instance().disableIfRetired();
  }
}

//////////////////////////////////////////////////////////////
/// WEB WORKER

#ifdef __EMSCRIPTEN__
/// Create the web worker and store a global "RecorderModule.workerUri" in JS.
FFI_PLUGIN_EXPORT void flutter_recorder_createWorkerInWasm()
{
    EM_ASM({
        if (!RecorderModule.wasmWorker)
        {
            // Create a new Worker from the URI
            var workerUri = "assets/packages/flutter_recorder/web/worker.dart.js";
            RecorderModule.wasmWorker = new Worker(workerUri);
            console.log("EM_ASM creating web worker! " + workerUri + "  " + RecorderModule.wasmWorker);
        }
        else
        {
            console.log("EM_ASM web worker already created!");
        }
    });
}

static void postSilenceToWorker(int messagePtr, int isSilent, int energyDbBits)
{
    float energyDb;
    memcpy(&energyDb, &energyDbBits, sizeof(float));
    EM_ASM({
        if (RecorderModule.wasmWorker)
        {
            RecorderModule.wasmWorker.postMessage({
                message : UTF8ToString($0),
                isSilent : $1,
                energyDb : $2,
            });
        }
        else
        {
            console.error('Worker not found.');
        }
    }, messagePtr, isSilent, energyDb);
}

/// Post a new silence event message with the web worker.
FFI_PLUGIN_EXPORT void flutter_recorder_sendSilenceEventToWorker(const char *message, bool isSilent, float energyDb)
{
    int energyDbBits;
    memcpy(&energyDbBits, &energyDb, sizeof(float));
#ifdef MA_ENABLE_AUDIO_WORKLETS
    if (!emscripten_is_main_browser_thread())
    {
        emscripten_audio_worklet_post_function_viii(
            EMSCRIPTEN_AUDIO_MAIN_THREAD, postSilenceToWorker,
            (int)(uintptr_t)message, isSilent ? 1 : 0, energyDbBits);
        return;
    }
#endif
    postSilenceToWorker((int)(uintptr_t)message, isSilent ? 1 : 0, energyDbBits);
}

static void postStreamToWorker(int messagePtr, int audioDataPtr, int audioDataLength)
{
    EM_ASM({
        if (RecorderModule.wasmWorker)
        {
            const audioDataArray = new Uint8Array(RecorderModule.HEAPU8.subarray($1, $1 + $2));
            RecorderModule.wasmWorker.postMessage({
                message : UTF8ToString($0),
                data : audioDataArray,
            });
        }
        else
        {
            console.error('Worker not found.');
        }
    }, messagePtr, audioDataPtr, audioDataLength);
    free((void*)(uintptr_t)audioDataPtr);
}

#ifdef MA_ENABLE_AUDIO_WORKLETS
// The chunks of the audio thread are posted to the main thread, and wait
// there for its event loop. The end of a stream is sent by the main thread
// itself (stopStreamingData, startStreamingData): while chunks of the audio
// thread wait it is held back, and sent after the last of them.
namespace {
  struct HeldStreamChunk {
    int message;
    int data;
    int length;
    // Sent once the main thread has handled this many posted chunks.
    uint32_t after;
  };
  // The chunks posted by the audio thread. A chunk is sent by either thread
  // with the lock of the stream held.
  std::atomic<uint32_t> streamChunksPosted{0};
  // The posted chunks the main thread has handled, and the ones it holds
  // back. Main thread only.
  uint32_t streamChunksHandled = 0;
  std::deque<HeldStreamChunk> heldStreamChunks;
}

/// Runs on the main thread for each chunk posted by the audio thread.
static void postPostedStreamToWorker(int messagePtr, int audioDataPtr, int audioDataLength)
{
    postStreamToWorker(messagePtr, audioDataPtr, audioDataLength);
    streamChunksHandled++;
    while (!heldStreamChunks.empty() && heldStreamChunks.front().after == streamChunksHandled)
    {
        const HeldStreamChunk chunk = heldStreamChunks.front();
        heldStreamChunks.pop_front();
        postStreamToWorker(chunk.message, chunk.data, chunk.length);
    }
}
#endif

/// Post a stream of audio data with the web worker.
FFI_PLUGIN_EXPORT void flutter_recorder_sendStreamToWorker(const char *message, const unsigned char *audioData, int audioDataLength)
{
#ifdef MA_ENABLE_AUDIO_WORKLETS
    if (!emscripten_is_main_browser_thread())
    {
        streamChunksPosted.fetch_add(1);
        emscripten_audio_worklet_post_function_viii(
            EMSCRIPTEN_AUDIO_MAIN_THREAD, postPostedStreamToWorker,
            (int)(uintptr_t)message, (int)(uintptr_t)audioData, audioDataLength);
        return;
    }
    const uint32_t posted = streamChunksPosted.load();
    if (posted != streamChunksHandled)
    {
        heldStreamChunks.push_back({(int)(uintptr_t)message, (int)(uintptr_t)audioData,
                                    audioDataLength, posted});
        return;
    }
#endif
    postStreamToWorker((int)(uintptr_t)message, (int)(uintptr_t)audioData, audioDataLength);
}

static void postNotificationToWorker(int messagePtr, int notificationType)
{
    EM_ASM({
        if (RecorderModule.wasmWorker)
        {
            RecorderModule.wasmWorker.postMessage({
                message : UTF8ToString($0),
                type : $1,
            });
        }
        else
        {
            console.error('Worker not found.');
        }
    }, messagePtr, notificationType);
}

/// Post a device notification with the web worker.
FFI_PLUGIN_EXPORT void flutter_recorder_sendNotificationToWorker(const char *message, int notificationType)
{
#ifdef MA_ENABLE_AUDIO_WORKLETS
    if (!emscripten_is_main_browser_thread())
    {
        emscripten_audio_worklet_post_function_vii(
            EMSCRIPTEN_AUDIO_MAIN_THREAD, postNotificationToWorker,
            (int)(uintptr_t)message, notificationType);
        return;
    }
#endif
    postNotificationToWorker((int)(uintptr_t)message, notificationType);
}
#endif

void silenceChangedCallback(bool isSilent, float energyDb)
{
#ifdef __EMSCRIPTEN__
    // Calling JavaScript from C/C++
    flutter_recorder_sendSilenceEventToWorker("silenceChangedCallback", isSilent, energyDb);
#endif
    dart_callbacks::InvocationPass pass;
    if (pass.isLive(g_eventCallbackGeneration) && dartSilenceChangedCallback != nullptr)
        dartSilenceChangedCallback(isSilent, energyDb);
}

/// Takes the chunk, a block of malloc: Dart frees it once it has copied it,
/// this function when no Dart callable can take it.
void streamDataCallback(const unsigned char *samples, const int numSamples)
{
#ifdef __EMSCRIPTEN__
    flutter_recorder_sendStreamToWorker("streamDataCallback", samples, numSamples);
#else
    dart_callbacks::InvocationPass pass;
    if (pass.isLive(g_eventCallbackGeneration) && dartStreamDataCallback != nullptr)
        dartStreamDataCallback(samples, numSamples);
    else
        free(const_cast<unsigned char *>(samples));
#endif
}

void deviceNotificationCallback(int eventType)
{
#ifdef __EMSCRIPTEN__
    flutter_recorder_sendNotificationToWorker("deviceNotificationCallback", eventType);
#else
    dart_callbacks::InvocationPass pass;
    if (pass.isLive(g_eventCallbackGeneration) && dartDeviceNotificationCallback != nullptr)
        dartDeviceNotificationCallback(eventType);
#endif
}

/// Set Dart functions to call when an event occurs with engine id.
FFI_PLUGIN_EXPORT void flutter_recorder_setDartEventCallbackForEngine(
    dartSilenceChangedCallback_t silence_changed_callback,
    dartStreamDataCallback_t stream_data_callback,
    int64_t engine_id)
{
    dart_callbacks::Registration registration;
    g_eventCallbackGeneration = registration.claim(engine_id);

    dartSilenceChangedCallback = silence_changed_callback;
    nativeSilenceChangedCallback = silenceChangedCallback;

    dartStreamDataCallback = stream_data_callback;
    nativeStreamDataCallback = streamDataCallback;
}

/// Set Dart functions to call when an event occurs.
FFI_PLUGIN_EXPORT void flutter_recorder_setDartEventCallback(
    dartSilenceChangedCallback_t silence_changed_callback,
    dartStreamDataCallback_t stream_data_callback)
{
    flutter_recorder_setDartEventCallbackForEngine(
        silence_changed_callback,
        stream_data_callback,
        dart_callbacks::kNoEngineId);
}

FFI_PLUGIN_EXPORT void flutter_recorder_setDartDeviceNotificationCallbackForEngine(
    dartDeviceNotificationCallback_t callback,
    int64_t engine_id)
{
    dart_callbacks::Registration registration;
    g_eventCallbackGeneration = registration.claim(engine_id);

    dartDeviceNotificationCallback = callback;
    nativeDeviceNotificationCallback = deviceNotificationCallback;
}

FFI_PLUGIN_EXPORT void flutter_recorder_setDartDeviceNotificationCallback(
    dartDeviceNotificationCallback_t callback)
{
    flutter_recorder_setDartDeviceNotificationCallbackForEngine(
        callback,
        dart_callbacks::kNoEngineId);
}

FFI_PLUGIN_EXPORT void flutter_recorder_setDartVisualizationCallbackForEngine(
    dartVisualizationCallback_t callback,
    int64_t engine_id)
{
    Analyzer::instance().setDataCallbackForEngine(callback, engine_id);
}

FFI_PLUGIN_EXPORT void flutter_recorder_setDartVisualizationCallback(
    dartVisualizationCallback_t callback)
{
    Analyzer::instance().setDataCallback(callback);
}

// Engine lifecycle implementations
FFI_PLUGIN_EXPORT void flutter_recorder_prepareEngineInit(int64_t owner_engine_id)
{
    std::lock_guard<std::mutex> guard(engine_lifecycle_mutex);
    nativeInitOwnerEngineId = owner_engine_id;
    ++engineInitGeneration;
}

FFI_PLUGIN_EXPORT uint64_t flutter_recorder_currentEngineShutdownEpoch(void)
{
    std::lock_guard<std::mutex> guard(engine_lifecycle_mutex);
    return engineShutdownEpoch;
}

FFI_PLUGIN_EXPORT bool flutter_recorder_prepareEngineInitForRequest(int64_t owner_engine_id, uint64_t shutdown_epoch)
{
    std::lock_guard<std::mutex> guard(engine_lifecycle_mutex);
    if (shutdown_epoch != engineShutdownEpoch)
    {
        return false;
    }
    nativeInitOwnerEngineId = owner_engine_id;
    ++engineInitGeneration;
    return true;
}

FFI_PLUGIN_EXPORT bool flutter_recorder_clearDartCallbackRegistrationsForEngine(int64_t engine_id)
{
    if (engine_id == dart_callbacks::kNoEngineId)
        return false;

    {
        dart_callbacks::Registration registration;
        if (!registration.retire(engine_id))
            return false;
        clearDartCallbackPointersLocked();
    }
    stopVisualizationAfterRetire();
    return true;
}

FFI_PLUGIN_EXPORT void flutter_recorder_clearDartCallbackRegistrations(void)
{
    {
        dart_callbacks::Registration registration;
        registration.retireAll();
        clearDartCallbackPointersLocked();
    }
    stopVisualizationAfterRetire();
}

FFI_PLUGIN_EXPORT bool flutter_recorder_requestEngineTeardownForEngine(int64_t engine_id)
{
    uint64_t generation;
    {
        std::lock_guard<std::mutex> guard(engine_lifecycle_mutex);
        if (engine_id == dart_callbacks::kNoEngineId || nativeInitOwnerEngineId != engine_id)
            return false;
        ++engineShutdownEpoch;
        nativeInitOwnerEngineId = dart_callbacks::kNoEngineId;
        generation = engineInitGeneration;
    }

    flutter_recorder_clearDartCallbackRegistrationsForEngine(engine_id);

    std::thread worker([generation]() {
        DeviceLock device;
        {
            std::lock_guard<std::mutex> guard(engine_lifecycle_mutex);
            // Another engine has prepared an initialization since the
            // request: the device may already be its own, and its
            // Capture::init() closes what is left of this one.
            if (engineInitGeneration != generation)
                return;
        }
        deinitLocked();
    });
    std::thread previous;
    {
        std::lock_guard<std::mutex> guard(engine_lifecycle_mutex);
        previous = std::move(teardownThread);
        teardownThread = std::move(worker);
    }
    if (previous.joinable())
        previous.join();
    return true;
}

FFI_PLUGIN_EXPORT void flutter_recorder_retireDartCallbacksFinalizer(void *token)
{
    const int64_t engine_id = reinterpret_cast<intptr_t>(token);
    {
        dart_callbacks::Registration registration;
        if (engine_id != dart_callbacks::kNoEngineId)
        {
            if (!registration.retire(engine_id))
                return;
        }
        else
        {
            registration.retireAll();
        }
        clearDartCallbackPointersLocked();
    }
    stopVisualizationAfterRetire();
}

FFI_PLUGIN_EXPORT void flutter_recorder_nativeFree(void *pointer)
{
    free(pointer);
}

// ///////////////////////////////
// Capture bindings functions
// ///////////////////////////////
FFI_PLUGIN_EXPORT void flutter_recorder_listCaptureDevices(
    char **devicesName,
    int **deviceId,
    int **isDefault,
    int *n_devices,
    int capacity)
{
    std::vector<CaptureDevice> d = capture.listCaptureDevices();

    int numDevices = 0;
    for (int i = 0; i < (int)d.size() && numDevices < capacity; i++)
    {
        // The length first: the scan below reads the first 5 chars.
        if (strlen(d[i].name) <= 5)
            continue;
        bool hasSpecialChar = false;
        /// check if the device name has some strange chars (happens on Linux)
        for (int n = 0; n < 5; n++)
        {
            if (d[i].name[n] < 0x20 && d[i].name[n] >= 0)
                hasSpecialChar = true;
        }
        if (hasSpecialChar)
            continue;

        devicesName[numDevices] = strdup(d[i].name);
        isDefault[numDevices] = (int *)malloc(sizeof(int));
        *isDefault[numDevices] = d[i].isDefault;
        deviceId[numDevices] = (int *)malloc(sizeof(int));
        *deviceId[numDevices] = d[i].id;

        numDevices++;
    }
    for (auto &device : d)
        free(device.name);
    *n_devices = numDevices;
}

FFI_PLUGIN_EXPORT void flutter_recorder_freeListCaptureDevices(
    char **devicesName,
    int **deviceId,
    int **isDefault,
    int n_devices)
{
    for (int i = 0; i < n_devices; i++)
    {
        free(devicesName[i]);
        free(deviceId[i]);
        free(isDefault[i]);
    }
}

namespace {
  void deinitLocked()
  {
    if (capture.isRecording)
        capture.stopRecording();
    capture.stopStreamingData();
    capture.stop();
    capture.dispose();

    {
        dart_callbacks::Registration registration;
        dartSilenceChangedCallback = nullptr;
        dartStreamDataCallback = nullptr;
    }
    Analyzer::instance().setDataCallback(nullptr);
    Analyzer::instance().setVisualizationEnabled(false);
  }

#if !defined(_WIN32) && !defined(__EMSCRIPTEN__)
  // Whether deinitAtExit() is registered. Under device_lifecycle_mutex.
  bool exitHandlerRegistered = false;

  /// Closes the device when the process ends without deinit(): an app that
  /// quits, dart:io exit(). Registered with atexit() by the first
  /// initialization, after every static object of the plugin was built, so
  /// it runs before any of them is destroyed, while the device's thread
  /// still runs: the device is stopped, a recording still open is closed.
  ///
  /// Not on Windows: there the exit functions of a DLL run when the DLL is
  /// detached from the process, after ExitProcess has ended every other
  /// thread, the device's included. Stopping the device would wait for that
  /// thread forever; nothing is closed and the system takes the device back.
  void deinitAtExit()
  {
    joinTeardownThread();
    DeviceLock lock;
    deinitLocked();
  }
#endif
} // namespace

FFI_PLUGIN_EXPORT enum CaptureErrors flutter_recorder_init(
    int deviceID,
    int pcmFormat,
    unsigned int sampleRate,
    unsigned int channels,
    int androidInputPreset,
    int iosInputPreset)
{
    // A teardown asked for by a previous engine has run by now, or does
    // nothing: this engine has prepared its initialization.
    joinTeardownThread();
    DeviceLock lock;
    if (!mFilters)
    {
        mFilters = std::make_unique<Filters>(sampleRate);
    }
    mFilters->setFormat(sampleRate, channels);
    CaptureErrors res = capture.init(mFilters.get(), deviceID, (PCMFormat)pcmFormat, sampleRate, channels, androidInputPreset, iosInputPreset);
#if !defined(_WIN32) && !defined(__EMSCRIPTEN__)
    if (res == captureNoError && !exitHandlerRegistered)
    {
        exitHandlerRegistered = std::atexit(deinitAtExit) == 0;
    }
#endif

    return res;
}

FFI_PLUGIN_EXPORT void flutter_recorder_deinit()
{
    DeviceLock lock;
    deinitLocked();
}

FFI_PLUGIN_EXPORT int flutter_recorder_isInited()
{
    return capture.isInited() ? 1 : 0;
}

FFI_PLUGIN_EXPORT int flutter_recorder_isDeviceStarted()
{
    return capture.isDeviceStarted();
}

FFI_PLUGIN_EXPORT enum CaptureErrors flutter_recorder_start()
{
    DeviceLock lock;
    if (!capture.isInited())
        return captureNotInited;
    return capture.start();
}

FFI_PLUGIN_EXPORT void flutter_recorder_stop()
{
    DeviceLock lock;
    Analyzer::instance().setVisualizationEnabled(false);
    if (capture.isRecording)
        capture.stopRecording();
    capture.stop();
}

FFI_PLUGIN_EXPORT void flutter_recorder_startStreamingData(int streamingFormat)
{
    if (!capture.isInited())
        return;
    capture.startStreamingData((StreamingFormat)streamingFormat);
}

FFI_PLUGIN_EXPORT void flutter_recorder_stopStreamingData()
{
    if (!capture.isInited())
        return;
    capture.stopStreamingData();
}

FFI_PLUGIN_EXPORT void flutter_recorder_setSilenceDetection(bool enable)
{
    capture.setSilenceDetection(enable);
}

// The options of the silence detection are kept by the capture, also when
// they are set before init(): a value set there used to be dropped.
FFI_PLUGIN_EXPORT void flutter_recorder_setSilenceThresholdDb(float silenceThresholdDb)
{
    capture.setSilenceThresholdDb(silenceThresholdDb);
}

FFI_PLUGIN_EXPORT void flutter_recorder_setSilenceDuration(float silenceDuration)
{
    capture.setSilenceDuration(silenceDuration);
}

FFI_PLUGIN_EXPORT void flutter_recorder_setSecondsOfAudioToWriteBefore(float secondsOfAudioToWriteBefore)
{
    capture.setSecondsOfAudioToWriteBefore(secondsOfAudioToWriteBefore);
}

FFI_PLUGIN_EXPORT enum CaptureErrors flutter_recorder_startRecording(const char *path, int recordingFormat)
{
    if (!capture.isInited())
        return captureNotInited;
    return capture.startRecording(path, (RecordingFormat)recordingFormat);
}

FFI_PLUGIN_EXPORT void flutter_recorder_setPauseRecording(bool pause)
{
    if (!capture.isInited())
        return;
    capture.setPauseRecording(pause);
}

FFI_PLUGIN_EXPORT void flutter_recorder_stopRecording()
{
    if (!capture.isInited())
        return;
    capture.stopRecording();
}

FFI_PLUGIN_EXPORT void flutter_recorder_getVolumeDb(float *volumeDb)
{
    // -100, as Recorder.getVolumeDb() gives before init.
    if (!capture.isInited())
    {
        *volumeDb = -100;
        return;
    }
    *volumeDb = capture.getVolumeDb();
}

FFI_PLUGIN_EXPORT enum CaptureErrors flutter_recorder_setVisualizationEnabled(
    bool enabled,
    int windowSize,
    int kind,
    int channel)
{
    int channels = capture.isInited() ? capture.deviceConfig.capture.channels : 1;
    return Analyzer::instance().setVisualizationEnabled(
        enabled, windowSize, (VisualizationKind)kind, channel, channels);
}

FFI_PLUGIN_EXPORT int flutter_recorder_isVisualizationEnabled()
{
    return Analyzer::instance().isVisualizationEnabled() ? 1 : 0;
}

FFI_PLUGIN_EXPORT void flutter_recorder_setFftSmoothing(float smooth, float attack)
{
    Analyzer::instance().setSmoothing(smooth, attack);
}

FFI_PLUGIN_EXPORT void flutter_recorder_setFftDecibelRange(float minDecibels, float maxDecibels)
{
    Analyzer::instance().setMinMaxDecibels(minDecibels, maxDecibels);
}

FFI_PLUGIN_EXPORT void flutter_recorder_setLoopback(bool enable)
{
    DeviceLock lock;
    if (capture.isLoopback() == enable)
        return;
    capture.setLoopback(enable);
    // The device is duplex only while looping back (Capture::init): open it
    // again as the other kind.
    if (capture.isInited())
        capture.reinitDevice();
}

FFI_PLUGIN_EXPORT int flutter_recorder_isLoopbackEnabled()
{
    return capture.isLoopback() ? 1 : 0;
}

/////////////////////////
/// FILTERS
/////////////////////////
FFI_PLUGIN_EXPORT int flutter_recorder_isFilterActive(enum RecorderFilterType filterType)
{
    return mFilters.get()->isFilterActive(filterType);
}

FFI_PLUGIN_EXPORT enum CaptureErrors flutter_recorder_addFilter(enum RecorderFilterType filterType)
{
    return mFilters.get()->addFilter(filterType);
}

FFI_PLUGIN_EXPORT enum CaptureErrors flutter_recorder_removeFilter(enum RecorderFilterType filterType)
{
    return mFilters.get()->removeFilter(filterType);
}

FFI_PLUGIN_EXPORT void flutter_recorder_getFilterParamNames(enum RecorderFilterType filterType, char **names, int *paramsCount, int capacity)
{
    std::vector<std::string> pNames = mFilters.get()->getFilterParamNames(filterType);
    *paramsCount = std::max(0, std::min(static_cast<int>(pNames.size()), capacity));
    // The caller gives the array and frees each name.
    for (int i = 0; i < *paramsCount; i++)
    {
        names[i] = strdup(pNames[i].c_str());
    }
}

FFI_PLUGIN_EXPORT void flutter_recorder_setFilterParams(enum RecorderFilterType filterType, int attributeId, float value)
{
    mFilters.get()->setFilterParams(filterType, attributeId, value);
}

FFI_PLUGIN_EXPORT float flutter_recorder_getFilterParams(enum RecorderFilterType filterType, int attributeId)
{
    return mFilters.get()->getFilterParams(filterType, attributeId);
}

FFI_PLUGIN_EXPORT void flutter_recorder_feedPlaybackData(const void *data, unsigned int frameCount, unsigned int channels, int pcmFormat)
{
    if (mFilters && data != nullptr && frameCount > 0 && channels > 0)
    {
        ma_format maFormat = ma_format_f32;
        switch ((PCMFormat)pcmFormat)
        {
        case pcm_u8:
            maFormat = ma_format_u8;
            break;
        case pcm_s16:
            maFormat = ma_format_s16;
            break;
        case pcm_s24:
            maFormat = ma_format_s24;
            break;
        case pcm_s32:
            maFormat = ma_format_s32;
            break;
        case pcm_f32:
        default:
            maFormat = ma_format_f32;
            break;
        }
        mFilters->feedPlaybackData(data, frameCount, channels, maFormat);
    }
}

#if defined(_IS_ANDROID_)
#include <jni.h>

extern "C" {
  JNIEXPORT jboolean JNICALL
  Java_flutter_recorder_flutter_1recorder_FlutterRecorderPlugin_nativeClearDartCallbackRegistrationsForEngine(
      JNIEnv *, jclass, jlong engine_id)
  {
    return flutter_recorder_clearDartCallbackRegistrationsForEngine(
        static_cast<int64_t>(engine_id));
  }

  JNIEXPORT jboolean JNICALL
  Java_flutter_recorder_flutter_1recorder_FlutterRecorderPlugin_nativeRequestEngineTeardownForEngine(
      JNIEnv *, jclass, jlong engine_id)
  {
    return flutter_recorder_requestEngineTeardownForEngine(static_cast<int64_t>(engine_id));
  }
}
#endif
