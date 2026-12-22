#pragma once

#ifndef FLUTTER_RECORDER_ENGINE_LIFECYCLE_H
#define FLUTTER_RECORDER_ENGINE_LIFECYCLE_H

#include <stdbool.h>
#include <stdint.h>

#ifndef FLUTTER_RECORDER_H
#include "flutter_recorder.h"
#endif

/// The FlutterEngine lifecycle entry points.
///
/// Reached from Dart over FFI, Android plugin over JNI, and iOS/macOS plugins
/// from Objective-C++. All three drive the same lifecycle claim and generation
/// state.
#ifdef __cplusplus
extern "C"
{
#endif

  /// Claim the native engine for [owner_engine_id] before its initialization
  /// is dispatched. A teardown requested by a previous engine that has not run
  /// yet then does nothing: this engine's init closes what is left.
  /// -1 means "no engine lifecycle available on this platform".
  FFI_PLUGIN_EXPORT void flutter_recorder_prepareEngineInit(int64_t owner_engine_id);

  /// The epoch a prepare request must quote to be accepted.
  FFI_PLUGIN_EXPORT uint64_t flutter_recorder_currentEngineShutdownEpoch(void);

  /// Take the claim prepareEngineInit() would take, but only if no shutdown has
  /// been requested since [shutdown_epoch] was read. Returns whether it did.
  FFI_PLUGIN_EXPORT bool flutter_recorder_prepareEngineInitForRequest(int64_t owner_engine_id,
                                                                     uint64_t shutdown_epoch);

  /// Retire every Dart callable owned by [engine_id].
  FFI_PLUGIN_EXPORT bool flutter_recorder_clearDartCallbackRegistrationsForEngine(
      int64_t engine_id);

  /// Retire all Dart callables regardless of engine ID.
  FFI_PLUGIN_EXPORT void flutter_recorder_clearDartCallbackRegistrations(void);

  /// Retire [engine_id]'s callables and, if it owns the recorder, deinitialize
  /// the recorder on a thread of its own. That thread waits for the device
  /// calls in progress (init, deinit, start, stop, setLoopback), and does
  /// nothing if prepareEngineInit() has been called since this request. It is
  /// joined by the next request, by flutter_recorder_init() and at exit.
  FFI_PLUGIN_EXPORT bool flutter_recorder_requestEngineTeardownForEngine(int64_t engine_id);

  /// Invoked as a Dart NativeFinalizer when an isolate is destroyed/restarted.
  FFI_PLUGIN_EXPORT void flutter_recorder_retireDartCallbacksFinalizer(void *token);

#ifdef __cplusplus
}
#endif

#endif // FLUTTER_RECORDER_ENGINE_LIFECYCLE_H
