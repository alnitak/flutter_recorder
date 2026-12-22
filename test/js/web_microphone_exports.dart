import 'dart:js_interop';
import 'dart:js_interop_unsafe';

import 'package:flutter_recorder/src/bindings/web_microphone.dart';

/// Gives `web_microphone_test.js` a `WebMicrophone`, as
/// `globalThis.microphone`. `test/web_microphone_test.dart` compiles this file
/// to JavaScript.
void main() {
  final microphone = WebMicrophone();
  void setConstraints({required bool all}) => microphone.setConstraints(
    echoCancellation: all,
    autoGainControl: all,
    noiseSuppression: all,
  );
  globalContext.setProperty(
    'microphone'.toJS,
    JSObject()
      ..setProperty('hook'.toJS, microphone.hook.toJS)
      ..setProperty(
        'setConstraints'.toJS,
        ((bool all) => setConstraints(all: all)).toJS,
      )
      ..setProperty('beginOpening'.toJS, microphone.beginOpening.toJS)
      ..setProperty('endOpening'.toJS, microphone.endOpening.toJS)
      ..setProperty('close'.toJS, microphone.close.toJS),
  );
}
