@Timeout(Duration(minutes: 3))
library;

import 'dart:async';
import 'dart:convert';
import 'dart:io';

import 'package:flutter_test/flutter_test.dart';

/// The Chrome or Chromium of this machine, or null: the one of
/// `CHROME_EXECUTABLE`, as for the flutter tool, or an installed one.
String? _chrome() {
  final fromEnvironment = Platform.environment['CHROME_EXECUTABLE'];
  if (fromEnvironment != null && File(fromEnvironment).existsSync()) {
    return fromEnvironment;
  }
  if (Platform.isMacOS) {
    const path = '/Applications/Google Chrome.app/Contents/MacOS/Google Chrome';
    return File(path).existsSync() ? path : null;
  }
  if (Platform.isLinux) {
    for (final name in const [
      'google-chrome',
      'chromium',
      'chromium-browser',
    ]) {
      final found = Process.runSync('which', [name]);
      if (found.exitCode == 0) return (found.stdout as String).trim();
    }
  }
  return null;
}

/// Serves the page and the modules of `web/`, cross-origin isolated so that
/// the multi-threaded module can run, and completes [result] with what the
/// page posts.
Future<HttpServer> _serve(
  Completer<Map<String, dynamic>> result,
  Completer<void> opened,
) async {
  const files = {
    '/': ('test/js/browser_test.html', 'text/html'),
    '/web/libflutter_recorder_plugin_mt.js': (
      'web/libflutter_recorder_plugin_mt.js',
      'text/javascript',
    ),
    '/web/libflutter_recorder_plugin_mt.wasm': (
      'web/libflutter_recorder_plugin_mt.wasm',
      'application/wasm',
    ),
  };
  final server = await HttpServer.bind(InternetAddress.loopbackIPv4, 0);
  server.listen((request) async {
    final response = request.response;
    response.headers
      ..set('Cross-Origin-Opener-Policy', 'same-origin')
      ..set('Cross-Origin-Embedder-Policy', 'require-corp');
    final file = files[request.uri.path];
    if (request.method == 'POST' && request.uri.path == '/result') {
      final body = await utf8.decodeStream(request);
      if (!result.isCompleted) {
        result.complete(jsonDecode(body) as Map<String, dynamic>);
      }
    } else if (file != null) {
      if (request.uri.path == '/' && !opened.isCompleted) opened.complete();
      response.headers.set('Content-Type', file.$2);
      response.add(File(file.$1).readAsBytesSync());
    } else {
      response.statusCode = HttpStatus.notFound;
    }
    await response.close();
  });
  return server;
}

// The multi-threaded module of web/ in a real browser, where the audio
// callback runs on the AudioWorklet thread and opening the device gives the
// main thread back to the page. Under Node neither happens. Chrome runs
// headless with its own fake microphone: nothing is recorded, no permission
// is asked.
void main() {
  final chrome = _chrome();

  for (final name in const [
    'deinit while init is pending',
    'stop and deinit while setLoopback opens the device',
    'the end of a stream comes last',
    'the end of a stream comes after deinit too',
  ]) {
    test('multi-threaded module in Chrome: $name', () async {
      if (chrome == null) {
        markTestSkipped('needs Chrome or Chromium (CHROME_EXECUTABLE)');
        return;
      }
      final result = Completer<Map<String, dynamic>>();
      final opened = Completer<void>();
      final server = await _serve(result, opened);
      final profile = await Directory.systemTemp.createTemp(
        'flutter_recorder_chrome_',
      );
      final page = Uri.http('127.0.0.1:${server.port}', '/', {'case': name});
      final browser = await Process.start(chrome, [
        '--headless=new',
        '--no-first-run',
        '--use-mock-keychain',
        '--use-fake-device-for-media-stream',
        '--use-fake-ui-for-media-stream',
        '--autoplay-policy=no-user-gesture-required',
        '--mute-audio',
        '--user-data-dir=${profile.path}',
        '$page',
      ]);
      unawaited(browser.stdout.drain<void>());
      unawaited(browser.stderr.drain<void>());
      addTearDown(() async {
        browser.kill();
        await browser.exitCode;
        await server.close(force: true);
        try {
          await profile.delete(recursive: true);
        } on FileSystemException {
          // A process of the browser is still writing there.
        }
      });

      try {
        await opened.future.timeout(const Duration(seconds: 30));
      } on TimeoutException {
        markTestSkipped('Chrome did not open the page');
        return;
      }
      final outcome = await result.future.timeout(const Duration(seconds: 60));
      if (outcome['skipped'] == true) {
        markTestSkipped('${outcome['detail']}');
        return;
      }
      expect(outcome['ok'], isTrue, reason: '${outcome['detail']}');
    });
  }
}
