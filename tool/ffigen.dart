// Generates the FFI bindings of `src/flutter_recorder.h` into
// `lib/src/bindings/flutter_recorder_bindings_generated.dart`.
//
// Run it after a change to the header, from any folder of the package:
//
//   dart run tool/ffigen.dart
//
// On Linux, when clang does not find the standard headers:
//
//   export CPATH="$(clang -v 2>&1 | grep "Selected GCC installation" | rev | cut -d' ' -f1 | rev)/include"
//   dart run tool/ffigen.dart

import 'dart:io';

import 'package:ffigen/ffigen.dart';

/// The header the bindings are generated from, in the package.
const _header = 'src/flutter_recorder.h';

/// The id of the code asset the `@Native` functions are looked up in. It is
/// the one `hook/build.dart` gives to the library it builds.
const _assetId = 'package:flutter_recorder/$_header';

Future<void> main() async {
  final packageRoot = Platform.script.resolve('../');

  await FfiGenerator(
    input: Input(
      entryPoints: [packageRoot.resolve(_header)],
      // Only what this header declares, and what that uses from the headers
      // it includes.
      include: (header) => header.path.endsWith(_header),
    ),
    output: Output(
      dart: DartOutput(
        path: packageRoot.resolve(
          'lib/src/bindings/flutter_recorder_bindings_generated.dart',
        ),
      ),
      style: const NativeExternalBindings(assetId: _assetId),
      commentType: const CommentType(CommentStyle.any, CommentLength.full),
      preamble: '''
// ignore_for_file: always_specify_types
// ignore_for_file: camel_case_types
// ignore_for_file: non_constant_identifier_names
''',
    ),
    visitors: [
      // Nothing is generated unless it is included here.
      Visitor(
        func: (node) => node.isIncluded = true,
        struct: (node) => node.isIncluded = true,
        union: (node) => node.isIncluded = true,
        global: (node) => node.isIncluded = true,
        macroConstant: (node) => node.isIncluded = true,
        unnamedEnumConstant: (node) => node.isIncluded = true,
        // An enum is a class of int constants, and the functions take ints.
        enumClass: (node) => node
          ..isIncluded = true
          ..style = EnumStyle.intConstants
          ..silenceWarning = true,
        typealias: (node) => node.isIncluded = TypealiasInclude.ifUsed,
      ),
    ],
  ).generate();
}
