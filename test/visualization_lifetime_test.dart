@Timeout(Duration(minutes: 10))
library;

import 'dart:io';

import 'package:flutter_test/flutter_test.dart';

import 'helpers/native_harness.dart';

// A visualization packet is read by Dart after the native call that sent it
// has returned. It used to point into the analyzer's buffers, which
// disabling the visualization, enabling it with another window size and
// stop() free. Each packet now owns its memory, and Dart frees it.
void main() {
  final unsupported = harnessUnsupportedReason();
  NativeHarness? harness;

  setUpAll(() async {
    if (unsupported != null) return;
    harness = await NativeHarness.build(
      'test/cpp/visualization_lifetime_test.cpp',
      build: HarnessBuild.address,
    );
  });

  tearDownAll(() async => harness?.dispose());

  for (final mode in ['off', 'resize', 'stop']) {
    test('$mode: a queued packet is still readable, and is freed', () async {
      if (unsupported != null) {
        markTestSkipped(unsupported);
        return;
      }
      final result = await harness!.run(
        [mode],
        environment: {
          // LeakSanitizer finds a packet that nobody frees; it is not
          // available on macOS.
          'ASAN_OPTIONS': Platform.isLinux
              ? 'detect_leaks=1'
              : 'detect_leaks=0',
        },
      );
      expect(result.exitCode, 0, reason: '$result');
    });
  }
}
