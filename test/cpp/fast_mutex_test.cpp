// The spin FastMutex of the multi-threaded web build (src/fast_mutex.h), as
// WebAssembly with pthreads under Node: mutual exclusion, recursion and
// try_lock. MA_ENABLE_AUDIO_WORKLETS selects the spin lock, as
// web/compile_wasm.sh does for the multi-threaded module; natively FastMutex
// is std::recursive_mutex and this file is not built.
//
// The lock is keyed on the TLS base of the thread: every thread, the main one
// included, must have its own, and none may be 0 (0 means "no owner").
// The AudioWorklet thread itself only exists in a browser.
//
// exit 0: passed; 1: failed.
// Built by test/fast_mutex_test.dart:
//   em++ -std=c++17 -O2 -pthread -DMA_ENABLE_AUDIO_WORKLETS -Isrc \
//     -sPTHREAD_POOL_SIZE=5 -sEXIT_RUNTIME=1 -sENVIRONMENT=node,worker \
//     test/cpp/fast_mutex_test.cpp -o fast_mutex_test.js && node fast_mutex_test.js
#include "fast_mutex.h"

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <mutex>
#include <pthread.h>

#if !defined(__EMSCRIPTEN__) || !defined(MA_ENABLE_AUDIO_WORKLETS)
#error "build as WebAssembly with -pthread -DMA_ENABLE_AUDIO_WORKLETS"
#endif

namespace {

constexpr int kThreads = 4;
constexpr int kRounds = 200000;

FastMutex gMutex;
long gCounter = 0; // not atomic: only the lock keeps it right
uint32_t gBases[kThreads + 1];

uint32_t tlsBase() {
  return static_cast<uint32_t>(
      reinterpret_cast<uintptr_t>(__builtin_wasm_tls_base()));
}

void *count(void *arg) {
  const int id = static_cast<int>(reinterpret_cast<intptr_t>(arg));
  gBases[id] = tlsBase();
  for (int i = 0; i < kRounds; i++) {
    std::lock_guard<FastMutex> outer(gMutex);
    std::lock_guard<FastMutex> inner(gMutex); // recursive
    gCounter = gCounter + 1;
  }
  return nullptr;
}

std::atomic<int> gTryResult{-1};

void *tryOnce(void *) {
  const bool locked = gMutex.try_lock();
  if (locked)
    gMutex.unlock();
  gTryResult = locked ? 1 : 0;
  return nullptr;
}

// try_lock from another thread: whether it got the lock.
bool otherThreadGetsIt() {
  gTryResult = -1;
  pthread_t thread;
  pthread_create(&thread, nullptr, tryOnce, nullptr);
  pthread_join(thread, nullptr);
  return gTryResult == 1;
}

} // namespace

int main() {
  bool ok = true;

  // Mutual exclusion and recursion under contention.
  gBases[kThreads] = tlsBase();
  pthread_t threads[kThreads];
  for (intptr_t i = 0; i < kThreads; i++)
    pthread_create(&threads[i], nullptr, count, reinterpret_cast<void *>(i));
  for (int i = 0; i < kThreads; i++)
    pthread_join(threads[i], nullptr);
  const long expected = static_cast<long>(kThreads) * kRounds;
  std::printf("counter %ld (expected %ld), TLS bases:", gCounter, expected);
  for (int i = 0; i <= kThreads; i++)
    std::printf(" %u", gBases[i]);
  std::printf("\n");
  if (gCounter != expected)
    ok = false;
  for (int i = 0; i <= kThreads; i++) {
    if (gBases[i] == 0)
      ok = false;
    for (int j = 0; j < i; j++)
      if (gBases[i] == gBases[j])
        ok = false;
  }

  // try_lock: refused to another thread while the lock is held, however many
  // times, and given once the owner has released it as many times.
  gMutex.lock();
  gMutex.lock();
  const bool heldTwice = otherThreadGetsIt();
  gMutex.unlock();
  const bool heldOnce = otherThreadGetsIt();
  const bool ownerAgain = gMutex.try_lock();
  if (ownerAgain)
    gMutex.unlock();
  gMutex.unlock();
  const bool released = otherThreadGetsIt();
  std::printf("try_lock from another thread: held twice %d, held once %d, "
              "released %d; by the owner: %d\n",
              heldTwice, heldOnce, released, ownerAgain);
  if (heldTwice || heldOnce || !released || !ownerAgain)
    ok = false;

  std::printf("%s\n", ok ? "OK" : "FAILED");
  return ok ? 0 : 1;
}
