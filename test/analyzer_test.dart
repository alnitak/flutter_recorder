import 'dart:io';

import 'package:flutter_recorder/flutter_recorder.dart';
import 'package:flutter_recorder/src/bindings/flutter_recorder_bindings_generated.dart'
    as bindings;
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

/// Whether [executable] is installed.
Future<bool> _has(String executable) async {
  try {
    return (await Process.run(executable, const ['--version'])).exitCode == 0;
  } on ProcessException {
    return false;
  }
}

void main() {
  group('FFT smoothing', () {
    test('falls with 0.8 and rises at once before any call', () {
      expect(Recorder.instance.fftSmoothing, 0.8);
      expect(Recorder.instance.fftAttack, 0);
    });

    test('a call before init changes nothing', () {
      final recorder = Recorder.instance;
      expect(recorder.isDeviceInitialized(), isFalse);
      expect(() => recorder.setFftSmoothing(0.5, attack: 0.3), returnsNormally);
      expect(recorder.fftSmoothing, 0.8);
      expect(recorder.fftAttack, 0);
    });

    test('the native export takes both factors, of any value', () {
      // The analyzer needs no capture device for this.
      addTearDown(() => bindings.flutter_recorder_setFftSmoothing(0.8, 0));
      for (final (smooth, attack) in [
        (0.5, 0.25),
        (-3.0, 5.0),
        (double.nan, 0.0),
        (0.0, double.nan),
        (double.infinity, double.negativeInfinity),
      ]) {
        expect(
          () => bindings.flutter_recorder_setFftSmoothing(smooth, attack),
          returnsNormally,
          reason: 'setFftSmoothing($smooth, $attack)',
        );
      }
    });
  });

  group('FFT decibel range', () {
    test('is -100..-30 before any call, and a call before init changes '
        'nothing', () {
      final recorder = Recorder.instance;
      expect(recorder.isDeviceInitialized(), isFalse);
      expect(() => recorder.setFftDecibelRange(-80, -10), returnsNormally);
      expect(recorder.minDecibels, -100);
      expect(recorder.maxDecibels, -30);
    });
  });

  // The Android build has -ffast-math. Alone, it lets the compiler take every
  // float to be finite and remove the std::isfinite checks of the analyzer
  // and of the autogain: the native test below fails with it.
  test('the Android build keeps the checks for NaN and infinite values', () {
    final hook = File('hook/build.dart').readAsStringSync();
    expect(
      hook,
      contains(
        RegExp(r"'-ffast-math',\s*(//[^\n]*\s*)*'-fno-finite-math-only'"),
      ),
      reason: '-ffast-math must be followed by -fno-finite-math-only',
    );
  });

  // test/cpp/analyzer_test.cpp: what the attack and the decay do to the bins,
  // their clamping, and that a NaN or infinite factor or decibel range is
  // ignored.
  group('analyzer_test.cpp', () {
    late Directory tempDirectory;
    late String temp;
    const includes = ['-Isrc', '-Isrc/pffft'];

    setUp(() async {
      tempDirectory = await Directory.systemTemp.createTemp(
        'flutter_recorder_analyzer_test_',
      );
      temp = tempDirectory.path;
    });

    tearDown(() => tempDirectory.delete(recursive: true));

    test(
      'passes with the flags of the build hook, and with those of Android',
      () async {
        if (Platform.isWindows) {
          return;
        }

        await _run('cc', [
          '-std=gnu99',
          '-O2',
          '-c',
          '-Isrc/pffft',
          'src/pffft/pffft.c',
          '-o',
          '$temp/pffft.o',
        ]);
        await _run('c++', [
          '-std=c++17',
          '-O2',
          '-c',
          ...includes,
          'test/cpp/analyzer_test.cpp',
          '-o',
          '$temp/analyzer_test.o',
        ]);

        const builds = {
          'default': ['-O3'],
          'android': ['-O3', '-ffast-math', '-fno-finite-math-only'],
        };
        for (final MapEntry(key: name, value: flags) in builds.entries) {
          await _run('c++', [
            '-std=c++17',
            ...flags,
            '-c',
            ...includes,
            'src/analyzer.cpp',
            '-o',
            '$temp/analyzer_$name.o',
          ]);
          await _run('c++', [
            '-pthread',
            '$temp/analyzer_test.o',
            '$temp/analyzer_$name.o',
            '$temp/pffft.o',
            if (Platform.isLinux) ...['-ldl', '-lm'],
            '-o',
            '$temp/analyzer_test_$name',
          ]);
          await _run('$temp/analyzer_test_$name', const []);
        }
      },
      timeout: const Timeout(Duration(minutes: 3)),
    );

    // On the web a window is analyzed inside the audio callback and handed
    // to JavaScript, and no other is analyzed until that one is delivered:
    // the test would get one packet and no more if that was never released.
    test('passes as WebAssembly under Node', () async {
      if (!await _has('emcc') || !await _has('node')) {
        markTestSkipped('needs emcc and node');
        return;
      }

      const simd = ['-O3', '-msimd128', '-msse3'];
      await _run('emcc', [
        ...simd,
        '-c',
        '-Isrc/pffft',
        'src/pffft/pffft.c',
        '-o',
        '$temp/pffft.o',
      ]);
      await _run('em++', [
        '-std=c++17',
        ...simd,
        ...includes,
        'test/cpp/analyzer_test.cpp',
        'src/analyzer.cpp',
        '$temp/pffft.o',
        '-sINITIAL_MEMORY=67108864',
        '-sEXIT_RUNTIME=1',
        '-o',
        '$temp/analyzer_test.js',
      ]);
      await _run('node', ['$temp/analyzer_test.js']);
    }, timeout: const Timeout(Duration(minutes: 5)));
  });
}
