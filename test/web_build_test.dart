import 'dart:io';

import 'package:flutter_test/flutter_test.dart';

/// The names the Dart code reads from the `RecorderModule` object.
Set<String> _namesReadByDart() {
  final pattern = RegExp(r"@JS\('RecorderModule\.(\w+)'\)");
  return {
    for (final path in const [
      'lib/src/bindings/js_extension.dart',
      'web/init_recorder_module.dart',
    ])
      for (final match in pattern.allMatches(File(path).readAsStringSync()))
        match.group(1)!,
  };
}

/// Whether [glue] puts [name] on the module object.
bool _isOnModule(String glue, String name) =>
    RegExp('Module\\["${RegExp.escape(name)}"\\]\\s*=[^=]').hasMatch(glue);

void main() {
  const builds = {
    'single-threaded': 'web/libflutter_recorder_plugin.js',
    'multi-threaded': 'web/libflutter_recorder_plugin_mt.js',
  };

  group('Web build', () {
    for (final MapEntry(key: build, value: path) in builds.entries) {
      test('the $build glue has what the Dart code reads', () {
        final glue = File(path).readAsStringSync();
        final names = _namesReadByDart()
          // Set when the module runs, by flutter_recorder_createWorkerInWasm.
          ..remove('wasmWorker');
        expect(names, contains('_flutter_recorder_setFftSmoothing'));
        expect(names, contains('HEAPF32'));

        expect(
          names.where((name) => !_isOnModule(glue, name)),
          isEmpty,
          reason: 'missing on the module object of $path',
        );
      });

      test('the $build glue loads without reading the memory', () {
        // A pthread worker and the AudioWorklet are given the memory after
        // the glue has loaded, and growMemViews() reads it. The glue has such
        // a line for each HEAP view when it is linked with EXPORT_ALL.
        final glue = File(path).readAsStringSync();
        expect(
          RegExp(
            r'Module\["HEAP\w+"\]\s*=\s*\(growMemViews\(\)',
          ).hasMatch(glue),
          isFalse,
          reason: path,
        );
      });
    }

    test('the build script does not link with EXPORT_ALL', () {
      final script = File('web/compile_wasm.sh').readAsStringSync();
      expect(RegExp(r'-s\s*EXPORT_ALL').hasMatch(script), isFalse);
    });

    // The loader tells the builds apart by it when the page loads the glue
    // itself, and the bindings then call `init` as that build needs.
    test('only the multi-threaded glue has Asyncify on the module', () {
      final glue = builds.map(
        (build, path) => MapEntry(build, File(path).readAsStringSync()),
      );
      expect(_isOnModule(glue['multi-threaded']!, 'Asyncify'), isTrue);
      expect(_isOnModule(glue['single-threaded']!, 'Asyncify'), isFalse);
    });

    test('the loader looks Asyncify up on the built module', () {
      final loader = File('web/init_recorder_module.dart').readAsStringSync();
      // Read from `RecorderModule` before the module is built, it is read
      // from the function that builds it, which never has it.
      expect(loader, isNot(contains("@JS('RecorderModule.Asyncify')")));
      expect(loader, contains('_hasAsyncify(built)'));

      final compiled = File(
        'web/init_recorder_module.dart.js',
      ).readAsStringSync();
      expect(
        compiled,
        contains('getOwnPropertyDescriptor'),
        reason: 'compile it again with web/compile_init_recorder_module.sh',
      );
    });

    // One piece of code saves a recording from the browser, for both
    // writers. The stream it writes through is closed by the step of the
    // promise chain that has it: in the next step its name is not in scope,
    // and a file that is never closed is never written. When the picker is
    // refused or the writing fails the file is downloaded, so that the
    // recording is not lost. Nothing is saved when the user closes the
    // picker.
    test('a recording is saved, with the picker or with a download', () {
      for (final writer in const ['src/wav.h', 'src/opus_ogg_writer.cpp']) {
        final text = File(writer).readAsStringSync();
        expect(text, contains('saveFileFromBrowser('), reason: writer);
        expect(text, isNot(contains('showSaveFilePicker')), reason: writer);
      }

      final closed = RegExp(
        r'writable\s*=>\s*writable\.write\(blob\)'
        r'\.then\(\(\)\s*=>\s*writable\.close\(\)\)',
      );
      final cancelled = RegExp(
        r'''err\.name\s*===\s*["']AbortError["']\)\s*return''',
      );
      // The download, as what the failure of the picker ends with.
      final downloaded = RegExp(
        r'\.catch\(\s*err\s*=>\s*\{[^]*?AbortError[^]*?download\(\);?\s*\}\s*\)',
      );
      for (final path in ['src/web_save.h', ...builds.values]) {
        final text = File(path).readAsStringSync();
        final reason = path.startsWith('web/')
            ? 'build it again with web/compile_wasm.sh: $path'
            : path;
        expect(closed.hasMatch(text), isTrue, reason: reason);
        expect(cancelled.hasMatch(text), isTrue, reason: reason);
        expect(downloaded.hasMatch(text), isTrue, reason: reason);
      }
    });

    // miniaudio keeps the devices of a page in `window.miniaudio`, made by
    // the first module that opens a device and holding functions of that
    // module. With flutter_soloud on the page the two modules shared it: at
    // the first click the notification of a device went to the module that
    // does not own it, which failed there, and closing a device of one
    // removed the listener that starts the audio of the other at that click.
    test('the module keeps its miniaudio devices in an object of its own', () {
      const shared = 'window.miniaudio';
      const own = 'window.flutter_recorder_miniaudio';

      final script = File('web/compile_wasm.sh').readAsStringSync();
      expect(script, contains("'s/window\\.miniaudio/$own/g'"));

      for (final path in builds.values) {
        final glue = File(path).readAsStringSync();
        final reason = 'build it again with web/compile_wasm.sh: $path';
        expect(glue, isNot(contains(shared)), reason: reason);
        expect(glue, contains('$own = {'), reason: reason);
        // The functions of the object reach it through this name, in the
        // block that makes it, and nowhere through the page.
        expect(glue, contains('let miniaudio = $own;'), reason: reason);
      }

      // The object is named by the page only in miniaudio: a name used
      // elsewhere would not be renamed with it.
      for (final path in const [
        'src/capture.cpp',
        'src/flutter_recorder.cpp',
        'lib/src/bindings/recorder_web.dart',
        'web/init_recorder_module.dart',
      ]) {
        expect(
          File(path).readAsStringSync(),
          isNot(contains(shared)),
          reason: path,
        );
      }
    });

    // A lock that has to wait aborts the module on the AudioWorklet thread.
    // The lock of emmalloc spins, the one of the default dlmalloc waits.
    test('the multi-threaded build allocates with emmalloc', () {
      final script = File('web/compile_wasm.sh').readAsStringSync();
      expect(script, contains('-s MALLOC=emmalloc'));

      // The build has its function names (-g).
      final wasm = String.fromCharCodes(
        File('web/libflutter_recorder_plugin_mt.wasm').readAsBytesSync(),
      );
      expect(wasm, contains('emmalloc_free'));
      expect(wasm, isNot(contains('dlmalloc')));
    });
  });
}
