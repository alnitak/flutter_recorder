import 'dart:io';

import 'package:flutter_test/flutter_test.dart';

/// Whether [executable] is installed.
Future<bool> _has(String executable) async {
  try {
    return (await Process.run(executable, const ['--version'])).exitCode == 0;
  } on ProcessException {
    return false;
  }
}

// The multi-threaded web build locks with a spin FastMutex (src/fast_mutex.h)
// instead of std::recursive_mutex, because the AudioWorklet thread cannot
// wait on a futex. test/cpp/fast_mutex_test.cpp checks it as WebAssembly with
// pthreads under Node, built with the define web/compile_wasm.sh gives the
// multi-threaded module.
void main() {
  test('the spin FastMutex excludes, recurses and refuses try_lock to another '
      'thread, as WebAssembly under Node', () async {
    if (!await _has('em++') || !await _has('node')) {
      markTestSkipped('needs em++ and node');
      return;
    }
    final temp = await Directory.systemTemp.createTemp('flutter_recorder_');
    try {
      final built = await Process.run('em++', [
        '-std=c++17',
        '-O2',
        '-pthread',
        '-DMA_ENABLE_AUDIO_WORKLETS',
        '-Isrc',
        '-sPTHREAD_POOL_SIZE=5',
        '-sEXIT_RUNTIME=1',
        '-sENVIRONMENT=node,worker',
        'test/cpp/fast_mutex_test.cpp',
        '-o',
        '${temp.path}/fast_mutex_test.js',
      ]);
      expect(built.exitCode, 0, reason: '${built.stdout}\n${built.stderr}');
      final run = await Process.run('node', [
        '${temp.path}/fast_mutex_test.js',
      ]);
      expect(run.exitCode, 0, reason: '${run.stdout}\n${run.stderr}');
      expect(run.stdout, contains('OK'));
    } finally {
      await temp.delete(recursive: true);
    }
  }, timeout: const Timeout(Duration(minutes: 5)));

  test('the multi-threaded web build selects the spin FastMutex', () {
    // The define that selects it in src/fast_mutex.h, and the build that
    // passes it.
    const selects =
        '#if defined(__EMSCRIPTEN__) && defined(MA_ENABLE_AUDIO_WORKLETS)';
    expect(File('src/fast_mutex.h').readAsStringSync(), contains(selects));
    expect(
      File('web/compile_wasm.sh').readAsStringSync(),
      contains('-DMA_ENABLE_AUDIO_WORKLETS'),
    );
  });
}
