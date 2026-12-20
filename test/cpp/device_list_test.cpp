// flutter_recorder_listCaptureDevices() writes no more entries than the
// arrays it is given can hold.
//
// The arrays are allocated with exactly the capacity passed, so that
// AddressSanitizer stops on an entry written past it. miniaudio's null
// backend reports one capture device.
//
// usage: device_list_test
// exit 0: done; 1: a wrong count.
//
// Built by test/aec_loopback_and_device_enum_test.dart. By hand, from the
// package root, see test/helpers/native_harness.dart for the flags.
#include "plugin_harness.h"

namespace {

int list(int capacity) {
  // malloc(0) is a block of its own too: writing to it is an overflow.
  auto **names = static_cast<char **>(std::malloc(sizeof(char *) * capacity));
  auto **ids = static_cast<int **>(std::malloc(sizeof(int *) * capacity));
  auto **defaults = static_cast<int **>(std::malloc(sizeof(int *) * capacity));
  int count = -1;
  flutter_recorder_listCaptureDevices(names, ids, defaults, &count, capacity);
  flutter_recorder_freeListCaptureDevices(names, ids, defaults, count);
  std::free(names);
  std::free(ids);
  std::free(defaults);
  return count;
}

} // namespace

int main() {
  const int all = list(16);
  const int none = list(0);
  const int one = list(1);
  std::printf("devices: %d with room for 16, %d for 0, %d for 1\n", all, none,
              one);
  if (all < 1 || none != 0 || one != 1) {
    std::printf("FAIL: wrong counts\n");
    return 1;
  }
  return 0;
}
