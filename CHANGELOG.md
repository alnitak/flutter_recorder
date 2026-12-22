## 2.2.0 (22 Dec 2026)
- fix: `stop()`, `setVisualizationEnabled(false)`, or enabling the visualization again with another window size, could deliver one packet of garbage to the visualization listeners, or crash.
- fix: the app could freeze at a hot restart, or when its engine was destroyed, while the audio visualization was on (an ANR on Android).
- fix: the app could crash at a hot restart, or when its engine was destroyed, while streaming or detecting silence; the stream chunks produced at that moment are no longer leaked.
- fix: initializing the recorder right after a Flutter engine that used it was destroyed (a recreated Activity, add-to-app) could hang, crash, or leave the new recorder closed.
- fix: a small memory leak at every `startRecording()`, and a possible crash when a device notification (a route change, an interruption) arrived during `deinit()`.
- fix: `listCaptureDevices()` leaked about 3.5 KB at every call, and could write past its buffers when the system reported many devices (more than 50 on the web).
- fix: with silence detection and `setSecondsOfAudioToWriteBefore()`, the seconds kept from before a sound are written over the following moments instead of all at once, which could drop audio, most of all with Ogg Opus recordings.
- fix: `setSecondsOfAudioToWriteBefore()` with a very large or infinite value could crash the app. The value is now at most 60 seconds, and NaN or infinite values are ignored.
- fix: an app that quit while the recorder was initialized, without calling `deinit()`, could crash on exit (macOS, Linux), or hang if it was capturing (Windows). A recording still open is now closed when the app quits, except on Windows.
- improve: echo cancellation, Ogg Opus recording and streaming no longer allocate memory on the audio thread while capturing, which lowers the risk of dropouts.
- fix: `stopStreamingData()` no longer drops the end of the stream: what is left comes as a last event, a shorter PCM chunk or the last Opus packets, also when `deinit()` follows at once. `setLoopback()` no longer ends and restarts the stream.
- fix web: `getFilterParamNames()` returned wrong or empty names and corrupted memory; with the Auto Gain filter it could hang the page.
- fix web: a microphone or camera request refused by the browser (a blocked permission, a missing device) could leave the app waiting forever. Thanks to @ab-famedly and @td-famedly #77
- fix web: the recorder no longer changes the camera and microphone requests of the app. After `init()`, asking for the camera alone also asked for the microphone, and `webInputPreset` was applied to the app's own audio too.
- fix web: `deinit()` stops the microphone of the recorder only. Before, it could stop the app's own camera or microphone, for example during a video call, and leave the recorder's one on.
- fix windows: the plugin did not build on Windows on Arm (with `windows_use_system_xiph`).

## 2.1.1 (20 Dec 2026)
- fix(aec): ignore non-finite filter parameters and lock getParamValue. Thanks to @vefose #73
- fix: setting a filter parameter to NaN or infinity is now ignored. Before, the parameter could read back NaN, or go back to its default when the filter was added or the sample rate changed.

## 2.1.0 (6 Dec 2026)
- **FFT smoothing**: `setFftSmoothing(smooth, attack: ...)` smooths rising and falling bins with separate factors. New `fftSmoothing` and `fftAttack` getters.
- **Behaviour change**: `setFftSmoothing(smooth)` and the default now smooth falling bins only; a rising bin is followed at once. Pass `attack` equal to `smooth` for the previous look.
- **Behaviour change**: the first silence is reported after `setSilenceDuration`, like every other one, instead of at once.
- fix: crashes when starting, pausing or stopping a recording or the streaming, or adding or removing a filter, while capturing.
- fix: crash of an Opus recording with silence detection and `setSecondsOfAudioToWriteBefore`.
- fix: Opus recordings lost their first 80 ms when played, and ffmpeg reported invalid data in them.
- fix: `startRecording` called while recording left the first WAV file unfinished, or lost it on the web. The running recording is now stopped first.
- fix: `setLoopback` no longer ends a recording in progress.
- fix: the audio kept by `setSecondsOfAudioToWriteBefore` was incomplete with more than one channel and was written while the recording was paused. A very short duration could crash.
- fix: wrong decibel value in silence events on the native platforms.
- fix: a "not silent" event is no longer sent when no silence was reported before it.
- fix: a change of the system clock no longer affects the silence detection.
- fix: `setSilenceThresholdDb`, `setSilenceDuration` and `setSecondsOfAudioToWriteBefore` were ignored when called before `init()`.
- fix: with more than one channel, the silence detection and `getVolumeDb` used only part of the audio.
- fix: NaN and infinite values no longer break the FFT data. `setFftSmoothing` ignores them and `setFftDecibelRange` throws `ArgumentError`.
- fix web: a recording saved with the browser's save dialog was empty, and its file name could be wrong.
- fix web: a recording is downloaded when the save dialog cannot open or the writing fails. It was lost.
- fix web: the multi-threaded build failed to load in its workers, and could abort while streaming or recording.
- fix web: `init()` returned before the device was ready on a page that loads the multi-threaded script itself.
- fix web: with `flutter_soloud` in the same app, the first click on the page raised an error in it, and the audio of one plugin could stay muted after the other closed its device.
- fix android: NaN and infinite values could get through the autogain filter and the FFT smoothing.

## 2.0.8
- fix android: suppress -Wvla warning on Android
- Added the option to link the Ogg, Opus and SpeexDSP libraries installed in the build environment instead of the bundled prebuilt ones, on Linux, macOS and Windows. Enable it per platform with `linux_use_system_xiph`, `macos_use_system_xiph` or `windows_use_system_xiph` under `hooks.user_defines.flutter_recorder` in the app's `pubspec.yaml`. See the README for details #71. Thanks to @realdev-fr #70

## 2.0.7
- fix: Open a duplex device only for native loopback. Thanks to @myavuzokumus #67

## 2.0.6
- fix windows: rebuild vendored ogg with export name `fr_ogg.dll` and remove `ogg.dll` alias to avoid Native Assets collision with `flutter_soloud` #66

## 2.0.5
- fix windows: bundle ogg.dll required by the recorder import library. Thanks to @realdev-fr #64

## 2.0.4
- fix web: guard synchronous getters against uninstantiated WASM module #63
- Implemented the algorithm according to the W3C Web Audio API Specification to compute FFT
- added `setFftDecibelRange` to set the decibel range for FFT magnitude normalization

## 2.0.3
- removed ".github" for the possible location to install skills

## 2.0.2
- Rename agent skills to hyphenated names for Zed compatibility. Thanks to @Kunstderfug #60

## 2.0.1
- Added agent skills:
  ```bash
  # Install or update the skills in your project by running:
  dart run flutter_recorder:skills
  # To check whether installed skills are up to date without modifying any files:
  dart run flutter_recorder:skills --check
  ```
- **breaking change: audio visualization overhaul**: Replaced legacy FFT engine with SIMD-accelerated PFFFT, Blackman windowing, and miniaudio channel converter downmixing.
- Real-time audio visualization is now delivered via `Recorder.instance.audioVisualizationEvents` stream yielding `AudioVisualizationData` with mono (merged) and multi-channel support.
- Added `setVisualizationEnabled`, `getVisualizationEnabled`, `setFftSmoothing`, `VisualizationKind`, and `VisualizationChannel`. Replaced legacy `getFft`, `getWave`, `getTexture`, and `getTexture2D` polling methods.
- **breaking change: build system migration to Dart build hooks** (https://dart.dev/tools/hooks):
  - Android, iOS, macOS, Linux and Windows native code is now compiled by `hook/build.dart` (`package:hooks` + `package:native_toolchain_c`) instead of per-platform plumbing.
- **breaking change:** Bumped minimum iOS SDK to 15 and MacOS to 12.
- Add SpeexDSP Acoustic Echo Cancellation (`echoCancellationFilter`) with configurable filter length and residual denoise suppression.
- Add `setLoopback` for zero-latency native duplex monitoring and `feedPlaybackData` for external playback reference (e.g. `flutter_soloud` mixer capture).
- **Multi-Threaded WebAssembly (AudioWorklet)**:
  - Added multi-threaded WASM build running audio capture on dedicated Web Audio `AudioWorklet` / `pthread` threads.
  - Offloads audio capture, DSP filtering, and Opus encoding off the browser main thread for high-performance, glitch-free audio without UI jank.
- **Platform Hardware & Browser Input Presets**:
  - Added `IosInputPreset` to configure Apple hardware `AVAudioSession` voice processing (e.g. `voiceCommunication` with hardware AEC/AGC, `unprocessed` measurement mode).
  - Added `WebInputPreset` to `Recorder.instance.init()` to configure browser `getUserMedia` preprocessing constraints (`unprocessed`, `voiceCommunication`, `voiceRecognition`, `noiseSuppression`, `echoCancellation`) at stream initialization time.
- **Microphone & Device State Notifications**:
  - Added `Recorder.instance.deviceNotificationEvents` broadcast stream yielding `RecorderDeviceNotification` events (`started`, `stopped`, `rerouted`, `interruptionBegan`, `interruptionEnded`, `unlocked`).
  - Enables listening to hardware mic state changes, audio route updates, device disconnections, and OS audio interruptions (e.g. incoming calls or Siri on iOS).

## 1.2.2
- fix Android OpenSL capture shutdown blocking indefinitely when a stalled input queue cannot drain #51. Thanks to @Avejack #52
- fix native capture callbacks reading non-float PCM input with float sample width, which could overrun guarded Android AAudio buffers. Thanks to @Avejack #52

## 1.2.1
- android fix: opus lib not found #49

## 1.2.0
- add Opus encoding for `startRecording` (Ogg Opus) and `startStreamingData` (Opus packets) through the new `RecordingFormat` and `StreamingFormat` enums.
- build: vendored Ogg/Opus libraries renamed to `libfr_ogg`/`libfr_opus` on Android to avoid conflicts with other plugins such as `flutter_soloud`.
- build: macOS now uses project-specific vendored static libraries; iOS uses vendored XCFrameworks to avoid CocoaPods symbol collisions.
- build: updated WASM compile script to support Ogg/Opus sources and avoid picking up host macOS/iOS SDK headers.

## 1.1.6
- improve native Auto Gain with stateful RMS tracking, noise-floor gating, headroom limiting, PCM-safe clipping, and runtime telemetry #46. Thanks to @Avejack.
- add Auto Gain `noiseFloorDb` and `headroomDb` parameters plus read-only metrics for current gain, input RMS, output peak, limiter counts, and last callback frame count #46. Thanks to @Avejack.

## 1.1.5
- add Android input preset selection for recorder initialization #45. Thanks to @Avejack

## 1.1.4
- fix compilation issue on macOS #43

## 1.1.3
- fix issue when using together with flutter_soloud
- updated loopback example using audio_session
- miniaudio backend updated

## 1.1.2
- fix: macOS cross-compilation #39 by @Vild

## 1.1.1
- fix building issue with XCode 16.3 #32
- fix: `listPlaybackDevices` fails to retrieve devices when the device prefix contains Chinese characters #35 by @WHYBBE
- fix: some legitimate paths are unavailable on Windows #38 by @WHYBBE

## 1.1.0
- when calling AudioData.getAudioData is now possible to check if the audio data is the same as before. Useful to visualize waveforms. This is because AudioData.getAudioData returns the current data in the buffer and if it is called before the buffer has been updated, it will return the previous data.
- better FFT data for a better visualization.

## 1.0.4
- added getTexture and a check for all get* methods to know if the current data is the same audio data computed previously.
- better FFT data

## 1.0.3
- update WASM lib

## 1.0.2
- resolved conflicts with flutter_soloud #25

## 1.0.1
- detailed exception when passing an invalid file name to `startRecording` #23
- removed deprecated `dart:js_util`

## 1.0.0
- fixed choppy PCM playback on macOS #18.
- fix `startRecording` empty path on the web

## 0.9.4
- fixed mic permission iOS example
- fixed `listCaptureDevices` when there are not input devices
- update doc

## 0.9.3
- added `autoGain` filter
- breaking changes: 
  - the `init` method is now async
  - `FilterType` renamed to `RecorderFilterType`
  - an [additional script](https://github.com/alnitak/flutter_recorder#web) must be added for the web platform. Now it looks like:
  ```
  <script src="assets/packages/flutter_recorder/web/libflutter_recorder_plugin.js" defer></script>
  <script src="assets/packages/flutter_recorder/web/init_recorder_module.dart.js" defer></script>
  ```

## 0.9.2
- fix: the stop was instead einit the device
- fix: removed dialog when stopping stream in the example

## 0.9.1
- breaking changes: 
  - renamed `startListen` to `start`
  - renamed `stopListen` to `stop`
  - renamed `isDeviceStartedListen` to `isDeviceStarted`
