import 'dart:io';

import 'package:flutter_test/flutter_test.dart';

/// The text of a method of `recorder_io.dart` from [start] up to the `}` that
/// closes it, the first one indented as a member.
String _method(String source, String start) {
  final from = source.indexOf(start);
  expect(from, greaterThanOrEqualTo(0), reason: '$start not found');
  final to = source.indexOf('\n  }\n', from);
  expect(to, greaterThan(from), reason: 'end of $start not found');
  return source.substring(from, to);
}

// The Dart side of the FFI on IO platforms: what it allocates for a call is
// freed, and the callables it hands to native code are closed only once
// native code can no longer call them.
void main() {
  group('recorder_io.dart', () {
    late String io;

    setUpAll(() {
      io = File('lib/src/bindings/recorder_io.dart').readAsStringSync();
    });

    // Calling a closed NativeCallable is undefined behavior, and a device
    // notification can come from a thread of the OS at any time: the
    // registration is retired first.
    test('the callables are retired before they are closed', () {
      final dispose = _method(io, '  void disposeNativeCallables() {');
      final retired = dispose.indexOf('_retireDartCallbacks();');
      expect(retired, greaterThanOrEqualTo(0));
      expect(dispose.indexOf('.close()'), greaterThan(retired));

      final retire = _method(io, '  void _retireDartCallbacks() {');
      expect(
        retire,
        contains('flutter_recorder_clearDartCallbackRegistrationsForEngine('),
      );
      expect(
        retire,
        contains('flutter_recorder_clearDartCallbackRegistrations('),
      );

      final deinit = _method(io, '  void deinit() {');
      final disposed = deinit.indexOf('disposeNativeCallables();');
      expect(disposed, greaterThanOrEqualTo(0));
      expect(
        deinit.indexOf('bindings.flutter_recorder_deinit()'),
        greaterThan(disposed),
      );
    });

    test('the path given to startRecording is freed', () {
      final start = _method(io, '  void startRecording(');
      final call = start.indexOf('flutter_recorder_startRecording(');
      expect(call, greaterThanOrEqualTo(0));
      expect(start, contains('using('));
      expect(start, contains('path.toNativeUtf8(allocator: arena)'));
    });
  });
}
