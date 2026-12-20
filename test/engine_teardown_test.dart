@Timeout(Duration(minutes: 10))
library;

import 'package:flutter_test/flutter_test.dart';

import 'helpers/native_harness.dart';

// When an engine is destroyed its plugin class asks for a teardown, which
// deinitializes the recorder on a thread of its own. The next engine can
// initialize the recorder before that thread has run, or while it runs: the
// teardown must then leave the new device alone, and never use the device
// at the same time as the thread that initializes or starts it.
void main() {
  final unsupported = harnessUnsupportedReason();

  // plain: miniaudio's assertions are on, and stop on a device stopped by
  // two threads at once. release: the flags of the build hook, where the
  // same race hangs. thread: ThreadSanitizer.
  for (final build in [
    HarnessBuild.plain,
    HarnessBuild.release,
    HarnessBuild.thread,
  ]) {
    group('engine_teardown_test.cpp, ${build.name} build', () {
      NativeHarness? harness;

      setUpAll(() async {
        if (unsupported != null) return;
        harness = await NativeHarness.build(
          'test/cpp/engine_teardown_test.cpp',
          build: build,
        );
      });

      tearDownAll(() async => harness?.dispose());

      final iterations = build == HarnessBuild.thread ? '60' : '200';
      for (final (mode, maxDelayUs) in [
        ('plain', '0'),
        ('plain', '300'),
        ('dart', '0'),
        ('dart', '300'),
        ('viz', '100'),
      ]) {
        test('$mode, delay up to $maxDelayUs us: the next engine keeps its '
            'device', () async {
          if (unsupported != null) {
            markTestSkipped(unsupported);
            return;
          }
          final result = await harness!.run(
            [mode, iterations, maxDelayUs, '1'],
            environment: const {
              'TSAN_OPTIONS': 'halt_on_error=1 second_deadlock_stack=1',
            },
          );
          expect(result.exitCode, 0, reason: '$result');
        });
      }
    });
  }
}
