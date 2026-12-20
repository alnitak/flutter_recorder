import 'dart:io';

import 'package:flutter_test/flutter_test.dart';

void main() {
  // The level and the visualization read the block as float: a block of
  // another sample format has another width, and read as float it would be
  // read past its end.
  test('the callback reads the block as float only for f32 capture', () {
    final source = File('src/capture.cpp').readAsStringSync();
    final callbackStart = source.indexOf('void data_callback(');
    final callbackEnd = source.indexOf(
      '// /////////////////////////////',
      callbackStart,
    );

    expect(callbackStart, greaterThanOrEqualTo(0));
    expect(callbackEnd, greaterThan(callbackStart));

    final callback = source.substring(callbackStart, callbackEnd);
    expect(callback, contains('void *captured = const_cast<void *>(pInput);'));

    final floatRead = RegExp(
      r'float \*capturedFloat = nullptr;\s*'
      r'if \(userData->deviceConfig\.capture\.format == ma_format_f32\) \{\s*'
      r'capturedFloat = static_cast<float \*>\(captured\);',
    );
    expect(floatRead.allMatches(callback), hasLength(1));
    expect(
      'static_cast<float *>(captured)'.allMatches(callback),
      hasLength(1),
      reason: 'the block is read as float only under the f32 check',
    );
    expect(
      callback,
      isNot(contains('sizeof(float) * frameCount')),
      reason: 'Non-float PCM input must never be copied with float width.',
    );
  });
}
