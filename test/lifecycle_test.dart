@Timeout(Duration(minutes: 10))
library;

import 'dart:io';

import 'package:flutter_test/flutter_test.dart';

import 'helpers/native_harness.dart';

/// The heap in use after each cycle the harness reports, by cycle.
Map<int, int> _heapByCycle(String stdout) => {
  for (final match in RegExp(
    r'^heap after cycle (\d+): (-?\d+)$',
    multiLine: true,
  ).allMatches(stdout))
    int.parse(match.group(1)!): int.parse(match.group(2)!),
};

bool _hasLeaksTool() {
  if (!Platform.isMacOS) return false;
  try {
    return Process.runSync('leaks', const ['--help']).exitCode != 127;
  } on ProcessException {
    return false;
  }
}

// Whole init / use / deinit cycles of everything the API offers, with the
// null device's own thread calling the audio callback
// (test/cpp/lifecycle_cycles_test.cpp). A cycle that leaves memory behind
// makes the heap grow, and shows as a leak at exit.
void main() {
  final unsupported = harnessUnsupportedReason();

  group('lifecycle_cycles_test.cpp, plain build', () {
    NativeHarness? harness;
    Directory? folder;

    setUpAll(() async {
      if (unsupported != null) return;
      harness = await NativeHarness.build('test/cpp/lifecycle_cycles_test.cpp');
      folder = await Directory.systemTemp.createTemp('flutter_recorder_');
    });

    tearDownAll(() async {
      await harness?.dispose();
      await folder?.delete(recursive: true);
    });

    test('the heap in use does not grow from cycle 5 on', () async {
      if (unsupported != null) {
        markTestSkipped(unsupported);
        return;
      }
      const cycles = 25;
      final result = await harness!.run(['$cycles', folder!.path]);
      expect(result.exitCode, 0, reason: '$result');
      final heap = _heapByCycle(result.stdout);
      expect(heap.keys, containsAll([5, cycles]), reason: '$result');
      if (heap[5]! < 0) {
        markTestSkipped('no reading of the heap in use on this platform');
        return;
      }
      // A cycle starts and stops every feature: what one leaves behind is
      // 20 times that by the last cycle. A stream chunk is 16 KB.
      expect(
        heap[cycles]! - heap[5]!,
        lessThan(4096),
        reason: 'heap in use by cycle: $heap',
      );
    });

    test('leaks --atExit finds no leak, and finds the kept stream chunks of '
        'the control run', () async {
      if (unsupported != null) {
        markTestSkipped(unsupported);
        return;
      }
      if (!_hasLeaksTool()) {
        markTestSkipped(
          'leaks is a macOS tool; on Linux the AddressSanitizer build '
          'runs LeakSanitizer',
        );
        return;
      }
      Future<ProcessResult> leaks(List<String> extra) => Process.run('leaks', [
        '--atExit',
        '--',
        harness!.binary,
        '6',
        folder!.path,
        ...extra,
      ]);

      final clean = await leaks(const []);
      expect(
        clean.stdout,
        contains(' 0 leaks for 0 total leaked bytes'),
        reason: '${clean.stdout}\n${clean.stderr}',
      );
      expect(clean.exitCode, 0, reason: '${clean.stdout}\n${clean.stderr}');

      // The control: the stream chunks are kept and never freed.
      final control = await leaks(const ['nofree']);
      expect(
        control.exitCode,
        isNot(0),
        reason: 'leaks did not see the kept chunks:\n${control.stdout}',
      );
      expect(
        control.stdout,
        isNot(contains(' 0 leaks for 0 total leaked bytes')),
      );
    });
  });

  group('lifecycle_cycles_test.cpp, AddressSanitizer + UBSan build', () {
    NativeHarness? harness;
    Directory? folder;

    setUpAll(() async {
      if (unsupported != null) return;
      harness = await NativeHarness.build(
        'test/cpp/lifecycle_cycles_test.cpp',
        build: HarnessBuild.address,
      );
      folder = await Directory.systemTemp.createTemp('flutter_recorder_');
    });

    tearDownAll(() async {
      await harness?.dispose();
      await folder?.delete(recursive: true);
    });

    // LeakSanitizer runs at exit on Linux; macOS does not support it.
    final environment = {
      'ASAN_OPTIONS':
          'alloc_dealloc_mismatch=1 '
          'detect_leaks=${Platform.isLinux ? 1 : 0}',
    };

    test('no report', () async {
      if (unsupported != null) {
        markTestSkipped(unsupported);
        return;
      }
      final result = await harness!.run([
        '8',
        folder!.path,
      ], environment: environment);
      expect(result.exitCode, 0, reason: '$result');
    });

    test(
      'LeakSanitizer finds the kept stream chunks of the control run',
      () async {
        if (unsupported != null) {
          markTestSkipped(unsupported);
          return;
        }
        if (!Platform.isLinux) {
          markTestSkipped('LeakSanitizer is not supported on macOS');
          return;
        }
        final result = await harness!.run([
          '3',
          folder!.path,
          'nofree',
        ], environment: environment);
        expect(result.exitCode, isNot(0), reason: '$result');
        expect(result.stderr, contains('LeakSanitizer'), reason: '$result');
      },
    );
  });
}
