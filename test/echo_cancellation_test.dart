import 'dart:io';

import 'package:flutter_recorder/flutter_recorder.dart';
import 'package:flutter_test/flutter_test.dart';

/// Runs [executable] and fails with its output if it does not exit with 0.
Future<void> _run(String executable, List<String> arguments) async {
  final result = await Process.run(executable, arguments);
  expect(
    result.exitCode,
    0,
    reason:
        '$executable ${arguments.join(' ')}\n'
        '${result.stdout}\n${result.stderr}',
  );
}

void main() {
  // The native filters keep every value they are given, to hand it to the
  // filter when it is added: a NaN or an infinite value would take the place
  // of the last good one. No capture device: the filter is not active.
  group('A filter parameter', () {
    const filter = RecorderFilterType.echoCancellation;
    final index = EchoCancellationEnum.filterLengthMs.index;
    const values = [double.nan, double.infinity, double.negativeInfinity];

    setUp(() {
      Recorder.instance.setFilterParamValue(filter, index, 300);
      addTearDown(
        () => Recorder.instance.setFilterParamValue(
          filter,
          index,
          EchoCancellationEnum.filterLengthMs.def,
        ),
      );
    });

    test('ignores a NaN or infinite value set through FilterParam', () {
      final param =
          Recorder.instance.filters.echoCancellationFilter.filterLengthMs;
      for (final value in values) {
        param.value = value;
        expect(param.value, 300, reason: 'value = $value');
      }
    });

    test('ignores a NaN or infinite value set through the Recorder', () {
      for (final value in values) {
        Recorder.instance.setFilterParamValue(filter, index, value);
        expect(
          Recorder.instance.getFilterParamValue(filter, index),
          300,
          reason: 'setFilterParamValue($value)',
        );
      }
    });
  });

  // test/cpp/echo_cancellation_test.cpp: the parameters of the Echo
  // Cancellation filter, and the values Filters keeps for it. The Android
  // build has -ffast-math, which alone removes the std::isfinite checks.
  test(
    'echo_cancellation_test.cpp passes with the flags of the build hook, and '
    'with those of Android',
    () async {
      if (!Platform.isMacOS) {
        markTestSkipped('built against the SpeexDSP library in macos/libs');
        return;
      }
      final tempDirectory = await Directory.systemTemp.createTemp(
        'flutter_recorder_echo_cancellation_test_',
      );
      addTearDown(() => tempDirectory.delete(recursive: true));
      final temp = tempDirectory.path;
      // A NaN cast to an integer stops the test.
      const sanitizers = [
        '-fsanitize=address,undefined',
        '-fno-sanitize-recover=undefined',
      ];
      const includes = ['-Isrc', '-Imacos/include'];

      // The test, with miniaudio, is built once.
      await _run('c++', [
        '-std=c++17',
        '-O1',
        ...sanitizers,
        '-c',
        ...includes,
        'test/cpp/echo_cancellation_test.cpp',
        '-o',
        '$temp/echo_cancellation_test.o',
      ]);

      const builds = {
        'default': ['-O3'],
        'android': ['-O3', '-ffast-math', '-fno-finite-math-only'],
      };
      for (final MapEntry(key: name, value: flags) in builds.entries) {
        await _run('c++', [
          '-std=c++17',
          ...flags,
          ...sanitizers,
          ...includes,
          '$temp/echo_cancellation_test.o',
          'src/filters/filters.cpp',
          'src/filters/echo_cancellation.cpp',
          'src/filters/autogain.cpp',
          'macos/libs/libfr_speexdsp.a',
          '-o',
          '$temp/echo_cancellation_test_$name',
        ]);
        await _run('$temp/echo_cancellation_test_$name', const []);
      }
    },
    timeout: const Timeout(Duration(minutes: 3)),
  );
}
