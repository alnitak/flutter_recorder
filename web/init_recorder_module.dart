// ignore_for_file: avoid_print, document_ignores

import 'dart:async';
import 'dart:js_interop';
import 'dart:js_interop_unsafe';

import 'package:web/web.dart' as web;

/// Initialize the WASM module before the app starts.
/// It must be compiled with
/// `dart compile js -O3 -o init_recorder_module.dart.js ./init_recorder_module.dart`
/// and the resulting `init_recorder_module.dart.js` must be added as a script
/// in the `index.html`:
/// ```html
/// <script src="assets/packages/flutter_recorder/web/init_recorder_module.dart.js" defer></script>
/// ```
///
/// This script picks the right WASM build flavor at runtime and loads its
/// JS glue dynamically:
/// - `libflutter_recorder_plugin_mt.js` (multi-threaded, SharedArrayBuffer)
///   when the page is cross-origin isolated (COOP/COEP headers present);
/// - `libflutter_recorder_plugin.js` (single-threaded) otherwise.
///
/// For backward compatibility, if the page already loads a glue script
/// explicitly, e.g.:
/// ```html
/// <script src="assets/packages/flutter_recorder/web/libflutter_recorder_plugin.js" defer></script>
/// ```
/// that module is used as-is and no flavor selection happens.
///
/// Setting `self.flutter_recorder_force_single_threaded = true` before this
/// script runs forces the single-threaded flavor (useful for debugging).

@JS('RecorderModule')
external JSFunction? get moduleFactory; // null when the glue is not loaded

@JS('RecorderModule')
external JSObject moduleConstructor([JSObject? moduleConfig]); // Represents the IIFE

@JS('self.RecorderModule') // Attach RecorderModule to the global scope
external set globalModule(JSObject module);

/// The module instance, once [globalModule] has been assigned. Null while
/// the module is still initializing (or when the glue failed to load).
@JS('self.RecorderModule')
external JSObject? get moduleRecorderInstance;

/// Promise resolving when [initializeModule] completes. Lets the plugin's
/// bindings wait for module readiness instead of racing it at app startup.
@JS('self.flutter_recorder_ready')
external set flutterRecorderReady(JSPromise promise);

/// Records which build flavor is in use (`mt`, `st` or `manual`).
@JS('self.flutter_recorder_build')
external set buildFlavor(JSString flavor);

/// Records whether the loaded build supports ASYNCIFY (only the
/// multi-threaded AudioWorklet build is compiled with it). The bindings use
/// this to decide whether `flutter_recorder_init` must be called with
/// `ccall({async: true})`.
@JS('self.flutter_recorder_has_asyncify')
// ignore: avoid_positional_boolean_parameters
external set flutterRecorderHasAsyncify(bool hasAsyncify);

@JS('Object.getOwnPropertyDescriptor')
external JSObject? _getOwnPropertyDescriptor(JSObject object, JSString name);

@JS('globalThis.crossOriginIsolated')
external bool? get isCrossOriginIsolated;

@JS('globalThis.SharedArrayBuffer')
external JSObject? get sharedArrayBuffer;

@JS('self.flutter_recorder_force_single_threaded')
external bool? get forceSingleThreaded;

const _assetsBase = 'assets/packages/flutter_recorder/web/';

/// Dynamically loads a JS file and waits for it to execute.
Future<void> _loadScript(String src) {
  final completer = Completer<void>();
  final script = web.HTMLScriptElement()
    ..src = src
    ..onload = ((web.Event _) => completer.complete()).toJS
    ..onerror = ((web.Event _) {
      completer.completeError(StateError('Failed to load script: $src'));
    }).toJS;
  web.document.head!.appendChild(script);
  return completer.future;
}

/// Whether [module], the instantiated module, was built with ASYNCIFY: only
/// such a build has `Asyncify` on the module object.
///
/// The property is looked up and not read. For a name that is not exported,
/// a build with assertions can leave a getter that aborts the module when it
/// is read.
bool _hasAsyncify(JSObject module) {
  final descriptor = _getOwnPropertyDescriptor(module, 'Asyncify'.toJS);
  return descriptor?.getProperty<JSAny?>('value'.toJS) != null;
}

Future<void> initializeModule() async {
  try {
    final manual = moduleFactory != null;
    if (!manual) {
      // No glue script loaded by the page: choose the best flavor supported
      // by this browsing context and load it dynamically.
      final useMt =
          forceSingleThreaded != true &&
          (isCrossOriginIsolated ?? false) &&
          sharedArrayBuffer != null;
      final flavor = useMt ? 'mt' : 'st';
      buildFlavor = flavor.toJS;
      flutterRecorderHasAsyncify = useMt;
      final msg =
          'flutter_recorder: loading $flavor WASM build '
          '(crossOriginIsolated: $isCrossOriginIsolated)';
      print(msg);
      web.console.log(msg.toJS);
      await _loadScript(
        '$_assetsBase/libflutter_recorder_plugin${useMt ? '_mt' : ''}.js',
      );
      if (moduleFactory == null) {
        throw StateError('RecorderModule not found after loading the glue.');
      }
    } else {
      // The page loaded a glue script explicitly (old-style index.html).
      // Which build it is can be told only from the module, once it is built.
      buildFlavor = 'manual'.toJS;
      const msg = 'flutter_recorder: loading manual WASM build';
      print(msg);
      web.console.log(msg.toJS);
    }

    // Configure module options (e.g. locateFile to ensure .wasm and .js
    // are resolved correctly from plugin package assets).
    final config =
        <String, Object?>{
              'locateFile': ((JSString path, JSString? scriptDir) {
                final p = path.toDart;
                return '$_assetsBase$p'.toJS;
              }).toJS,
            }.jsify()!
            as JSObject;

    // Convert JavaScript Promise to Dart Future
    final modulePromise = moduleConstructor(config) as JSPromise;
    final module = await JSPromiseToFuture<JSAny?>(modulePromise).toDart;
    if (module == null) {
      throw Exception('Module initialization failed: Module is null');
    }
    final built = module as JSObject;
    if (manual) flutterRecorderHasAsyncify = _hasAsyncify(built);
    globalModule = built; // Make it globally accessible
    const readyMsg =
        'flutter_recorder: RecorderModule initialized and set globally.';
    print(readyMsg);
    web.console.log(readyMsg.toJS);
  } catch (e, st) {
    final errMsg =
        'flutter_recorder: Failed to initialize RecorderModule: $e\n$st';
    print(errMsg);
    web.console.error(errMsg.toJS);
    rethrow;
  }
}

/// The main Web Worker
void main() {
  // Expose the initialization as a global promise so the plugin bindings can
  // await module readiness instead of crashing when Recorder.init() is called
  // while the module is still loading.
  flutterRecorderReady = initializeModule().toJS;
}
