@Timeout(Duration(minutes: 10))
library;

import 'dart:io';
import 'dart:typed_data';

import 'package:flutter_test/flutter_test.dart';

import 'helpers/native_harness.dart';

/// Whether the WAV file at [path] was closed: its RIFF size and the size of
/// its data chunk are those of the file. The writer leaves them at 36 and 0
/// until it is closed.
String? _wavNotClosed(String path) {
  final bytes = File(path).readAsBytesSync();
  final data = ByteData.sublistView(bytes);
  if (bytes.length < 44) return 'only ${bytes.length} bytes';
  final riff = data.getUint32(4, Endian.little);
  if (riff != bytes.length - 8) {
    return 'RIFF size $riff in a file of ${bytes.length} bytes';
  }
  var offset = 12;
  while (offset + 8 <= bytes.length) {
    final id = String.fromCharCodes(bytes, offset, offset + 4);
    final size = data.getUint32(offset + 4, Endian.little);
    if (id == 'data') {
      final payload = bytes.length - offset - 8;
      return size == payload && size > 0
          ? null
          : 'data size $size, $payload bytes of data in the file';
    }
    offset += 8 + size + (size & 1);
  }
  return 'no data chunk';
}

// The process ends while the recorder is initialized, without deinit(): an
// app that quits, or dart:io exit(). Its static objects are destroyed while
// the device can still run. Before M5 was fixed the process aborted at exit,
// on macOS every time.
void main() {
  final unsupported = harnessUnsupportedReason();

  for (final build in [
    HarnessBuild.plain,
    HarnessBuild.address,
    HarnessBuild.thread,
  ]) {
    group('exit_test.cpp, ${build.name} build', () {
      NativeHarness? harness;
      Directory? folder;

      setUpAll(() async {
        if (unsupported != null) return;
        harness = await NativeHarness.build(
          'test/cpp/exit_test.cpp',
          build: build,
        );
        folder = await Directory.systemTemp.createTemp('flutter_recorder_');
      });

      tearDownAll(() async {
        await harness?.dispose();
        await folder?.delete(recursive: true);
      });

      final environment = {
        'ASAN_OPTIONS':
            'alloc_dealloc_mismatch=1 '
            'detect_leaks=${Platform.isLinux ? 1 : 0}',
        'TSAN_OPTIONS': 'halt_on_error=1',
      };

      test('initialized: the process ends normally', () async {
        if (unsupported != null) {
          markTestSkipped(unsupported);
          return;
        }
        for (var run = 0; run < 3; run++) {
          final result = await harness!.run([
            'inited',
            folder!.path,
          ], environment: environment);
          expect(result.exitCode, 0, reason: 'run $run: $result');
        }
      });

      test('capturing: the process ends normally and the recording is '
          'closed', () async {
        if (unsupported != null) {
          markTestSkipped(unsupported);
          return;
        }
        final wav = '${folder!.path}/exit.wav';
        for (var run = 0; run < 3; run++) {
          final result = await harness!.run([
            'capturing',
            folder!.path,
          ], environment: environment);
          expect(result.exitCode, 0, reason: 'run $run: $result');
          expect(_wavNotClosed(wav), isNull, reason: 'run $run');
        }
      });
    });
  }
}
