#ifndef EVENT_CALLBACKS_H
#define EVENT_CALLBACKS_H

// C++ only: src/flutter_recorder.h, which ffigen reads as C, does not include
// this header.

#include "common.h"
#include "enums.h"

#include <atomic>

// What the audio thread (and the thread miniaudio reports device
// notifications on) calls for an event. Each holds the trampoline of
// src/flutter_recorder.cpp while the Dart callbacks are registered, null
// otherwise; the trampoline decides through the callback gate whether Dart
// may still be called. Retiring the callbacks clears them from another
// thread at any time: load one once into a local, then test and call the
// local.
extern std::atomic<dartSilenceChangedCallback_t> nativeSilenceChangedCallback;
extern std::atomic<dartStreamDataCallback_t> nativeStreamDataCallback;
extern std::atomic<dartDeviceNotificationCallback_t> nativeDeviceNotificationCallback;

#endif // EVENT_CALLBACKS_H
