// Runs lib/src/bindings/web_microphone.dart, compiled to JavaScript, against a
// fake navigator.mediaDevices: the call of the recorder gets its constraints
// and its stream is stopped when the device closes, the calls of the app are
// left as they are.
//
// usage: node web_microphone_test.js <compiled web_microphone_exports.dart> <case>
// Exit code: 0 passed, 1 failed, 64 usage.
'use strict';
const assert = require('assert');
const path = require('path');

/** The calls the browser gets: {constraints, allow(), refuse(error)}. */
const calls = [];

function makeStream(constraints) {
  const tracks = ['audio', 'video'].filter((kind) => constraints[kind])
      .map((kind) => ({kind, live: true, stop() { this.live = false; }}));
  return {getTracks: () => tracks, get live() { return tracks.some((t) => t.live); }};
}

const mediaDevices = {
  getUserMedia(constraints) {
    const call = {constraints};
    call.promise = new Promise((resolve, reject) => {
      call.allow = async () => {
        const stream = makeStream(constraints);
        resolve(stream);
        await settle();
        return stream;
      };
      call.refuse = async (error) => { reject(error); await settle(); };
    });
    calls.push(call);
    return call.promise;
  },
};

const settle = () => new Promise((resolve) => setTimeout(resolve, 0));

/** The call miniaudio makes each time it opens a device. */
function miniaudioCall() {
  mediaDevices.getUserMedia({audio: true, video: false}).catch(() => {});
  return calls.at(-1);
}

/** Opens the device as init() does with the single-threaded module. */
function open() {
  microphone.beginOpening();
  const call = miniaudioCall();
  microphone.endOpening();
  return call;
}

function appCall(constraints) {
  mediaDevices.getUserMedia(constraints).catch(() => {});
  return calls.at(-1);
}

const all = {echoCancellation: true, autoGainControl: true, noiseSuppression: true};

const cases = {
  async 'the recorder asks for its constraints'() {
    assert.deepEqual(open().constraints, {audio: all, video: false});
  },

  async 'the calls of the app are left as they are'() {
    await open().allow();
    for (const constraints of [
      {video: true},
      {audio: true},
      {audio: true, video: false},
      {audio: {echoCancellation: false}, video: true},
    ]) {
      const copy = structuredClone(constraints);
      const call = appCall(constraints);
      assert.equal(call.constraints, constraints);
      assert.deepEqual(constraints, copy);
    }
  },

  // The multi-threaded module gives the page back the main thread.
  async 'a call of the app while the device opens is left as it is'() {
    microphone.beginOpening();
    assert.deepEqual(appCall({video: true}).constraints, {video: true});
    const recorder = miniaudioCall();
    assert.deepEqual(recorder.constraints.audio, all);
    assert.equal(appCall({audio: true, video: false}).constraints.audio, true);
    microphone.endOpening();
  },

  async 'closing stops the stream of the recorder, not those of the app'() {
    const before = await appCall({audio: true, video: true}).allow();
    const recorder = await open().allow();
    const after = await appCall({video: true}).allow();
    microphone.close();
    assert.equal(recorder.live, false);
    assert.equal(before.live, true);
    assert.equal(after.live, true);
  },

  async 'a stream allowed after the device was closed is stopped'() {
    const call = open();
    microphone.close();
    assert.equal((await call.allow()).live, false);
    const next = await open().allow();
    assert.equal(next.live, true);
  },

  // setLoopback() opens the device again.
  async 'opening again stops the stream of the device before'() {
    const first = await open().allow();
    const second = await open().allow();
    assert.equal(first.live, false);
    assert.equal(second.live, true);
    microphone.close();
    assert.equal(second.live, false);
  },

  async 'an opening that failed before its request takes no call'() {
    microphone.beginOpening();
    microphone.endOpening();
    const app = appCall({audio: true, video: false});
    assert.equal(app.constraints.audio, true);
    const stream = await app.allow();
    microphone.close();
    assert.equal(stream.live, true);
  },

  // Without this the caller of a blocked camera waits forever (#77).
  async 'a refusal reaches the caller unchanged'() {
    const refusal = new DOMException('Permission denied', 'NotAllowedError');
    for (const start of [() => {}, () => microphone.beginOpening()]) {
      start();
      const promise = mediaDevices.getUserMedia({audio: true, video: false});
      calls.at(-1).refuse(refusal);
      await assert.rejects(promise, (error) => error === refusal);
    }
  },
};

const [compiled, name] = process.argv.slice(2);
if (!compiled || !(name in cases)) {
  console.error('usage: node web_microphone_test.js <compiled.js> <case>');
  process.exit(64);
}

// What the code compiled by dart2js expects of a browser.
globalThis.self = globalThis;
Object.defineProperty(globalThis, 'navigator', {value: {mediaDevices}});
process.on('unhandledRejection', (error) => {
  console.error('unhandled rejection:', error);
  process.exit(1);
});
require(path.resolve(compiled));

(async () => {
  microphone.hook();
  microphone.setConstraints(true);
  await cases[name]();
  await settle();
})().catch((error) => {
  console.error(error);
  process.exit(1);
});
