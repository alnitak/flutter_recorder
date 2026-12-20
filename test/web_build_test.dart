import 'dart:io';

import 'package:flutter_recorder/flutter_recorder.dart';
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

/// The number of parameters in the comma-separated list [parameters].
int _count(String parameters) {
  final list = parameters.trim();
  if (list.isEmpty || list == 'void') return 0;
  return list.split(',').where((p) => p.trim().isNotEmpty).length;
}

/// The functions of `src/flutter_recorder.h`, with their number of
/// parameters.
Map<String, int> _declaredByHeader() {
  final header = File('src/flutter_recorder.h').readAsStringSync();
  final pattern = RegExp(
    r'FFI_PLUGIN_EXPORT\s[^;{]*?\b(flutter_recorder_\w+)\s*\(([^)]*)\)\s*;',
  );
  return {
    for (final match in pattern.allMatches(header))
      match.group(1)!: _count(match.group(2)!),
  };
}

/// The functions of the module the Dart code calls, with the number of
/// arguments it passes them.
Map<String, int> _calledByDart() {
  final pattern = RegExp(
    r"@JS\('RecorderModule\._(flutter_recorder_\w+)'\)\s*"
    r'external\s+[\w<>?]+\s+\w+\(([^)]*)\)',
  );
  return {
    for (final match in pattern.allMatches(
      File('lib/src/bindings/js_extension.dart').readAsStringSync(),
    ))
      match.group(1)!: _count(match.group(2)!),
  };
}

/// The functions of the module in [glue], with the number of arguments the
/// module takes. A build with assertions aborts on a call with another
/// number.
Map<String, int> _takenByModule(String glue) {
  final pattern = RegExp(
    r'createExportWrapper\("(flutter_recorder_\w+)",[^,]*,\s*(\d+)\)',
  );
  return {
    for (final match in pattern.allMatches(glue))
      match.group(1)!: int.parse(match.group(2)!),
  };
}

/// The body of the Dart method whose declaration starts with [signature].
String _method(String text, String signature) {
  final start = text.indexOf(signature);
  expect(start, isNot(-1), reason: signature);
  return text.substring(start, text.indexOf('\n  }\n', start));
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

      // The module is checked in: built before a parameter was added to a
      // function of the header, it aborts at the first call of the
      // function with the new number of arguments.
      test('the $build module takes the arguments of the header', () {
        final taken = _takenByModule(File(path).readAsStringSync());
        final declared = _declaredByHeader();
        expect(declared, contains('flutter_recorder_getFilterParamNames'));
        expect(
          {
            for (final MapEntry(key: name, value: count) in declared.entries)
              if (taken[name] != count)
                name: (header: count, module: taken[name]),
          },
          isEmpty,
          reason: 'build it again with web/compile_wasm.sh: $path',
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

    test('the Dart code passes the arguments of the header', () {
      final called = _calledByDart();
      final declared = _declaredByHeader();
      expect(called, contains('flutter_recorder_getFilterParamNames'));
      expect({
        for (final MapEntry(key: name, value: count) in called.entries)
          if (declared[name] != count)
            name: (dart: count, header: declared[name]),
      }, isEmpty);
    });

    // The module writes one pointer for each parameter into the array it is
    // given, and each name is a block of its own.
    test('the names of the filter parameters are read from the array', () {
      final method = _method(
        File('lib/src/bindings/recorder_web.dart').readAsStringSync(),
        'List<String> getFilterParamNames(',
      );
      expect(method, contains('final capacity = filterType.numParameters;'));
      expect(method, contains('wasmMalloc(capacity * 4)'));
      expect(
        RegExp(
          r'wasmGetFilterParamNames\(\s*filterType\.value,\s*namesPtr,'
          r'\s*paramsCountPtr,\s*capacity,?\s*\)',
        ).hasMatch(method),
        isTrue,
      );
      expect(method, contains("wasmGetI32Value(namesPtr + i * 4, '*')"));
      expect(method, contains('wasmFree(namePtr);'));
    });

    // The array is as long as the binding makes it, or shorter: the module
    // writes no pointer past the capacity it is given.
    for (final MapEntry(key: build, value: path) in builds.entries) {
      for (final filter in RecorderFilterType.values) {
        for (final slots in {filter.numParameters, 1}) {
          test('the $build module gives the names of the $filter parameters '
              'in $slots pointers', () async {
            if (!await _has('node')) {
              markTestSkipped('needs node');
              return;
            }
            final result = await Process.run('node', [
              'test/js/web_param_names.js',
              path,
              '${filter.value}',
              '${filter.numParameters}',
              '$slots',
            ]);
            expect(
              result.exitCode,
              0,
              reason: '${result.stdout}\n${result.stderr}',
            );
          });
        }
      }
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
