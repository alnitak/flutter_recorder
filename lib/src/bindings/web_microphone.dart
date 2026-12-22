import 'dart:js_interop';
import 'dart:js_interop_unsafe';

import 'package:meta/meta.dart';

/// The microphone of the recorder on the web.
///
/// miniaudio opens it by itself, with one call of
/// `navigator.mediaDevices.getUserMedia({audio: true, video: false})` for each
/// device it opens: it gives no way to choose the audio constraints, and does
/// not stop the tracks when it closes the device. This class hooks
/// `getUserMedia` to do both.
///
/// The hook sees every call made in the page. Only the one of the recorder is
/// changed, and only its stream is stopped: the calls of the app, such as those
/// of a video call, go to the browser as they are, and its streams are its own.
@internal
class WebMicrophone {
  /// The stream the recorder captures from. A property of the page and not a
  /// field, so that it can still be stopped after a hot restart.
  static final JSString _streamProperty =
      '_flutterRecorderActiveMediaStream'.toJS;

  bool _hooked = false;

  /// What the next stream of the recorder asks for as `audio`.
  JSObject? _audioConstraints;

  /// Changes each time the device is opened or closed: a stream that arrives
  /// for another opening than the last one belongs to no device.
  int _opening = 0;

  /// The opening whose `getUserMedia` call has not been made yet. There is one
  /// at most: the module opens one device at a time.
  int? _awaitingRequest;

  /// Hooks `getUserMedia`, the first time it is called.
  void hook() {
    if (_hooked) return;
    _hooked = true;
    try {
      final navigator = globalContext.getProperty<JSObject?>('navigator'.toJS);
      final mediaDevices = navigator?.getProperty<JSObject?>(
        'mediaDevices'.toJS,
      );
      final getUserMedia = mediaDevices?.getProperty<JSFunction?>(
        'getUserMedia'.toJS,
      );
      if (mediaDevices == null || getUserMedia == null) return;

      JSPromise hooked(JSObject? constraints) {
        final opening = _isMiniaudioRequest(constraints)
            ? _awaitingRequest
            : null;
        final audio = _audioConstraints;
        if (opening != null) {
          _awaitingRequest = null;
          if (audio != null) constraints!.setProperty('audio'.toJS, audio);
        }

        // The browser's own promise is returned, so that a rejection reaches
        // the caller unchanged: before Dart 3.14 a future converted with toJS
        // cannot be rejected with a JS object, and never completes.
        final promise =
            getUserMedia.callAsFunction(mediaDevices, constraints)!
                as JSPromise;
        if (opening != null) _follow(promise, opening);
        return promise;
      }

      mediaDevices.setProperty('getUserMedia'.toJS, hooked.toJS);
    } catch (_) {
      // Ignore if navigator.mediaDevices is not available or restricted
    }
  }

  /// Sets the browser preprocessing the next stream of the recorder asks for.
  void setConstraints({
    required bool echoCancellation,
    required bool autoGainControl,
    required bool noiseSuppression,
  }) {
    _audioConstraints = JSObject()
      ..setProperty('echoCancellation'.toJS, echoCancellation.toJS)
      ..setProperty('autoGainControl'.toJS, autoGainControl.toJS)
      ..setProperty('noiseSuppression'.toJS, noiseSuppression.toJS);
  }

  /// To be called before the module opens the device: the next request
  /// miniaudio makes is the one of the recorder.
  void beginOpening() => _awaitingRequest = ++_opening;

  /// To be called when the module has opened the device, or failed to: no
  /// request of the recorder will follow.
  void endOpening() => _awaitingRequest = null;

  /// Stops the stream of the recorder. One the user has yet to allow is
  /// stopped as soon as it arrives.
  void close() {
    _opening++;
    _stopActiveStream();
  }

  /// Whether [constraints] are the ones miniaudio asks for. While the
  /// multi-threaded module opens the device the app can make calls too.
  bool _isMiniaudioRequest(JSObject? constraints) =>
      _isBoolean(constraints, 'audio', value: true) &&
      _isBoolean(constraints, 'video', value: false);

  bool _isBoolean(JSObject? object, String name, {required bool value}) {
    final property = object?.getProperty<JSAny?>(name.toJS);
    return property.isA<JSBoolean>() &&
        (property! as JSBoolean).toDart == value;
  }

  /// Keeps the stream [promise] gives for [opening], in place of the one of
  /// the device open before.
  void _follow(JSPromise promise, int opening) {
    void settled(JSObject? stream) {
      if (opening != _opening) {
        _stopTracks(stream);
        return;
      }
      _stopActiveStream();
      globalContext.setProperty(_streamProperty, stream);
    }

    promise.callMethod<JSAny?>(
      'then'.toJS,
      settled.toJS,
      ((JSAny? _) => settled(null)).toJS,
    );
  }

  void _stopActiveStream() {
    _stopTracks(globalContext.getProperty<JSObject?>(_streamProperty));
    globalContext.setProperty(_streamProperty, null);
  }

  void _stopTracks(JSObject? stream) {
    if (stream == null) return;
    try {
      final tracks = stream.callMethod<JSArray<JSObject>>('getTracks'.toJS);
      for (final track in tracks.toDart) {
        track.callMethod<JSAny?>('stop'.toJS);
      }
    } catch (_) {}
  }
}
