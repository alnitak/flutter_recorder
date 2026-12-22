import 'dart:io';

import 'package:flutter_test/flutter_test.dart';

/// Runs [executable] and gives its result.
Future<ProcessResult> _run(String executable, List<String> arguments) =>
    Process.run(executable, arguments);

/// The text of [source] from [start] up to the `}` that closes the function,
/// the first one at the start of a line.
String _function(String source, String start) {
  final from = source.indexOf(start);
  expect(from, greaterThanOrEqualTo(0), reason: '$start not found');
  final to = source.indexOf('\n}\n', from);
  expect(to, greaterThan(from), reason: 'end of $start not found');
  return source.substring(from, to);
}

/// Builds test/cpp/recording_test.cpp with [optimization] (the optimization
/// and the sanitizer flags) in a new temporary folder, and gives the folder.
/// At most four compilers run at a time.
Future<String> _buildRecordingTest(List<String> optimization) async {
  final temp = (await Directory.systemTemp.createTemp(
    'flutter_recorder_recording_test_',
  )).path;
  final sanitizers = optimization
      .where((f) => f.startsWith('-fsanitize') || f.startsWith('-fno-sanitize'))
      .toList();
  final flags = [
    '-std=c++17',
    ...optimization,
    '-DMA_ENABLE_ONLY_SPECIFIC_BACKENDS',
    '-DMA_ENABLE_NULL',
    '-Isrc',
    '-Isrc/pffft',
    '-Imacos/include',
  ];
  const sources = {
    'recording_test': 'test/cpp/recording_test.cpp',
    'capture': 'src/capture.cpp',
    'analyzer': 'src/analyzer.cpp',
    'opus_ogg_writer': 'src/opus_ogg_writer.cpp',
    'opus_encoder_pipeline': 'src/opus_encoder_pipeline.cpp',
    'filters': 'src/filters/filters.cpp',
    'autogain': 'src/filters/autogain.cpp',
    'echo_cancellation': 'src/filters/echo_cancellation.cpp',
  };
  final jobs = <(String, List<String>)>[
    (
      'cc',
      [
        '-std=gnu99',
        '-O1',
        '-c',
        '-Isrc/pffft',
        'src/pffft/pffft.c',
        '-o',
        '$temp/pffft.o',
      ],
    ),
    for (final MapEntry(key: name, value: source) in sources.entries)
      ('c++', [...flags, '-c', source, '-o', '$temp/$name.o']),
  ];
  var next = 0;
  Future<void> worker() async {
    while (next < jobs.length) {
      final (tool, arguments) = jobs[next++];
      final result = await _run(tool, arguments);
      expect(result.exitCode, 0, reason: '${result.stderr}');
    }
  }

  await Future.wait([for (var i = 0; i < 4; i++) worker()]);
  final linked = await _run('c++', [
    '-pthread',
    ...sanitizers,
    '$temp/pffft.o',
    for (final name in sources.keys) '$temp/$name.o',
    '-Lmacos/libs',
    '-lfr_ogg',
    '-lfr_opus',
    '-lfr_speexdsp',
    '-o',
    '$temp/recording_test',
  ]);
  expect(linked.exitCode, 0, reason: '${linked.stderr}');
  return temp;
}

void main() {
  // test/cpp/circular_buffer_test.cpp: the buffer that keeps the audio of a
  // silence, the last seconds of which are written when a sound starts.
  test('circular_buffer_test.cpp passes', () async {
    if (Platform.isWindows) {
      return;
    }
    final tempDirectory = await Directory.systemTemp.createTemp(
      'flutter_recorder_circular_buffer_test_',
    );
    addTearDown(() => tempDirectory.delete(recursive: true));
    final binary = '${tempDirectory.path}/circular_buffer_test';
    const build = [
      '-std=c++17',
      '-O1',
      '-g',
      '-Isrc',
      'test/cpp/circular_buffer_test.cpp',
    ];

    // With the sanitizers a write outside the storage of the buffer stops
    // the test. Not every toolchain has their runtime: without them the
    // test still checks every value.
    var built = await _run('c++', [
      '-fsanitize=address,undefined',
      '-fno-sanitize-recover=undefined',
      ...build,
      '-o',
      binary,
    ]);
    if (built.exitCode != 0) {
      built = await _run('c++', [...build, '-o', binary]);
    }
    expect(built.exitCode, 0, reason: '${built.stdout}\n${built.stderr}');

    final result = await _run(binary, const []);
    expect(result.exitCode, 0, reason: '${result.stdout}\n${result.stderr}');
  }, timeout: const Timeout(Duration(minutes: 3)));

  // test/cpp/recording_test.cpp plays the audio thread: it calls the audio
  // callback with a known signal during a recording, and reads the file
  // back. No audio hardware: miniaudio is built with its null backend alone.
  // With the sanitizers a write outside a buffer stops the test, and an
  // allocation of more than 256 MB too.
  test('recording_test.cpp passes', () async {
    if (!Platform.isMacOS) {
      markTestSkipped('built against the Ogg and Opus libraries in macos/libs');
      return;
    }
    final temp = await _buildRecordingTest(const [
      '-O1',
      '-g',
      '-fsanitize=address,undefined',
      '-fno-sanitize-recover=undefined',
    ]);
    addTearDown(() => Directory(temp).delete(recursive: true));
    final result = await Process.run(
      '$temp/recording_test',
      [temp],
      // The test does not free what the plugin keeps for its lifetime.
      environment: const {
        'ASAN_OPTIONS': 'detect_leaks=0 max_allocation_size_mb=256',
      },
    );
    expect(result.exitCode, 0, reason: '${result.stdout}\n${result.stderr}');
  }, timeout: const Timeout(Duration(minutes: 5)));

  // The check for a NaN or an infinity is a std::isfinite, which
  // -ffast-math alone removes: the Android build keeps it with
  // -fno-finite-math-only.
  test('recording_test.cpp seconds, with the flags of Android', () async {
    if (!Platform.isMacOS) {
      markTestSkipped('built against the Ogg and Opus libraries in macos/libs');
      return;
    }
    final temp = await _buildRecordingTest(const [
      '-O3',
      '-DNDEBUG',
      '-ffast-math',
      '-fno-finite-math-only',
      '-fsanitize=undefined',
      '-fno-sanitize-recover=undefined',
    ]);
    addTearDown(() => Directory(temp).delete(recursive: true));
    final result = await Process.run('$temp/recording_test', [temp, 'seconds']);
    expect(result.exitCode, 0, reason: '${result.stdout}\n${result.stderr}');
  }, timeout: const Timeout(Duration(minutes: 5)));

  group('Recording', () {
    late String capture;

    setUpAll(() {
      capture = File('src/capture.cpp').readAsStringSync();
    });

    // The audio from before a sound used to go to the WAV writer whatever
    // the format: with an Opus recording that writer is not open.
    test('one function writes to the file, in the format of the recording', () {
      final write = _function(capture, 'static void writeRecording(');
      expect(write, contains('recordingFormatOpusOgg'));
      expect(write, contains('userData->opusWriter.write('));
      expect(write, contains('userData->wav.write('));
      expect('wav.write('.allMatches(capture), hasLength(1));
      expect('opusWriter.write('.allMatches(capture), hasLength(1));

      // The audio kept from before a sound, and what the callback records.
      expect(
        _function(capture, 'static void writeOwedAudio('),
        contains('writeRecording(userData, pre_roll_scratch.data()'),
      );
      expect(
        'writeRecording(userData, captured, frameCount)'.allMatches(
          _function(capture, 'void data_callback('),
        ),
        hasLength(1),
      );
    });

    test('the audio kept from before a sound has every channel', () {
      final callback = _function(capture, 'void data_callback(');
      expect(
        callback,
        contains(
          RegExp(
            r'const size_t samples =\s*'
            r'\(size_t\)frameCount \* userData->deviceConfig\.capture\.channels;',
          ),
        ),
      );
      expect(
        'circularBuffer->push(capturedFloat, (unsigned int)samples);'
            .allMatches(callback),
        hasLength(2),
      );
      // Sized in whole frames, so that what is dropped is whole frames, and
      // written out a block of whole frames at a time.
      final sized = _function(
        capture,
        'void Capture::setSecondsOfAudioToWriteBefore(',
      );
      expect(
        sized,
        contains('const size_t channels = deviceConfig.capture.channels;'),
      );
      expect(sized, contains('(unsigned int)(frames * channels)'));
      expect(sized, contains('kPreRollScratchFrames * channels'));
    });

    // Dart runs its callback after the native call has returned, when a
    // pointer to a local of the audio thread points to something else.
    test('the silence callback is given values, not pointers to them', () {
      expect(
        File('src/common.h').readAsStringSync(),
        contains(
          RegExp(
            r'typedef void \(\*dartSilenceChangedCallback_t\)\(\s*bool isSilent,'
            r'\s*float energyDb\);',
          ),
        ),
      );
      expect(
        _function(capture, 'static void reportSilence('),
        contains('onSilence(isSilent, energy_db.load());'),
      );
      expect(
        File(
          'lib/src/bindings/flutter_recorder_bindings_generated.dart',
        ).readAsStringSync(),
        contains('ffi.Void Function(ffi.Bool isSilent, ffi.Float energyDb);'),
      );
      expect(
        File('lib/src/bindings/recorder_io.dart').readAsStringSync(),
        contains(
          'void _silenceChangedCallback(bool isSilent, double energyDb)',
        ),
      );
    });

    // The clock of the system can be set while a silence lasts, and the
    // audio thread of a browser has no other one.
    test(
      'the time of a silence is counted in frames, not read from a clock',
      () {
        expect(capture, isNot(contains('clock_gettime')));
        expect(capture, isNot(contains('CLOCK_REALTIME')));
        expect(capture, isNot(contains('std::chrono')));
        final detect = _function(capture, 'void detectSilence(');
        expect(detect, contains('silence_frames += frameCount;'));
        expect(detect, contains('(double)silence_frames / sampleRate'));
      },
    );

    // A level that comes back before silenceDuration started no silence for
    // the listener: it is not told that one ended.
    test('only a silence that was reported is reported as ended', () {
      final detect = _function(capture, 'void detectSilence(');
      expect('reportSilence('.allMatches(detect), hasLength(2));
      expect(detect, contains('reportSilence(true);'));
      expect(
        detect.indexOf('reportSilence(false);'),
        greaterThan(detect.indexOf('if (wasReported) {')),
      );
    });

    // Without an encoder for the audio there is no recording: no file is
    // made for it, and none is left open.
    test('the Opus writer makes its file after its encoder', () {
      final init = _function(
        File('src/opus_ogg_writer.cpp').readAsStringSync(),
        'CaptureErrors OpusOggWriter::init(',
      );
      final encoder = init.indexOf('mPipeline.init(');
      final file = init.indexOf('fopen(path');
      expect(encoder, greaterThanOrEqualTo(0));
      expect(file, greaterThan(encoder));
      expect(init.indexOf('mIsRecording = true;'), greaterThan(file));
    });

    // Set before init(), the options of the silence detection were dropped
    // with no word, and the detection ran with its defaults.
    test('the silence options are kept when set before init', () {
      final exports = File('src/flutter_recorder.cpp').readAsStringSync();
      for (final name in const [
        'flutter_recorder_setSilenceThresholdDb(',
        'flutter_recorder_setSilenceDuration(',
        'flutter_recorder_setSecondsOfAudioToWriteBefore(',
      ]) {
        final body = _function(exports, 'FFI_PLUGIN_EXPORT void $name');
        expect(body, isNot(contains('isInited()')), reason: name);
        expect(body, contains('capture.set'), reason: name);
      }
    });

    // Each call left a line for each name on the output, and a block of
    // memory that nothing freed.
    test('the names of the filter parameters are given with no print', () {
      final names = _function(
        File('src/flutter_recorder.cpp').readAsStringSync(),
        'FFI_PLUGIN_EXPORT void flutter_recorder_getFilterParamNames(',
      );
      expect(names, isNot(contains('printf')));
      expect(names, isNot(contains('malloc')));
      expect(names, contains('names[i] = strdup('));
    });

    // The module reads the path as a C string and copies it.
    test('on the web the path is passed with its final zero, then freed', () {
      final start = _function(
        File('lib/src/bindings/recorder_web.dart').readAsStringSync(),
        '  void startRecording(String path,',
      );
      expect(start, contains('final bytes = utf8.encode(path);'));
      expect(start, contains('wasmMalloc(bytes.length + 1)'));
      expect(start, contains("wasmSetValue(pathPtr + bytes.length, 0, 'i8');"));
      expect(
        start.indexOf('wasmFree(pathPtr);'),
        greaterThan(start.indexOf('wasmStartRecording(pathPtr')),
      );
    });
  });
}
