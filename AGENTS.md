# flutter_recorder - AI Agent Documentation

## Project Overview

`flutter_recorder` is a **Flutter audio recording plugin** that provides low-level audio capture capabilities across all Flutter-supported platforms. It uses the [miniaudio](https://github.com/mackron/miniaudio) C library as the backend and exposes functionality via Dart FFI (Foreign Function Interface).

### Key Features
- Cross-platform audio recording (Android, iOS, Linux, macOS, Windows, Web)
- WAV or Ogg Opus file recording with pause/resume functionality
- Real-time audio visualization (waveform and FFT data, per channel or merged)
- Silence detection with configurable thresholds, and audio kept from before a sound
- Audio data streaming, as PCM or as Opus packets
- Device and microphone lifecycle notifications
- Hardware/browser input presets (Android, iOS, Web) and native loopback
- Experimental audio filters (Auto Gain, Echo Cancellation)
- WebAssembly (WASM) support for web platform, single-threaded and multi-threaded (AudioWorklet)

## Technology Stack

### Core Technologies
| Component | Technology |
|-----------|------------|
| Language | Dart (SDK >=3.11.0 <4.0.0, Flutter >=3.41.0) |
| Native Backend | C++ (C++17) |
| Audio Library | miniaudio 0.11.25 (single-header C library) |
| FFT | PFFFT (`src/pffft/`) |
| Codecs / DSP | Ogg, Opus and SpeexDSP (Xiph), prebuilt per platform |
| FFI Bindings | `dart:ffi` `@Native` bindings for IO platforms |
| Web Implementation | WebAssembly via Emscripten |
| Build System | Dart build hooks (`hook/build.dart`, `package:hooks` + `package:native_toolchain_c`) |

### Dependencies
```yaml
# Production dependencies
code_assets: ^2.2.0
ffi: ^2.2.0
hooks: ^2.2.0
logging: ^1.3.0
meta: ^1.15.0
native_toolchain_c: ^0.19.6
plugin_platform_interface: ^2.1.8
web: ^1.1.2

# Development dependencies
ffigen: ^23.0.0
flutter_lints: ^6.0.0
flutter_test: (Flutter SDK)
very_good_analysis: ^6.0.0
```

## Project Structure

```
flutter_recorder/
├── lib/                          # Dart source code
│   ├── flutter_recorder.dart     # Main library export
│   └── src/
│       ├── flutter_recorder.dart # Main Recorder singleton class
│       ├── enums.dart            # Enums (PCMFormat, RecorderChannels, CaptureErrors,
│       │                         #   RecordingFormat, StreamingFormat, input presets, ...)
│       ├── audio_data_container.dart     # Audio data wrapper (stream chunks)
│       ├── audio_visualization_data.dart # One visualization packet (wave / FFT per channel)
│       ├── bindings/             # Platform-specific bindings
│       │   ├── recorder.dart     # Abstract recorder interface (RecorderImpl)
│       │   ├── recorder_io.dart  # FFI implementation for IO platforms
│       │   ├── recorder_web.dart # WASM implementation for web
│       │   ├── js_extension.dart # JavaScript interop helpers
│       │   ├── web_microphone.dart # Hook of getUserMedia: the recorder's constraints and stream
│       │   ├── darwin_engine_lifecycle.dart  # iOS/macOS engine handshake (method channel)
│       │   └── flutter_recorder_bindings_generated.dart  # Auto-generated FFI bindings
│       ├── exceptions/           # Custom exceptions
│       ├── filters/              # Dart side of the audio filters (autogain, echo_cancellation)
│       └── worker/               # Controller of the Web Worker that relays events on web
│
├── src/                          # C++ native source
│   ├── flutter_recorder.cpp      # Exported C API, Dart callback trampolines, engine lifecycle
│   ├── flutter_recorder.h        # C header for FFI bindings
│   ├── engine_lifecycle.h        # C header of the FlutterEngine lifecycle entry points
│   ├── dart_callback_gate.h      # The gate every call of a Dart callable passes through
│   ├── event_callbacks.h         # The atomic pointers the audio thread calls for an event (C++ only)
│   ├── capture.cpp/h             # Capture device, audio callback, recording, streaming, silence
│   ├── analyzer.cpp/h            # Visualization: ring buffer, FFT worker, dispatch to Dart
│   ├── opus_encoder_pipeline.cpp/h  # Format conversion, resampling to 48 kHz, Opus encoding
│   ├── opus_ogg_writer.cpp/h     # Ogg Opus file writer
│   ├── wav.h                     # WAV file writer (miniaudio encoder)
│   ├── web_save.h                # Saves a recording from the browser (picker or download)
│   ├── circular_buffer.h         # Circular buffer (audio kept from before a sound)
│   ├── fast_mutex.h              # FastMutex: std::recursive_mutex, or a spin lock on web MT
│   ├── common.h                  # Shared definitions, platform macros
│   ├── enums.h                   # C enums shared with the bindings
│   ├── miniaudio.h               # miniaudio library (single header, third party)
│   ├── miniaudio.cpp             # miniaudio implementation unit
│   ├── flutter_recorder_miniaudio_objc.mm  # miniaudio as Objective-C++ (Apple), iOS audio session preset
│   ├── CMakeLists.txt            # Not used by any current build: the hook builds everything
│   ├── pffft/                    # PFFFT, the FFT the analyzer uses (third party)
│   └── filters/                  # C++ audio filters
│       ├── filters.cpp/h         # The list of active filters and their stored parameters
│       ├── autogain.cpp/h
│       ├── echo_cancellation.cpp/h   # SpeexDSP echo canceller
│       └── generic_filter.h
│
├── hook/build.dart               # Native build (sources, defines, compiler flags, Xiph linking)
├── tool/ffigen.dart              # Generates the FFI bindings from src/flutter_recorder.h
├── bin/skills.dart               # `dart run flutter_recorder:skills`: installs the agent skills
├── skills/                       # Bundled agent skills (one folder with a SKILL.md each)
├── xiph/                         # Scripts that build Ogg, Opus and SpeexDSP for each platform
│
├── web/                          # Web platform assets
│   ├── compile_wasm.sh           # WASM compilation script (both flavors)
│   ├── compile_worker.sh         # Worker compilation script
│   ├── compile_init_recorder_module.sh  # Loader compilation script
│   ├── worker.dart               # Web worker Dart code
│   ├── init_recorder_module.dart # WASM module loader: picks the flavor at runtime
│   ├── libflutter_recorder_plugin.js/.wasm     # Generated: single-threaded build
│   └── libflutter_recorder_plugin_mt.js/.wasm  # Generated: multi-threaded build
├── build_all_web.sh              # Runs the three web scripts
│
├── test/                         # Dart tests
│   ├── cpp/                      # Standalone C++ harnesses, built and run by the Dart tests
│   └── js/                       # Node scripts and a page that call the WebAssembly modules of web/
│
├── example/                      # Example application
│   ├── lib/
│   │   ├── main.dart             # Demo app with UI
│   │   ├── loopback.dart         # Loopback / echo cancellation demo
│   │   └── ui/                   # Visualization widgets
│   └── android/ ios/ macos/ linux/ windows/ web/   # Platform runners
│
├── android/                      # Gradle module with FlutterRecorderPlugin.java; prebuilt Xiph .so
├── ios/                          # Podspec and Swift package with FlutterRecorderPlugin.mm; Xiph XCFrameworks
├── macos/                        # Podspec and Swift package with FlutterRecorderPlugin.mm; Xiph static libs
├── linux/                        # Stub CMakeLists.txt; prebuilt Xiph .so (x86_64)
├── windows/                      # Stub CMakeLists.txt; prebuilt Xiph .dll/.lib
│
├── .gitattributes                # LF line endings on every platform: the tests read the sources
├── pubspec.yaml                  # Package manifest
└── analysis_options.yaml         # Dart linting rules
```

## Architecture

### Platform Abstraction
The plugin uses a platform abstraction pattern:

1. **Main Interface** (`lib/src/flutter_recorder.dart`): `Recorder` singleton class
2. **Abstract Implementation** (`lib/src/bindings/recorder.dart`): `RecorderImpl` abstract class
3. **IO Implementation** (`lib/src/bindings/recorder_io.dart`): Uses `dart:ffi` to call native code
4. **Web Implementation** (`lib/src/bindings/recorder_web.dart`): Uses WASM and JS interop

### Native Layer
- `hook/build.dart` compiles every `.cpp` of `src/` and `src/filters/` and `src/pffft/pffft.c` into one shared library, `flutter_recorder_plugin`, bundled as a native code asset. No CMake, Gradle or CocoaPods step compiles C++.
- FFI bindings are generated by `tool/ffigen.dart` from `src/flutter_recorder.h` as `@Native` externals, looked up in the asset `package:flutter_recorder/src/flutter_recorder.h`.
- The native state is process-global: one `Capture`, one `Filters` list, one `Analyzer` singleton. There is one recorder per process, whatever the number of isolates or engines. `capture` and the `Analyzer` are never destroyed. When the process ends without `deinit()`, `deinitAtExit()` (`src/flutter_recorder.cpp`), registered with `atexit()` by the first successful `init`, closes the device and an open recording before any static object is destroyed. Not on Windows, where the exit functions of a DLL run after `ExitProcess` has ended the device's thread, and not on the web.
- Native code manages audio capture via miniaudio, FFT analysis, the filters, and the WAV and Ogg Opus writers.
- Dart callbacks are `NativeCallable.listener`s: the native call posts its arguments to the isolate and returns; the Dart function runs later on the isolate. Stream chunks and visualization packets are `malloc` blocks the Dart side frees with `flutter_recorder_nativeFree`; a chunk no Dart callable can take is freed by its trampoline (on the web C++ frees a chunk after posting a copy, and a visualization packet is read from the analyzer's buffers).
- On Android, iOS and macOS a small plugin class (`FlutterRecorderPlugin`) is registered next to the code asset. It compiles no audio code: it tells the native side about the `FlutterEngine` lifecycle (see below). Linux and Windows have no plugin class.

### Web Layer
- C++ code compiled to WebAssembly using Emscripten, in two flavors: single-threaded (`libflutter_recorder_plugin`) and multi-threaded (`libflutter_recorder_plugin_mt`: pthreads, AudioWorklet, `SharedArrayBuffer`, `ASYNCIFY`, `emmalloc`).
- `web/init_recorder_module.dart` loads the multi-threaded flavor when the page is cross-origin isolated, the single-threaded one otherwise, and exposes the module as `RecorderModule` and its readiness as `self.flutter_recorder_ready`.
- Silence, stream and device events are posted from C++ to a Web Worker (`web/worker.dart`), which posts them back to the page, where `lib/src/worker/worker.dart` turns them into a Dart stream. Visualization packets are delivered by a direct JS call on the main thread.
- In the multi-threaded build a stream chunk of the audio thread waits for the event loop of the main thread, while the main thread sends the end of a stream itself: `flutter_recorder_sendStreamToWorker` holds that back until the chunks posted before it have been handled.
- JS interop bridges Dart and WASM (`lib/src/bindings/js_extension.dart`).
- miniaudio calls `getUserMedia` itself, once for each device it opens, and does not stop the tracks. `WebMicrophone` (`lib/src/bindings/web_microphone.dart`) hooks it to set the constraints of `WebInputPreset` and to stop the stream at `deinit()`. The hook sees the calls of the whole page: a code path that makes the module open the device calls `beginOpening()` first, so that the recorder's call is told from those of the app, which are left as they are.

### Engine Lifecycle and Dart Callbacks
A hot restart or a destroyed `FlutterEngine` takes the Dart isolate away without asking native code first, while native threads may still hold its callables. Two pieces deal with that:

- **The Dart callback gate** (`src/dart_callback_gate.h`). Every call of a Dart callable is wrapped in an `InvocationPass` (a shared lock, plus a check that the registration's generation is still the live one). Publishing or retiring the callables takes a `Registration` (the exclusive lock). A registration is owned by an engine id; retiring is refused to an engine that does not own it. The retire functions clear the callables with the `Registration` held, and stop the visualization only after they have released it (`Analyzer::disableIfRetired()`): stopping joins the Analyzer worker, which takes the gate shared before every packet. If another engine has registered by then, its visualization is left alone. The gate compiles away on the web.
- **The lifecycle entry points** (`src/engine_lifecycle.h`), reached from Dart over FFI, from `FlutterRecorderPlugin.java` over JNI, and from `FlutterRecorderPlugin.mm`:
  - `flutter_recorder_prepareEngineInit` / `...ForRequest` — record which engine owns the recorder. On iOS/macOS Dart asks the plugin class to do it over the `flutter_recorder/engine_lifecycle` method channel (`darwin_engine_lifecycle.dart`), quoting the shutdown epoch it read, so that a request overtaken by a shutdown is refused.
  - `flutter_recorder_clearDartCallbackRegistrationsForEngine` — retire the callables of an engine (Android `onPreEngineRestart`; the Darwin handshake; macOS `applicationWillTerminate`). `Recorder.init()` calls the all-engines form when it finds the device already initialized, which is what a hot restart looks like from Dart.
  - `flutter_recorder_requestEngineTeardownForEngine` — retire the callables and deinitialize the recorder on a thread of its own (Android `onEngineWillDestroy` / `onDetachedFromEngine`; iOS `detachFromEngineForRegistrar`; macOS `dealloc`). The thread does nothing if another engine has called `prepareEngineInit` since the request (the generation changed): that engine's `init` closes what is left. It is joined by the next request, by `flutter_recorder_init` and at exit.
  - `flutter_recorder_retireDartCallbacksFinalizer` — a `NativeFinalizer` that `recorder_io.dart` attaches to a token it holds while its callables are registered: it runs if the isolate goes away without `deinit()`.
- `recorder_io.dart` closes its callables only after it has retired their registration itself (`disposeNativeCallables()`, called by `deinit()` and before new callables are registered): the per-engine form, or the all-engines form when the engine id is unknown. It closes them behind the calls already queued on the isolate, since closing a callable drops its queued calls, and with them the end of a stream and the memory of every chunk and packet. After the retirement the queued stream chunks are still delivered; the other events are not.

### Threading Model

**Threads**

| Thread | What runs on it |
|--------|-----------------|
| Audio thread (miniaudio's device thread) | `data_callback()` in `src/capture.cpp`, with 1024-frame blocks: loopback copy, filters, level, `Analyzer::onAudioData`, streaming, silence detection, recording. Device notifications (`Capture::notification_callback`) are called by miniaudio from whichever thread the backend reports on. |
| Dart isolate thread | Every `flutter_recorder_*` call made over FFI, and later the Dart side of every callback. |
| Analyzer worker | `Analyzer::workerThreadFunc` (native platforms only): started by `setVisualizationEnabled(true)`, joined by `setVisualizationEnabled(false)`. Copies the latest window out of the ring buffer, runs the FFT, copies the result into a packet of its own (one `malloc` block, see `dartVisualizationCallback_t` in `src/enums.h`) and calls the Dart visualization callable. It polls every 3 ms and sleeps 12 ms after each packet. |
| Teardown thread | A `std::thread` started by `flutter_recorder_requestEngineTeardownForEngine`; with `device_lifecycle_mutex` held, deinitializes the recorder unless another engine has prepared an init since. Joined by the next request, by `flutter_recorder_init` and at exit. |
| Platform thread | The JNI calls of `FlutterRecorderPlugin.java` and the Objective-C++ calls of `FlutterRecorderPlugin.mm` listed above. |
| Finalizer thread | `flutter_recorder_retireDartCallbacksFinalizer`, run by the Dart VM. |
| Web | Single-threaded build: everything on the main thread. Multi-threaded build: the audio callback runs on the AudioWorklet thread; events are posted to the main thread with `emscripten_audio_worklet_post_function_*`. There is no Analyzer worker on the web: the FFT runs inside the audio callback and the packet is delivered on the main thread. |

**Shared state and the lock that protects it**

| State | Protected by | Who takes it |
|-------|--------------|--------------|
| `streamBuffer`, `Capture::streamOpusPipeline`, `isStreamingData`, `streamingFormat` | `streamMutex` (`src/capture.cpp`) | Audio thread while it buffers and sends a chunk; `startStreamingData` / `stopStreamingData`, which build the buffer or the pipeline before taking it and destroy the old ones after; with it held, they send what the stream that ends still holds (a last, shorter PCM chunk; the Opus encoder flushed). `Capture::dispose` leaves the stream alone while `reinitDevice` opens the device again (`mReopening`). |
| `circularBuffer`, `pre_roll_owed`, `pre_roll_scratch`, the use of `Capture::wav` and `Capture::opusWriter`, `isRecording`, `isRecordingPaused`, `recordingFormat`, the silence state (`delayed_silence_started`, `silence_frames`) and options (`isDetectingSilence`, `silenceThresholdDb`, `silenceDuration`, `secondsOfAudioToWriteBefore`) | `recordMutex` (`src/capture.cpp`) | Audio thread for silence detection and writing; the calls that start, pause or stop a recording or set the silence options. `closeRecording()` writes what is owed and clears `isRecording` under the lock, then closes the writers without it. `setSecondsOfAudioToWriteBefore()` builds the new buffers before it takes the lock and frees the old ones after. |
| The list `Filters::filters` | `Filters::mutex` | Audio thread while it runs the list; `addFilter` / `removeFilter` / `setFormat` for the moment they change it (a filter is built before and destroyed after, without the lock). `flutter_recorder_init` calls `setFormat` with the sample rate and the channels of the device: a filter is made for them. The control thread reads the list without the lock: control calls are expected from one thread. |
| The echo canceller's `State` (the Speex state, its FIFOs and buffers) and its parameters | `EchoCancellation::mMutex` | Audio thread in `processDuplex`; `feedPlaybackData` (it converts and mixes before taking it); the parameter setters and getters. A `State` is built when the filter is made, or for a new filter length, without the lock, and swapped in with it. |
| AutoGain parameters and metrics, `energy_db`, `is_silent`, `Capture::mInited`, `Capture::isLoopbackEnabled` | atomics | — |
| `nativeSilenceChangedCallback`, `nativeStreamDataCallback`, `nativeDeviceNotificationCallback` (`src/event_callbacks.h`): the trampoline to call for an event, null while no callbacks are registered | atomics, each loaded once into a local before it is tested and called | Audio thread and notification thread (load); the setters and the retire functions (store). |
| Analyzer ring buffer (`m_ringBuffer`, `m_writeIndex`, `m_writeLimit`, `m_readIndex`) | Single writer (audio thread), single reader (worker), no lock: the samples are relaxed atomics; the writer publishes the end of a block in `m_writeLimit` before writing it (a release fence) and in `m_writeIndex` after; the worker, after its copy (an acquire fence), drops a window the writer came round to | — |
| Analyzer run state and its buffers | `Analyzer::m_controlMutex`, held for the whole of `setVisualizationEnabled()` and `disableIfRetired()`. Inside it, `m_running` / `m_shouldStop` / `m_inFlightAudioCallbacks`: disabling clears the flag, joins the worker, waits for an audio callback in flight (`m_running` and the counter are sequentially consistent: each side writes one and reads the other), then frees the buffers. On the web a run serial (`isRun`, `tryBeginDispatch`, `finishDispatch`) guards the delivery. | Every thread that starts or stops the visualization: the Dart thread, the retire functions (platform thread, finalizer), the teardown thread. Never the audio thread or the worker. |
| The Dart callables (`dart*Callback`, `Analyzer::m_callback`) and their generation | The gate of `src/dart_callback_gate.h`: shared for a call, exclusive to publish or retire | Audio thread and Analyzer worker (shared); the setters and the retire functions (exclusive). |
| `nativeInitOwnerEngineId`, `engineInitGeneration`, `engineShutdownEpoch`, the teardown thread object | `engine_lifecycle_mutex` (`src/flutter_recorder.cpp`) | The lifecycle entry points, `flutter_recorder_init`, the teardown thread. |
| The capture device being opened, started, stopped or closed | `device_lifecycle_mutex` (`src/flutter_recorder.cpp`) | `flutter_recorder_init`, `_deinit`, `_start`, `_stop`, `_setLoopback` (Dart thread), the teardown thread, `deinitAtExit()` (the thread that ends the process). Never the audio thread. They take it as a `DeviceLock`, which locks nothing on the web: opening the device suspends the call there (`ASYNCIFY`) and the page can make another on the same thread. |

`FastMutex` (`src/fast_mutex.h`) is `std::recursive_mutex` on native platforms. In the multi-threaded web build it is a recursive spin lock keyed on the thread's TLS base, because the AudioWorklet thread cannot wait on a futex.

Lock order, as the code takes them: the audio thread holds `Filters::mutex` and then takes `EchoCancellation::mMutex`; it holds `streamMutex` or `recordMutex` and then takes the gate shared (to call the stream or silence callable); `startStreamingData` and `stopStreamingData` do the same on the control thread, for the end of a stream. The gate is taken exclusively only by threads that hold none of the capture locks, and is never held while the Analyzer worker is joined (`Analyzer::m_controlMutex` is taken without the gate; `disableIfRetired()` takes the gate shared, for a moment, with it held). `device_lifecycle_mutex` comes before everything else a control call takes: `engine_lifecycle_mutex`, the gate, `Analyzer::m_controlMutex`, the capture locks; the teardown thread is joined with neither lifecycle mutex held.

**Rules for the audio callback**

- **No device control.** miniaudio forbids starting, stopping, uninitializing or initializing a device, and `ma_context_get_device_info()`, from inside the callback (`src/miniaudio.h`, "never stop or start the device from inside the callback").
- **No waiting.** No `join`, sleep, condition variable or lock other than the ones in the table. In the multi-threaded web build the callback runs on the AudioWorklet thread, where a futex wait aborts the module: only `FastMutex` there; the heap is usable because that build links `emmalloc`; a function-local static must be built before the device exists (`Capture::init` builds the `Analyzer` singleton for this reason).
- **Dart only through the trampolines.** `silenceChangedCallback`, `streamDataCallback` and `deviceNotificationCallback` in `src/flutter_recorder.cpp`, and `Analyzer::dispatchToDart`, take an `InvocationPass` before they load the callable. Never store or call a Dart callable anywhere else. The audio thread reaches the first three through the atomic `native*Callback` pointers: load one once, then test and call the local, since a retirement can clear it in between.
- **Pass values, or memory the receiver owns.** The Dart function runs after the native call has returned, so a pointer must stay valid until Dart has read it: silence and notification events carry values; a stream chunk and a visualization packet are `malloc` blocks Dart frees, and that the trampoline frees when it cannot hand them over.
- **Every lock in the table is shared with a control call.** A control call that does slow work while holding one keeps the audio thread waiting for that long.
- The callback allocates nothing but the block of each stream chunk or Opus packet it hands to Dart: the filters, the Opus pipeline and the writers size their buffers on the thread that makes or starts them (`test/cpp/audio_thread_alloc_test.cpp` checks it from the first callback of each feature). Keep it so: size a new buffer when its feature starts. The callback still writes the file: the WAV and Ogg writers write from the audio thread under `recordMutex`. The seconds kept from before a sound (`secondsOfAudioToWriteBefore`) are not written in one callback: they become owed (`pre_roll_owed`) and each callback writes at most four times its own length of them, with what it records queued behind; pausing, stopping or setting new seconds writes the rest on the calling thread.

Control calls (everything in `src/flutter_recorder.h`) are not serialized with each other: they are expected from one thread at a time, the Dart isolate. Only the entry points of `src/engine_lifecycle.h` are meant to be called from other threads. The exception is the device: `init`, `deinit`, `start`, `stop` and `setLoopback` take `device_lifecycle_mutex`, because the teardown thread of a destroyed engine closes the device too, and so does `deinitAtExit()`, on the thread that ends the process.

## Build Commands

### Development Setup
```bash
# Install dependencies
dart pub get

# Generate FFI bindings (after modifying src/flutter_recorder.h)
dart run tool/ffigen.dart

# Format code
dart format .

# Apply automatic fixes
dart fix --apply

# Analyze code
dart analyze

# Run the tests (builds the C++ harnesses with the host compiler)
flutter test
```

The native library needs no command of its own: `hook/build.dart` runs as part of `flutter run`, `flutter build` and `flutter test`.

### Running the Example
```bash
cd example

# Android
flutter run -d android

# iOS
flutter run -d ios

# macOS
flutter run -d macos

# Linux
flutter run -d linux

# Windows
flutter run -d windows

# Web (WASM)
flutter run -d chrome --wasm \
  --web-browser-flag '--disable-web-security' \
  -t lib/main.dart --release
```

### Web Build (WASM)
```bash
# Everything: worker, loader, both WASM flavors
sh ./build_all_web.sh

# Or one at a time
cd web && sh ./compile_wasm.sh                   # SKIP_ST=1 or SKIP_MT=1 builds one flavor
cd web && sh ./compile_worker.sh
cd web && sh ./compile_init_recorder_module.sh
```

**Note**: Web builds require Emscripten SDK installed. `compile_wasm.sh` clones the Ogg, Opus and SpeexDSP sources into `xiph/` at pinned commits if they are missing. The generated files in `web/` are checked in and listed as assets in `pubspec.yaml`: rebuild them after changing `src/`.

### FFI Binding Regeneration
If you modify `src/flutter_recorder.h`, regenerate the Dart bindings:

```bash
# Standard method
dart run tool/ffigen.dart

# With custom GCC path (if needed, on Linux)
export CPATH="$(clang -v 2>&1 | grep "Selected GCC installation" | rev | cut -d' ' -f1 | rev)/include"
dart run tool/ffigen.dart
```

A function added to the header is exported by the web build too (`FFI_PLUGIN_EXPORT` marks it as used): rebuild the web module and declare the function in `lib/src/bindings/js_extension.dart`. The same when the parameters of a function change: the modules are built with assertions, and a call with another number of arguments aborts them (`test/web_build_test.dart` compares the three).

### Xiph Libraries
Ogg, Opus and SpeexDSP are prebuilt and checked in for each platform (`android/libs/<abi>`, `ios/Frameworks`, `macos/libs`, `linux/libs`, `windows/libs`), with an `fr_` prefix where they are shared libraries so that they do not collide with other plugins. `xiph/build_*.sh` rebuild them. On desktop an app can link the system libraries instead, with a user define in its `pubspec.yaml`:

```yaml
hooks:
  user_defines:
    flutter_recorder:
      linux_use_system_xiph: true   # also macos_use_system_xiph, windows_use_system_xiph
```

## Code Style Guidelines

### Dart
- **Linter**: Uses `very_good_analysis` (strict Flutter/Dart linting rules)
- Configuration: `analysis_options.yaml` includes `package:very_good_analysis/analysis_options.yaml`
- Key rules:
  - `always_specify_types`: Types must be explicit
  - `camel_case_types`: Classes use UpperCamelCase
  - `public_member_api_docs`: Public APIs require documentation
  - `avoid_positional_boolean_parameters`: Use named parameters for booleans
  - `sort_constructors_first`: Constructors before other members

### C++
- Standard: C++17
- Use `FFI_PLUGIN_EXPORT` for all exported functions
- Header guards required (e.g., `#ifndef FLUTTER_RECORDER_H`)
- Prefer `std::unique_ptr` for memory management
- Use `nullptr` instead of `NULL`
- State shared with the audio thread goes under one of the locks of the threading model, or is atomic
- `src/miniaudio.h`, `src/pffft/` and the Xiph libraries are third party: do not edit them

### Documentation
- All public Dart APIs must have doc comments (`///`)
- C++ headers document the C API surface
- README.md contains setup and usage examples

## Testing

The project has both automated and manual tests.

### Automated Tests

Run with `flutter test` in the repository root. No test opens a capture device. Several build a C++ harness from `test/cpp/` with the host compiler (`c++`, `cc`) in a temporary folder and run it; such a test is skipped where its harness cannot be built (see each entry).

- **Dart tests** (`test/`):
  - `aec_loopback_and_device_enum_test.dart` — reads `src/` for the contracts of echo cancellation, loopback and device enumeration (duplex only with loopback, the enumeration context, the freeing of names); the Dart API before `init`; builds and runs `test/cpp/device_list_test.cpp` (macOS and Linux) with ASan/UBSan.
  - `analyzer_test.dart` — the defaults of the FFT smoothing and decibel range getters; that the Android flags keep `-fno-finite-math-only`; builds and runs `test/cpp/analyzer_test.cpp` (not on Windows) with the flags of the build hook, with those of Android, and as WebAssembly under Node when `emcc` and `node` are installed.
  - `android_input_preset_test.dart` — stable native values of `AndroidInputPreset`, `IosInputPreset` and `WebInputPreset`.
  - `audio_data_container_test.dart` — the conversions of `AudioDataContainer` between PCM formats.
  - `audio_visualization_test.dart` — `VisualizationKind`, `VisualizationChannel` and `AudioVisualizationData`.
  - `autogain_metadata_test.dart` — `AutoGainEnum` indices, writable/metric separation, and filter parameter count.
  - `callback_retire_test.dart` — builds and runs `test/cpp/callback_retire_test.cpp` (macOS and Linux) in a plain and a ThreadSanitizer build.
  - `capture_input_format_test.dart` — reads `src/capture.cpp`: the callback reads the block as float only for f32 capture.
  - `capture_threading_test.dart` — reads `src/capture.cpp` (and `filters.cpp`, `capture.h`) for the locks of the threading model: which lock the audio callback and each control call take, and in which order the writers are closed. Then builds and runs `test/cpp/api_race_test.cpp` (macOS and Linux) in a ThreadSanitizer and an AddressSanitizer + UBSan build (with `alloc_dealloc_mismatch=1`, and LeakSanitizer on Linux), and `test/cpp/audio_thread_alloc_test.cpp` (macOS and Linux) with the flags of the build hook.
  - `darwin_engine_lifecycle_test.dart` — the iOS/macOS engine handshake of `darwin_engine_lifecycle.dart`, against a mocked method channel.
  - `engine_teardown_test.dart` — builds and runs `test/cpp/engine_teardown_test.cpp` (macOS and Linux) in a plain build (miniaudio's assertions on), a release build and a ThreadSanitizer build.
  - `exit_test.dart` — builds and runs `test/cpp/exit_test.cpp` (macOS and Linux) in a plain, an AddressSanitizer + UBSan (LeakSanitizer on Linux) and a ThreadSanitizer build; after a run that recorded, reads the WAV header: the file was closed.
  - `echo_cancellation_metadata_test.dart` — `EchoCancellationEnum` indices, parameter count and ranges.
  - `fast_mutex_test.dart` — builds `test/cpp/fast_mutex_test.cpp` as WebAssembly with pthreads and runs it under Node, when `em++` and `node` are installed; reads `src/fast_mutex.h` and `web/compile_wasm.sh` for the define that selects the spin lock in the multi-threaded build.
  - `ffi_memory_test.dart` — reads `recorder_io.dart`: the callables are retired before they are closed, and the path given to `startRecording` is freed. Calls the callables as native code does and disposes them at once: the queued stream chunks are delivered, in order, the other events are not, and nothing leaks (not on Windows). Calls `listCaptureDevices()` and `getFilterParamNames()` thousands of times and checks that the C heap in use does not grow (`malloc_zone_statistics` on macOS, `mallinfo2` on Linux; skipped elsewhere).
  - `echo_cancellation_test.dart` — a NaN or infinite filter parameter set from Dart changes nothing; on macOS it builds and runs `test/cpp/echo_cancellation_test.cpp` with ASan/UBSan, with the flags of the build hook and with those of Android.
  - `lifecycle_test.dart` — builds and runs `test/cpp/lifecycle_cycles_test.cpp` (macOS and Linux): in a plain build the heap in use must not grow over 20 cycles (`malloc_zone_statistics` on macOS, `mallinfo2` on Linux), and on macOS `leaks --atExit` must find no leak, and must find the stream chunks a control run keeps; in an AddressSanitizer + UBSan build (with `alloc_dealloc_mismatch=1`, and LeakSanitizer on Linux, which must also see the control run's chunks) there must be no report.
  - `opensl_capture_shutdown_test.dart` — reads `src/miniaudio.h` for the order in which the OpenSL capture is stopped.
  - `recorder_device_notification_test.dart` — `RecorderDeviceNotification` values and the notification stream.
  - `recording_streaming_format_test.dart` — `RecordingFormat` and `StreamingFormat` values.
  - `recording_test.dart` — builds and runs `test/cpp/circular_buffer_test.cpp` (not on Windows) and, on macOS, `test/cpp/recording_test.cpp`, both with ASan/UBSan (with `max_allocation_size_mb=256`), and its `seconds` case again with the flags of Android; reads `src/` for the contracts of the recording and of silence detection.
  - `skills_install_test.dart` — the installer of the agent skills (`bin/skills.dart`).
  - `system_xiph_test.dart` — on Linux and macOS, runs the build hook with `<os>_use_system_xiph`; skipped unless `pkg-config` finds `ogg`, `opus` and `speexdsp`.
  - `web_build_test.dart` — the two glue files checked into `web/` have what the Dart code reads, and the options `web/compile_wasm.sh` must keep (no `EXPORT_ALL`, `emmalloc` for the multi-threaded build, `ASYNCIFY` only there). Each function of `src/flutter_recorder.h` takes, in both modules and in `js_extension.dart`, the number of arguments the header gives it: the modules are built with `ASSERTIONS`, which abort on a call with another number, so a module not rebuilt after a signature changed fails here. When `node` is installed, runs `test/js/web_param_names.js` against both modules.
  - `web_microphone_test.dart` — when `node` is installed, compiles `test/js/web_microphone_exports.dart` with `dart compile js` and runs `test/js/web_microphone_test.js` against it.
  - `web_browser_test.dart` — opens `test/js/browser_test.html` in a headless Chrome or Chromium with its fake microphone (macOS and Linux, when one is installed or `CHROME_EXECUTABLE` is set; skipped too when the browser gives no audio): what Node cannot run of the multi-threaded module, the AudioWorklet thread and the calls made while a device opens.
  - `visualization_lifetime_test.dart` — builds and runs `test/cpp/visualization_lifetime_test.cpp` (macOS and Linux) with ASan/UBSan, and LeakSanitizer on Linux.
  - `windows_native_loading_test.dart` — on Windows, the library and its bundled DLLs load.
- **Test helpers** (`test/helpers/`): `native_harness.dart` builds a harness of `test/cpp/` with every plugin source of `src/` and miniaudio's null backend alone, in a plain, AddressSanitizer + UBSan, ThreadSanitizer, release or Android-flags build, and runs it with a time limit. macOS links the Xiph libraries of `macos/libs`; Linux the system ones through `pkg-config` (or `linux/libs` on x86-64). Not on Windows. The ThreadSanitizer build uses clang on Linux when it is installed: with GCC's libtsan, any `setjmp` ends with SIGILL where glibc is built for Branch Target Identification (Fedora on Apple silicon). Such harnesses include `test/cpp/plugin_harness.h` (the C API, the audio callback, a watchdog that turns a hang into an exit code).
- **C++ harnesses** (`test/cpp/`), standalone programs with no audio device; the header comment of each has the command to build it by hand:
  - `analyzer_test.cpp` — the FFT level, smoothing (attack and decay) and decibel range of the Analyzer, and blocks with another number of channels than it was enabled with, fed with frames; its worker thread is real. Run by `test/analyzer_test.dart`.
  - `autogain_test.cpp` — the AutoGain filter. No Dart test runs it: compile it with the AutoGain filter sources and miniaudio headers, then run the resulting binary.
  - `audio_thread_alloc_test.cpp` — counts what the thread inside the real `data_callback()` allocates (macOS: libmalloc's `malloc_logger`; Linux: `malloc` and its family interposed), from the first callback after each feature starts: nothing, AutoGain, echo cancellation with and without a reference, WAV and Ogg Opus recording, a pre-roll written after a silence (WAV and Ogg Opus), silence detection, the visualization, PCM and Opus streaming. Expected: nothing but one block per stream chunk delivered. Run by `test/capture_threading_test.dart`.
  - `api_race_test.cpp` — one thread calls the real `data_callback()` (tone, then silence) and reports device notifications, the main thread calls the C API: `callbacks` (register and retire while streaming with silence detection on), `stream`, `record`, `filters`, `viz` (enable and disable the visualization while the audio thread, not paced, comes round the analyzer's ring; the signal is a ramp, and a window that mixes two laps fails it). Run by `test/capture_threading_test.dart`.
  - `callback_retire_test.cpp` — retires the Dart callbacks (per engine, all engines, the finalizer, and with another thread starting and stopping the visualization) while the Analyzer worker runs; a hang fails it. `handover`: the next engine registers and enables the visualization while the first one is being retired, and must keep it. Run by `test/callback_retire_test.dart`.
  - `device_list_test.cpp` — `flutter_recorder_listCaptureDevices` stops at the capacity it is given (arrays of exactly that size, so that AddressSanitizer catches an entry past it). Run by `test/aec_loopback_and_device_enum_test.dart`.
  - `circular_buffer_test.cpp` — `CircularBuffer`: order, overflow, whole frames, a model check. Run by `test/recording_test.dart`.
  - `engine_teardown_test.cpp` — an engine that captures is torn down and the next one initializes and starts the recorder at once or after a short delay, directly or as `Recorder.init()` does when it finds the device initialized; the teardown must leave the new device alone. Run by `test/engine_teardown_test.dart`.
  - `fast_mutex_test.cpp` — the spin `FastMutex` of the multi-threaded web build, as WebAssembly with pthreads: four threads count under the lock taken twice (exact count, a TLS base of its own for each thread, none 0), and `try_lock` from another thread is refused while the lock is held once or twice and granted after. Natively `FastMutex` is `std::recursive_mutex` and the file is not built. Run by `test/fast_mutex_test.dart`.
  - `exit_test.cpp` — the process ends, returning from `main`, with the recorder initialized, or capturing with a filter, the visualization, streaming, silence detection and a WAV recording, and without `deinit()`. It must end with exit code 0. Run by `test/exit_test.dart`.
  - `lifecycle_cycles_test.cpp` — whole init / use / deinit cycles, with the null device's own thread calling the audio callback: the device list and the filter parameter names, silence detection with a pre-roll, PCM and Opus streaming, the visualization (its packets read and freed), both filters with a reference, WAV and Ogg Opus recording with a pause, the callbacks retired and registered again while streaming, loopback on and off, then deinit. Prints the heap in use after every fifth cycle; `nofree` keeps the stream chunks, for the control run of the leak detectors. Run by `test/lifecycle_test.dart`.
  - `echo_cancellation_test.cpp` — the parameters of the Echo Cancellation filter (NaN and infinite values ignored, finite ones clamped) and the values `Filters` keeps for it. Links the SpeexDSP of `macos/libs`. Run by `test/echo_cancellation_test.dart`.
  - `visualization_lifetime_test.cpp` — reads queued visualization packets after the call that stops the visualization, resizes it, or stops the device, as a `NativeCallable.listener` does, and frees them. Run by `test/visualization_lifetime_test.dart`.
  - `recording_test.cpp` — plays the audio thread: calls `data_callback()` with a known signal and reads the WAV and Ogg Opus files back (silence, pre-roll, pause, restart; `seconds`: the bounds of `setSecondsOfAudioToWriteBefore`; `preroll`: 5 s kept are written over the next callbacks, never all in one, also when a silence, a stop, a pause, new seconds, the end of silence detection or the device opened again comes in between, also during a second silence; `tail`: every frame given to the stream is delivered, the PCM rest as a last, shorter chunk at the stop or before a stream started in its place, no chunk cut short when the device is opened again, and the last Opus packets carry the end of the audio). Links `src/capture.cpp` and the writers with only miniaudio's null backend. Run by `test/recording_test.dart`.
- **Node scripts** (`test/js/`), run with the modules checked into `web/`:
  - `web_param_names.js` — calls `_flutter_recorder_getFilterParamNames` as `recorder_web.dart` does, with an array of one pointer per parameter or shorter: the count, the names, and nothing written past the array. Run by `test/web_build_test.dart`, for both modules.
  - `web_microphone_test.js` — `WebMicrophone` against a fake `navigator.mediaDevices`: the call of the recorder gets its constraints and its stream is stopped at the close or when the device is opened again, also one allowed late; the calls and the streams of the app are left alone; a refusal reaches the caller unchanged. Run by `test/web_microphone_test.dart`.
- **Browser page** (`test/js/browser_test.html`): `deinit()` while `init()` is pending, `stop()` and `deinit()` while `setLoopback()` opens the device, and the end of a stream after the chunks the audio thread had posted, with the main thread kept busy. Run by `test/web_browser_test.dart`.

Sanitizers: AddressSanitizer + UBSan (`-fsanitize=address,undefined`) and ThreadSanitizer are separate builds. ThreadSanitizer builds: `callback_retire_test.cpp`, `api_race_test.cpp`, `engine_teardown_test.cpp`, `exit_test.cpp`.

### Manual Testing Checklist
1. Device enumeration (`listCaptureDevices`)
2. Initialization with different formats (`PCMFormat.f32le` recommended for visualization)
3. Start/stop audio capture
4. WAV and Ogg Opus recording with pause/resume
5. Real-time FFT and waveform visualization
6. Silence detection functionality
7. Audio streaming (PCM and Opus)
8. Filter activation/deactivation (Auto Gain, Echo Cancellation), loopback
9. Hot restart while capturing, and on Android/iOS destroying the engine
10. Cross-platform verification, both web flavors included

## CI/CD

Continuous integration is configured in [`.github/workflows/analyze.yaml`](.github/workflows/analyze.yaml), on pushes and pull requests to `main`. The job `build` runs on `ubuntu-latest` and performs:

- `flutter doctor` — verify Flutter installation.
- `flutter pub get` — install dependencies.
- Dart analyze with fatal warnings and infos (working directory: `lib/`).
- `dart format -o none --set-exit-if-changed .` — enforce formatting.
- `flutter pub publish --dry-run` — validate pub.dev requirements.

Three more jobs run `flutter test --concurrency=2`:

- `test-macos` (`macos-latest`): the harnesses, linked with the Xiph libraries of `macos/libs`; `leaks --atExit`.
- `test-linux` (`ubuntu-latest`, x86-64): installs `libasound2-dev`, `clang` and `pkg-config`, and lowers `vm.mmap_rnd_bits` to 28, without which ThreadSanitizer cannot map its memory on recent kernels. The harnesses link the prebuilt `linux/libs` and run under LeakSanitizer in their AddressSanitizer builds.
- `test-windows` (`windows-latest`, x64): the plugin built with MSVC and the bundled DLLs (`windows_native_loading_test.dart`); the harnesses are skipped.

No job has `emcc`: the WebAssembly cases are skipped in CI. `node` is on the runners, so the Node scripts run, and so is Chrome on the macOS and Linux ones, for `web_browser_test.dart`.

## Platform-Specific Notes

### Android
- Requires `RECORD_AUDIO` permission in `AndroidManifest.xml`
- Supports Android 15 16k page size (configured in `hook/build.dart`)
- Built with `-ffast-math -fno-finite-math-only`: the second flag keeps the `std::isfinite` checks, which `-ffast-math` alone removes
- `FlutterRecorderPlugin.java` listens to the engine (`onPreEngineRestart`, `onEngineWillDestroy`, `onDetachedFromEngine`) and calls the lifecycle entry points over JNI
- The prebuilt `libfr_ogg.so`, `libfr_opus.so` and `libfr_speexdsp.so` are bundled as code assets, per ABI
- With the `voiceCommunication` input preset and the default device the capture uses the OpenSL backend instead of AAudio (`Capture::init`)

### iOS / macOS
- Requires `NSMicrophoneUsageDescription` in `Info.plist`
- macOS: Enable "Audio input" capability in entitlements
- miniaudio is compiled as Objective-C++ (`src/flutter_recorder_miniaudio_objc.mm`) into a static library that the plugin library links; `ios/miniaudio_objc_prefix.h` is force-included to rename miniaudio's Objective-C class, so that it does not clash with other plugins that embed miniaudio
- The plugin does not configure the `AVAudioSession`, unless an `iosInputPreset` is passed to `init()`
- `FlutterRecorderPlugin.mm` (podspec and Swift package) handles the `flutter_recorder/engine_lifecycle` method channel and requests the teardown when the engine goes away; its references to the C API are resolved at load time (`-undefined dynamic_lookup`)

### Linux
- Uses ALSA: the ALSA development package is needed to build (`libasound2-dev`); PulseAudio is disabled in miniaudio (`MA_NO_PULSEAUDIO`)
- The prebuilt Xiph libraries are x86_64 only: on other architectures use `linux_use_system_xiph`
- Avoid Flutter snap installation (use official installer)

### Windows
- The prebuilt `fr_ogg.dll`, `fr_opus.dll` and `fr_speexdsp.dll` are bundled as code assets; `windows_use_system_xiph` links vcpkg's instead

### Web
- Add to `web/index.html`:
```html
<script src="assets/packages/flutter_recorder/web/init_recorder_module.dart.js" defer></script>
```
- The loader picks the build flavor. The multi-threaded one needs a cross-origin isolated page (`Cross-Origin-Opener-Policy: same-origin`, `Cross-Origin-Embedder-Policy: require-corp`); a page that loads a glue script itself gets that one
- WASM assets are listed in `pubspec.yaml` with `platforms: [web]`
- `feedPlaybackData` does nothing on the web

## Common Patterns

### Using the Recorder (Singleton)
```dart
// Initialize
await Recorder.instance.init(
  format: PCMFormat.f32le,  // Required for visualization
  sampleRate: 22050,
  channels: RecorderChannels.mono,
);

// Start capture
Recorder.instance.start();

// Start recording to file (WAV by default)
Recorder.instance.startRecording(
  completeFilePath: '/path/to/file.opus',
  format: RecordingFormat.opusOgg,
);

// Get real-time data
final volume = Recorder.instance.getVolumeDb();
Recorder.instance.setVisualizationEnabled(true);
Recorder.instance.audioVisualizationEvents.listen((data) {
  final fft = data.fftData;   // FFT bins, 0.0 to 1.0
  final wave = data.waveData; // samples, -1.0 to 1.0
});

// Stream the audio
Recorder.instance.uint8ListStream.listen((chunk) { /* ... */ });
Recorder.instance.startStreamingData(format: StreamingFormat.pcm);

// Stop
Recorder.instance.stopStreamingData();
Recorder.instance.stopRecording();
Recorder.instance.stop();
Recorder.instance.deinit();
```

### Silence Detection
```dart
Recorder.instance.setSilenceDetection(
  enable: true,
  onSilenceChanged: (isSilent, decibel) {
    print('Silence: $isSilent, dB: $decibel');
  },
);
Recorder.instance.setSilenceThresholdDb(-27);
Recorder.instance.setSilenceDuration(0.5);
```

### Audio Filters
```dart
// Activate filter
Recorder.instance.filters.autoGainFilter.activate();

// Set parameter
Recorder.instance.filters.autoGainFilter.targetRms.value = 0.6;

// Deactivate
Recorder.instance.filters.autoGainFilter.deactivate();
```

## Security Considerations

1. **Microphone Permissions**: Always request permission before initializing on mobile platforms
2. **File Path Validation**: The plugin validates file paths platform-specifically (Windows reserved names, invalid characters, etc.)
3. **Web Security**: Use `--disable-web-security` only for local development with web platform
4. **Memory Safety**: Memory that crosses the FFI has one owner: what native code allocates for Dart (stream chunks, visualization packets, parameter names) is freed by Dart with `flutter_recorder_nativeFree`; what Dart allocates for a call it frees after the call

## Release Process

1. Update version in `pubspec.yaml`
2. Update `CHANGELOG.md` with changes
3. Rebuild the web assets (`build_all_web.sh`) if `src/` changed
4. Run `dart analyze` to ensure no issues
5. Run `dart format .` to ensure consistent formatting
6. Run `flutter test`
7. Test on all target platforms using the example app
8. Tag release and publish to pub.dev

## Resources

- **Repository**: https://github.com/alnitak/flutter_recorder
- **Pub Package**: https://pub.dev/packages/flutter_recorder
- **miniaudio**: https://github.com/mackron/miniaudio
- **Web Example**: https://marcobavagnoli.com/flutter_recorder/

## Related Agent Customizations

The repository ships agent skills for the *users* of the package, in `skills/`: `flutter-recorder-setup`, `-recording`, `-streaming`, `-silence-detection`, `-visualization`, `-autogain`, `-echo-cancellation` and `-idioms`. Each is a folder with a `SKILL.md` that has a `version:` field.

- `dart run flutter_recorder:skills` (`bin/skills.dart`) installs or updates them in the agent folders of an app (`.claude`, `.cursor`, `.codex`, `.opencode`, `.cline`, `.gemini`, or `.agents` when none exists); `--check` only reports.
- When the content of a skill changes, bump its `version:`, or installed copies are not offered the update.
- When the public API changes, update the skills that teach it.

There are no agent customizations for working *on* this repository other than this file.

## Maintainer

- Marco Bavagnoli (@lildeimos)

---

*This documentation is intended for AI agents working on the flutter_recorder project. For user-facing documentation, see README.md.*
