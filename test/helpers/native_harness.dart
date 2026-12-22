// Builds and runs the standalone C++ harnesses of test/cpp/ that link the
// whole plugin: src/ compiled with miniaudio's null backend alone, so no
// device is opened by the OS and no microphone permission is asked.
//
// Supported on macOS (the Xiph libraries of macos/libs) and Linux (the
// system ones through pkg-config, or linux/libs on x86-64). Not on Windows:
// the harnesses use POSIX calls and the build uses clang/gcc flags.
import 'dart:async';
import 'dart:convert';
import 'dart:io';

/// How a harness is compiled.
enum HarnessBuild {
  /// `-O1 -g`, with miniaudio's assertions.
  plain(['-O1', '-g']),

  /// AddressSanitizer and UndefinedBehaviorSanitizer.
  address([
    '-O1',
    '-g',
    '-fno-omit-frame-pointer',
    '-fsanitize=address,undefined',
    '-fno-sanitize-recover=undefined',
  ]),

  /// ThreadSanitizer.
  thread(['-O1', '-g', '-fno-omit-frame-pointer', '-fsanitize=thread']),

  /// The optimization of the build hook.
  release(['-O3', '-DNDEBUG']),

  /// The floating-point flags the build hook uses for Android.
  android(['-O3', '-DNDEBUG', '-ffast-math', '-fno-finite-math-only']);

  const HarnessBuild(this.flags);

  /// Compiler flags of this build.
  final List<String> flags;

  /// Flags the linker needs too.
  List<String> get linkFlags =>
      flags.where((f) => f.startsWith('-fsanitize')).toList();
}

/// The plugin sources a harness links, relative to the package root.
const pluginSources = [
  'src/flutter_recorder.cpp',
  'src/capture.cpp',
  'src/analyzer.cpp',
  'src/opus_ogg_writer.cpp',
  'src/opus_encoder_pipeline.cpp',
  'src/filters/filters.cpp',
  'src/filters/autogain.cpp',
  'src/filters/echo_cancellation.cpp',
  'src/miniaudio.cpp',
];

/// At most this many compilers run at once.
const _maxParallelCompiles = 4;

/// Why the harnesses cannot be built here, or null when they can.
String? harnessUnsupportedReason() {
  if (Platform.isWindows) {
    return 'the plugin harnesses use POSIX calls and clang/gcc flags';
  }
  if (!Platform.isMacOS && !Platform.isLinux) {
    return 'the plugin harnesses build on macOS and Linux only';
  }
  if (!_hasTool('c++') || !_hasTool('cc')) {
    return 'no C/C++ compiler (c++, cc)';
  }
  if (_xiph() == null) {
    return 'no Ogg, Opus and SpeexDSP libraries for this machine '
        '(pkg-config, or linux/libs on x86-64)';
  }
  return null;
}

bool _hasTool(String tool) {
  try {
    return Process.runSync(tool, const ['--version']).exitCode == 0;
  } on ProcessException {
    return false;
  }
}

typedef _Xiph = ({List<String> compile, List<String> link});

_Xiph? _xiphCache;
bool _xiphResolved = false;

_Xiph? _xiph() {
  if (_xiphResolved) return _xiphCache;
  _xiphResolved = true;
  if (Platform.isMacOS) {
    return _xiphCache = (
      compile: const ['-Imacos/include'],
      link: const ['-Lmacos/libs', '-lfr_ogg', '-lfr_opus', '-lfr_speexdsp'],
    );
  }
  // Linux: the system libraries first, then the prebuilt x86-64 ones.
  try {
    const libs = ['ogg', 'opus', 'speexdsp'];
    final cflags = Process.runSync('pkg-config', ['--cflags', ...libs]);
    final ldflags = Process.runSync('pkg-config', ['--libs', ...libs]);
    if (cflags.exitCode == 0 && ldflags.exitCode == 0) {
      List<String> split(Object? out) => (out! as String)
          .trim()
          .split(RegExp(r'\s+'))
          .where((s) => s.isNotEmpty)
          .toList();
      return _xiphCache = (
        compile: split(cflags.stdout),
        link: split(ldflags.stdout),
      );
    }
  } on ProcessException {
    // No pkg-config.
  }
  final machine = Process.runSync('uname', const ['-m']).stdout as String;
  if (machine.trim() == 'x86_64') {
    final libs = Directory('linux/libs').absolute.path;
    return _xiphCache = (
      compile: const ['-Ilinux/include'],
      link: [
        '-L$libs',
        '-Wl,-rpath,$libs',
        '-lfr_ogg',
        '-lfr_opus',
        '-lfr_speexdsp',
      ],
    );
  }
  return null;
}

/// A harness binary, built in a temporary folder that is deleted with
/// [dispose].
class NativeHarness {
  NativeHarness._(this.binary, this._directory);

  /// The path of the binary.
  final String binary;
  final Directory _directory;

  /// A folder the harness may write to.
  String get temp => _directory.path;

  /// Compiles [harness] (a file of test/cpp/) with the plugin sources.
  ///
  /// Run it from the package root, as `flutter test` does.
  static Future<NativeHarness> build(
    String harness, {
    HarnessBuild build = HarnessBuild.plain,
    List<String> defines = const [],
  }) async {
    final xiph = _xiph()!;
    final (cc, cxx) = _compilers(build);
    final directory = await Directory.systemTemp.createTemp(
      'flutter_recorder_harness_',
    );
    final temp = directory.path;
    final flags = [
      '-std=c++17',
      ...build.flags,
      '-DMA_ENABLE_ONLY_SPECIFIC_BACKENDS',
      '-DMA_ENABLE_NULL',
      ...defines,
      '-Isrc',
      '-Isrc/pffft',
      '-Itest/cpp',
      ...xiph.compile,
    ];
    final jobs = <(String, List<String>)>[
      (
        cc,
        [
          '-std=gnu99',
          '-O2',
          if (build == HarnessBuild.android) ...build.flags.skip(2),
          '-c',
          '-Isrc/pffft',
          'src/pffft/pffft.c',
          '-o',
          '$temp/pffft.o',
        ],
      ),
      for (final source in [...pluginSources, harness])
        (cxx, [...flags, '-c', source, '-o', '$temp/${_objectName(source)}']),
    ];
    try {
      await _runAll(jobs);
      final linked = await Process.run(cxx, [
        '-pthread',
        ...build.linkFlags,
        '$temp/pffft.o',
        for (final source in [...pluginSources, harness])
          '$temp/${_objectName(source)}',
        ...xiph.link,
        if (Platform.isLinux) ...['-ldl', '-lm'],
        '-o',
        '$temp/harness',
      ]);
      if (linked.exitCode != 0) {
        throw StateError('link failed:\n${linked.stderr}');
      }
    } on Object {
      await directory.delete(recursive: true);
      rethrow;
    }
    return NativeHarness._('$temp/harness', directory);
  }

  /// The C and C++ compilers for [build]: `cc` and `c++`, except for the
  /// ThreadSanitizer build on Linux, which takes clang when it is installed.
  /// GCC's libtsan enters setjmp through a branch that a glibc built for
  /// Branch Target Identification refuses: on such a CPU (Fedora on Apple
  /// silicon) any setjmp ends the process with SIGILL.
  static (String, String) _compilers(HarnessBuild build) {
    if (Platform.isLinux &&
        build == HarnessBuild.thread &&
        _hasTool('clang') &&
        _hasTool('clang++')) {
      return ('clang', 'clang++');
    }
    return ('cc', 'c++');
  }

  static String _objectName(String source) =>
      '${source.replaceAll(RegExp('[/.]'), '_')}.o';

  static Future<void> _runAll(List<(String, List<String>)> jobs) async {
    var next = 0;
    Future<void> worker() async {
      while (next < jobs.length) {
        final (tool, arguments) = jobs[next++];
        final result = await Process.run(tool, arguments);
        if (result.exitCode != 0) {
          throw StateError(
            'compile failed: $tool ${arguments.join(' ')}\n${result.stderr}',
          );
        }
      }
    }

    await Future.wait([
      for (var i = 0; i < _maxParallelCompiles; i++) worker(),
    ]);
  }

  /// Runs the binary with [arguments]. A run that lasts more than [timeout]
  /// is killed and reported with exit code -1.
  Future<HarnessResult> run(
    List<String> arguments, {
    Map<String, String> environment = const {},
    Duration timeout = const Duration(minutes: 2),
  }) async {
    final process = await Process.start(
      binary,
      arguments,
      environment: environment,
    );
    final stdout = process.stdout.transform(utf8.decoder).join();
    final stderr = process.stderr.transform(utf8.decoder).join();
    final exitCode = await process.exitCode.timeout(
      timeout,
      onTimeout: () {
        process.kill(ProcessSignal.sigkill);
        return -1;
      },
    );
    return HarnessResult(exitCode, await stdout, await stderr);
  }

  /// Deletes the temporary folder.
  Future<void> dispose() => _directory.delete(recursive: true);
}

/// The outcome of one run of a harness.
class HarnessResult {
  /// Creates a result.
  HarnessResult(this.exitCode, this.stdout, this.stderr);

  /// The exit code; -1 when the run was killed for lasting too long.
  final int exitCode;

  /// What the harness printed.
  final String stdout;

  /// What the harness and the sanitizers printed.
  final String stderr;

  @override
  String toString() => 'exit code $exitCode\n$stdout\n$stderr';
}
