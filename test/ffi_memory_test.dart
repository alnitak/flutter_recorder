import 'dart:ffi';
import 'dart:io';
import 'dart:typed_data';

import 'package:ffi/ffi.dart';
import 'package:flutter_recorder/flutter_recorder.dart';
import 'package:flutter_recorder/src/bindings/recorder_io.dart';
import 'package:flutter_test/flutter_test.dart';

/// The text of a method of `recorder_io.dart` from [start] up to the `}` that
/// closes it, the first one indented as a member.
String _method(String source, String start) {
  final from = source.indexOf(start);
  expect(from, greaterThanOrEqualTo(0), reason: '$start not found');
  final to = source.indexOf('\n  }\n', from);
  expect(to, greaterThan(from), reason: 'end of $start not found');
  return source.substring(from, to);
}

// malloc_statistics_t of <malloc/malloc.h> (macOS).
final class _MallocStatistics extends Struct {
  @UnsignedInt()
  external int blocksInUse;
  @Size()
  external int sizeInUse;
  @Size()
  external int maxSizeInUse;
  @Size()
  external int sizeAllocated;
}

// struct mallinfo2 of <malloc.h> (glibc 2.33 and later).
final class _MallInfo2 extends Struct {
  @Size()
  external int arena;
  @Size()
  external int ordblks;
  @Size()
  external int smblks;
  @Size()
  external int hblks;
  @Size()
  external int hblkhd;
  @Size()
  external int usmblks;
  @Size()
  external int fsmblks;
  @Size()
  external int uordblks;
  @Size()
  external int fordblks;
  @Size()
  external int keepcost;
}

/// The bytes of the C heap in use, or null where this test cannot read it.
int Function()? _heapInUse() {
  final process = DynamicLibrary.process();
  if (Platform.isMacOS && process.providesSymbol('malloc_zone_statistics')) {
    final statistics = process
        .lookupFunction<
          Void Function(Pointer<Void>, Pointer<_MallocStatistics>),
          void Function(Pointer<Void>, Pointer<_MallocStatistics>)
        >('malloc_zone_statistics');
    return () => using((Arena arena) {
      final stats = arena<_MallocStatistics>();
      statistics(nullptr, stats);
      return stats.ref.sizeInUse;
    });
  }
  if (Platform.isLinux && process.providesSymbol('mallinfo2')) {
    final mallinfo2 = process
        .lookupFunction<_MallInfo2 Function(), _MallInfo2 Function()>(
          'mallinfo2',
        );
    return () {
      final info = mallinfo2();
      return info.uordblks + info.hblkhd;
    };
  }
  return null;
}

// The Dart side of the FFI on IO platforms: what it allocates for a call is
// freed, and the callables it hands to native code are closed only once
// native code can no longer call them.
void main() {
  group('recorder_io.dart', () {
    late String io;

    setUpAll(() {
      io = File('lib/src/bindings/recorder_io.dart').readAsStringSync();
    });

    // Calling a closed NativeCallable is undefined behavior, and a device
    // notification can come from a thread of the OS at any time: the
    // registration is retired first.
    test('the callables are retired before they are closed', () {
      final dispose = _method(io, '  void disposeNativeCallables() {');
      final retired = dispose.indexOf('_retireDartCallbacks();');
      expect(retired, greaterThanOrEqualTo(0));
      expect(dispose.indexOf('_closeAfterQueuedCalls('), greaterThan(retired));
      expect(dispose, isNot(contains('.close()')));

      final retire = _method(io, '  void _retireDartCallbacks() {');
      expect(
        retire,
        contains('flutter_recorder_clearDartCallbackRegistrationsForEngine('),
      );
      expect(
        retire,
        contains('flutter_recorder_clearDartCallbackRegistrations('),
      );

      final deinit = _method(io, '  void deinit() {');
      final disposed = deinit.indexOf('disposeNativeCallables();');
      expect(disposed, greaterThanOrEqualTo(0));
      expect(
        deinit.indexOf('bindings.flutter_recorder_deinit()'),
        greaterThan(disposed),
      );
    });

    test('the path given to startRecording is freed', () {
      final start = _method(io, '  void startRecording(');
      final call = start.indexOf('flutter_recorder_startRecording(');
      expect(call, greaterThanOrEqualTo(0));
      expect(start, contains('using('));
      expect(start, contains('path.toNativeUtf8(allocator: arena)'));
    });
  });

  // stopStreamingData() sends the end of the stream, and deinit() can follow
  // it at once. The calls native threads have made to the callables are then
  // still queued, and closing a callable drops them: the audio in them was
  // lost, and the memory they carry with it. The callables are called here as
  // the native threads do, with no device.
  group('the calls queued when the callables are disposed', () {
    final recorder = RecorderController().impl as RecorderFfi;

    /// Calls the stream callable with a chunk of [length] bytes of [value].
    void sendChunk(int value, int length) {
      final chunk = malloc<Uint8>(length);
      chunk.asTypedList(length).fillRange(0, length, value);
      recorder.nativeStreamDataCallable!.nativeFunction
          .asFunction<void Function(Pointer<UnsignedChar>, int)>()(
        chunk.cast(),
        length,
      );
    }

    /// Calls the visualization callable with one channel of [samples]
    /// samples, in one block, as the Analyzer does.
    void sendPacket(int samples) {
      final block = malloc<Uint8>(2 * sizeOf<Pointer<Float>>() + samples * 4);
      final pointers = block.cast<Pointer<Float>>();
      final wave = (block + 2 * sizeOf<Pointer<Float>>()).cast<Float>();
      wave.asTypedList(samples).fillRange(0, samples, 0);
      pointers[0] = wave;
      pointers[1] = nullptr;
      recorder.nativeVisualizationCallable!.nativeFunction
          .asFunction<
            void Function(
              int,
              Pointer<Pointer<Float>>,
              int,
              Pointer<Pointer<Float>>,
              int,
            )
          >()(1, pointers, samples, pointers + 1, 0);
    }

    /// The queued calls run, and the callables close behind them.
    Future<void> settle() =>
        Future<void>.delayed(const Duration(milliseconds: 1));

    // The blocks of package:ffi's malloc are freed by the native side with
    // free(), which on Windows is another allocator.
    final skip = Platform.isWindows ? 'malloc is not the C one' : null;

    test('deliver the audio, and nothing else', () async {
      final chunks = <Uint8List>[];
      var others = 0;
      final subscriptions = [
        recorder.uint8ListStream.listen((e) => chunks.add(e.rawData)),
        recorder.audioVisualizationEvents.listen((_) => others++),
        recorder.silenceChangedEvents.listen((_) => others++),
        recorder.deviceNotificationEvents.listen((_) => others++),
      ];
      await recorder.setDartEventCallbacks();
      sendChunk(1, 8192);
      sendChunk(2, 100);
      sendPacket(256);
      recorder.nativeSilenceChangedCallable!.nativeFunction
          .asFunction<void Function(bool, double)>()(true, -50);
      recorder.nativeDeviceNotificationCallable!.nativeFunction
          .asFunction<void Function(int)>()(0);
      recorder.deinit();
      expect(recorder.nativeStreamDataCallable, isNull);
      expect(chunks, isEmpty, reason: 'the calls are queued');

      await settle();
      expect(chunks.map((c) => (c.first, c.length)), [(1, 8192), (2, 100)]);
      expect(others, 0);
      for (final subscription in subscriptions) {
        await subscription.cancel();
      }
    }, skip: skip);

    test('come before those of the next registration', () async {
      final chunks = <int>[];
      final subscription = recorder.uint8ListStream.listen(
        (e) => chunks.add(e.rawData.first),
      );
      await recorder.setDartEventCallbacks();
      sendChunk(1, 16);
      final registered = recorder.setDartEventCallbacks();
      sendChunk(2, 16);
      await registered;
      await settle();
      expect(chunks, [1, 2]);
      recorder.deinit();
      await settle();
      await subscription.cancel();
    }, skip: skip);

    test('leave the C heap as they found it', () async {
      final heapInUse = _heapInUse();
      if (heapInUse == null) {
        markTestSkipped('the C heap is read on macOS and on Linux (glibc)');
        return;
      }
      Future<void> round() async {
        await recorder.setDartEventCallbacks();
        sendChunk(1, 16384);
        sendPacket(4096);
        recorder.deinit();
        await settle();
      }

      for (var i = 0; i < 20; i++) {
        await round();
      }
      const rounds = 300;
      final before = heapInUse();
      for (var i = 0; i < rounds; i++) {
        await round();
      }
      final perRound = (heapInUse() - before) / rounds;
      // Dropped with their call: 16,384 and 16,400 bytes.
      expect(perRound, lessThan(4096), reason: '$perRound bytes per round');
    }, skip: skip);
  });

  // listCaptureDevices allocates the arrays the native side fills, and the
  // native side allocates each entry. It needs no device and no permission.
  test('listCaptureDevices leaves the C heap as it found it', () {
    final heapInUse = _heapInUse();
    if (heapInUse == null) {
      markTestSkipped('the C heap is read on macOS and on Linux (glibc)');
      return;
    }
    final recorder = Recorder.instance;
    for (var i = 0; i < 200; i++) {
      recorder.listCaptureDevices();
    }
    const calls = 3000;
    final before = heapInUse();
    for (var i = 0; i < calls; i++) {
      recorder.listCaptureDevices();
    }
    final perCall = (heapInUse() - before) / calls;
    // Before M1 was fixed: 3,584 bytes per call on macOS.
    expect(perCall, lessThan(64), reason: '$perCall bytes per call');
  }, timeout: const Timeout(Duration(minutes: 5)));

  // The native side writes one name for each parameter, each a block of its
  // own, into an array the binding allocates. The filters need no device.
  test('the names of the filter parameters leave the C heap as it found '
      'it', () {
    final recorder = Recorder.instance;
    for (final filter in RecorderFilterType.values) {
      final names = recorder.getFilterParamNames(filter);
      expect(names, hasLength(filter.numParameters), reason: '$filter');
      expect(names.where((name) => name.isEmpty), isEmpty, reason: '$filter');
    }

    final heapInUse = _heapInUse();
    if (heapInUse == null) {
      markTestSkipped('the C heap is read on macOS and on Linux (glibc)');
      return;
    }
    const calls = 3000;
    final before = heapInUse();
    for (var i = 0; i < calls; i++) {
      for (final filter in RecorderFilterType.values) {
        recorder.getFilterParamNames(filter);
      }
    }
    final perCall = (heapInUse() - before) / calls;
    expect(perCall, lessThan(64), reason: '$perCall bytes per call');
  }, timeout: const Timeout(Duration(minutes: 5)));
}
