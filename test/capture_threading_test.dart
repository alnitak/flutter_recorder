import 'dart:io';

import 'package:flutter_test/flutter_test.dart';

/// The text of `src/capture.cpp` from [start] up to the `}` that closes the
/// function, the first one at the start of a line.
String _function(String source, String start) {
  final from = source.indexOf(start);
  expect(from, greaterThanOrEqualTo(0), reason: '$start not found');
  final to = source.indexOf('\n}\n', from);
  expect(to, greaterThan(from), reason: 'end of $start not found');
  return source.substring(from, to);
}

void main() {
  const streamLock = 'std::lock_guard<FastMutex> lock(streamMutex);';
  const recordLock = 'std::lock_guard<FastMutex> lock(recordMutex);';

  group('What the audio thread shares with the other threads', () {
    late String source;

    setUpAll(() {
      source = File('src/capture.cpp').readAsStringSync();
    });

    // The stream buffer and the Opus pipeline of the stream are replaced when
    // the streaming starts and stops, while the audio thread may be using
    // them. All three take one lock.
    test('the audio callback uses the stream under the stream lock', () {
      final callback = _function(source, 'void data_callback(');
      final locked = callback.indexOf(streamLock);
      expect(locked, greaterThanOrEqualTo(0));
      for (final use in const [
        'userData->isStreamingData',
        'userData->streamOpusPipeline',
        'streamBuffer',
      ]) {
        expect(
          callback.indexOf(use),
          greaterThan(locked),
          reason: '$use is used before the lock is taken',
        );
      }
    });

    test('starting and stopping the streaming take the stream lock first', () {
      for (final name in const [
        'void Capture::startStreamingData(',
        'void Capture::stopStreamingData(',
      ]) {
        final body = _function(source, name);
        final locked = body.indexOf(streamLock);
        expect(locked, greaterThanOrEqualTo(0), reason: name);
        for (final use in const [
          'isStreamingData',
          'streamBuffer',
          'streamOpusPipeline',
        ]) {
          expect(
            body.indexOf(use),
            greaterThan(locked),
            reason: '$name uses $use before the lock is taken',
          );
        }
      }
    });

    // The writers of the recording and the buffer of the audio that comes
    // before a sound are opened, closed and replaced while the audio thread
    // may be writing to them. They have a lock of their own.
    test('the audio callback records under the record lock', () {
      final callback = _function(source, 'void data_callback(');
      final locked = callback.indexOf(recordLock);
      expect(locked, greaterThanOrEqualTo(0));
      for (final use in const [
        'detectSilence(userData,',
        'circularBuffer',
        'userData->isRecording',
        'writeRecording(userData',
      ]) {
        expect(
          callback.indexOf(use),
          greaterThan(locked),
          reason: '$use is used before the lock is taken',
        );
      }
    });

    test('the calls that change the recording take the record lock first', () {
      const uses = {
        'void Capture::setSecondsOfAudioToWriteBefore(': ['circularBuffer'],
        'CaptureErrors Capture::startRecording(': [
          'opusWriter.init(',
          'wav.init(',
          'isRecording = true',
        ],
        'void Capture::setPauseRecording(': ['isRecordingPaused'],
        // The state of the silence detection is the audio thread's too, and
        // it reads the options of the detection at every callback.
        'void Capture::setSilenceDetection(': [
          'is_silent = false',
          'isDetectingSilence = enable',
        ],
        'void Capture::setSilenceThresholdDb(': ['this->silenceThresholdDb ='],
        'void Capture::setSilenceDuration(': ['this->silenceDuration ='],
        'void Capture::closeRecording(': [
          'isRecording = false',
          'circularBuffer.reset()',
        ],
      };
      for (final MapEntry(key: name, value: used) in uses.entries) {
        final body = _function(source, name);
        final locked = body.indexOf(recordLock);
        expect(locked, greaterThanOrEqualTo(0), reason: name);
        for (final use in used) {
          final at = body.indexOf(use);
          expect(at, greaterThanOrEqualTo(0), reason: '$name has no $use');
          expect(
            at,
            greaterThan(locked),
            reason: '$name uses $use before the lock is taken',
          );
        }
      }
    });

    // The audio thread writes only while isRecording is set, and reads it
    // under the lock. The writers are closed once it is cleared, and nowhere
    // else.
    test('the writers are closed after the audio thread has left them', () {
      final close = _function(source, 'void Capture::closeRecording(');
      final cleared = close.indexOf('isRecording = false');
      expect(close.indexOf('wav.close()'), greaterThan(cleared));
      expect(close.indexOf('opusWriter.close()'), greaterThan(cleared));

      expect('wav.close()'.allMatches(source), hasLength(1));
      expect('opusWriter.close()'.allMatches(source), hasLength(1));
      expect(
        _function(source, 'void Capture::stopRecording('),
        contains('closeRecording();'),
      );
      final dispose = _function(source, 'void Capture::dispose(');
      expect(
        dispose.indexOf('closeRecording();'),
        greaterThan(dispose.indexOf('ma_device_uninit(')),
      );
    });

    // Started again with no stop, a WAV recording left its first file open
    // and with no length in its header. One that did not start left the
    // audio thread writing to a file that is not open.
    test('a recording that starts closes the one that is running', () {
      final start = _function(source, 'CaptureErrors Capture::startRecording(');
      final closed = start.indexOf('closeRecording();');
      expect(closed, greaterThanOrEqualTo(0));
      expect(start.indexOf('opusWriter.init('), greaterThan(closed));
      expect(start.indexOf('wav.init('), greaterThan(closed));

      // The writer does the same for the ones that use it alone.
      final wav = File('src/wav.h').readAsStringSync();
      final inits = 'CaptureErrors init('.allMatches(wav).toList();
      expect(inits, hasLength(2), reason: 'the native and the web writer');
      for (final init in inits) {
        final body = wav.substring(
          init.start,
          wav.indexOf('return', init.start),
        );
        expect(body, contains('close();'));
      }
    });

    // The device is opened again when the loopback is switched. The streaming
    // and the visualization went on, the recording was closed.
    test('a recording stays open while the device is opened again', () {
      final reinit = _function(source, 'CaptureErrors Capture::reinitDevice(');
      final kept = reinit.indexOf('mKeepRecording = true;');
      final opened = reinit.indexOf('init(mFilters,');
      expect(kept, greaterThanOrEqualTo(0));
      expect(opened, greaterThan(kept));
      expect(reinit.indexOf('mKeepRecording = false;'), greaterThan(opened));
      // Without a device there is nothing to record from.
      expect(
        reinit,
        contains(
          RegExp(r'if \(err != captureNoError\) \{\s*closeRecording\(\);'),
        ),
      );
      expect(
        _function(source, 'void Capture::dispose('),
        contains(RegExp(r'if \(!mKeepRecording\)\s*closeRecording\(\);')),
      );
    });

    // A filter is added, removed and replaced while the audio thread may be
    // running it: it crashed there. The list has a lock.
    test('the filters run and change under the lock of their list', () {
      final callback = _function(source, 'void data_callback(');
      final locked = callback.indexOf(
        'std::lock_guard<FastMutex> lock(userData->mFilters->mutex);',
      );
      expect(locked, greaterThanOrEqualTo(0));
      expect(callback.indexOf('mFilters->filters'), greaterThan(locked));
      expect(callback.indexOf('processDuplex('), greaterThan(locked));

      final filters = File('src/filters/filters.cpp').readAsStringSync();
      const lock = 'std::lock_guard<FastMutex> lock(mutex);';
      const changes = {
        'void Filters::setSampleRate(': 'std::swap(fo->filter, replacement);',
        'CaptureErrors Filters::addFilter(': 'filters.push_back(',
        'CaptureErrors Filters::removeFilter(': 'filters.erase(',
      };
      for (final MapEntry(key: name, value: change) in changes.entries) {
        final body = _function(filters, name);
        final at = body.indexOf(change);
        expect(at, greaterThanOrEqualTo(0), reason: '$name has no $change');
        final lockedAt = body.lastIndexOf(lock, at);
        expect(lockedAt, greaterThanOrEqualTo(0), reason: name);
        // Nothing but the change is done with the lock held: the lock is
        // taken in the block of the change.
        expect(
          body.substring(lockedAt, at),
          isNot(contains('}')),
          reason: '$name changes the list after the lock is released',
        );
      }
      // A filter is not destroyed while the audio thread may be in it.
      expect(filters, isNot(contains('filter.reset();')));
      expect(filters, isNot(contains('fo->filter = std::make_unique')));
    });

    test('the flags the audio thread reads are atomic', () {
      final header = File('src/capture.h').readAsStringSync();
      expect(header, contains('std::atomic<bool> mInited;'));
      expect(header, contains('std::atomic<bool> isLoopbackEnabled;'));
    });

    // The audio thread reads the analyzer at every callback. If it is the
    // first to ask for it while another thread is building it, it waits, and
    // on the AudioWorklet thread of the web build a wait aborts the module.
    test('the analyzer is built before the capture device', () {
      final init = _function(source, 'CaptureErrors Capture::init(');
      final built = init.indexOf('Analyzer::instance();');
      expect(built, greaterThanOrEqualTo(0));
      expect(init.indexOf('ma_device_init('), greaterThan(built));
    });
  });
}
