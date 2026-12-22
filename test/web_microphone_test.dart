@Timeout(Duration(minutes: 3))
library;

import 'dart:io';

import 'package:flutter_test/flutter_test.dart';

Future<bool> _hasNode() async {
  try {
    return (await Process.run('node', ['--version'])).exitCode == 0;
  } on ProcessException {
    return false;
  }
}

// The hook of getUserMedia runs only in a browser: here it is compiled to
// JavaScript and run under Node, against a fake navigator.mediaDevices.
void main() {
  late final Directory folder;
  late final String compiled;
  var hasNode = false;

  setUpAll(() async {
    folder = await Directory.systemTemp.createTemp('flutter_recorder_mic_');
    compiled = '${folder.path}/web_microphone.js';
    hasNode = await _hasNode();
    if (!hasNode) return;
    final result = await Process.run(
      'dart',
      [
        'compile',
        'js',
        '--no-source-maps',
        '-o',
        compiled,
        'test/js/web_microphone_exports.dart',
      ],
      // On Windows the `dart` of a Flutter SDK is dart.bat, which only a shell
      // can start.
      runInShell: Platform.isWindows,
    );
    expect(result.exitCode, 0, reason: '${result.stdout}\n${result.stderr}');
  });

  tearDownAll(() => folder.delete(recursive: true));

  for (final name in const [
    'the recorder asks for its constraints',
    'the calls of the app are left as they are',
    'a call of the app while the device opens is left as it is',
    'closing stops the stream of the recorder, not those of the app',
    'a stream allowed after the device was closed is stopped',
    'opening again stops the stream of the device before',
    'an opening that failed before its request takes no call',
    'a refusal reaches the caller unchanged',
  ]) {
    test('web microphone: $name', () async {
      if (!hasNode) {
        markTestSkipped('needs node');
        return;
      }
      final result = await Process.run('node', [
        'test/js/web_microphone_test.js',
        compiled,
        name,
      ]);
      expect(result.exitCode, 0, reason: '${result.stdout}\n${result.stderr}');
    });
  }
}
