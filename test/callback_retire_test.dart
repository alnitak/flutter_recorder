@Timeout(Duration(minutes: 10))
library;

import 'package:flutter_test/flutter_test.dart';

import 'helpers/native_harness.dart';

// Retiring the Dart callbacks (a hot restart, an engine that goes away, the
// isolate finalizer) while the visualization runs. They used to stop the
// analyzer while holding the callback gate, which its worker waits for
// before each packet: a deadlock, an ANR on Android.
void main() {
  final unsupported = harnessUnsupportedReason();

  for (final build in [HarnessBuild.plain, HarnessBuild.thread]) {
    group('callback_retire_test.cpp, ${build.name} build', () {
      NativeHarness? harness;

      setUpAll(() async {
        if (unsupported != null) return;
        harness = await NativeHarness.build(
          'test/cpp/callback_retire_test.cpp',
          build: build,
        );
      });

      tearDownAll(() async => harness?.dispose());

      // The audio thread is paced so that it never overwrites the window
      // the worker is reading (that pair is a separate item), which
      // ThreadSanitizer would report.
      final feedUs = build == HarnessBuild.thread ? '5000' : '200';
      for (final mode in [
        'engine',
        'all',
        'finalizer',
        'concurrent',
        'handover',
      ]) {
        final what = mode == 'handover'
            ? 'the next engine keeps its visualization'
            : 'no deadlock, the visualization ends stopped';
        // The retirement and the next engine meet in one round out of some
        // hundreds.
        final rounds = mode == 'handover' && build == HarnessBuild.plain
            ? '600'
            : '150';
        test('$mode: $what', () async {
          if (unsupported != null) {
            markTestSkipped(unsupported);
            return;
          }
          final result = await harness!.run(
            [mode, rounds, feedUs, '1'],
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
