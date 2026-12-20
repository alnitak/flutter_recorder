// Calls _flutter_recorder_getFilterParamNames of a WebAssembly module of web/
// as lib/src/bindings/recorder_web.dart does: an array of <slots> pointers
// (4 bytes each in wasm32), whose capacity is passed, and one int for the
// count. Checks the count, that each name is a non-empty string, and that
// nothing past the array was written; then frees each name and the blocks.
//
// The array is the start of a larger block filled with a pattern, so that a
// write past it shows whatever the allocator does.
//
// usage: node web_param_names.js <glue.js> <filter> <parameters> <slots>
//   filter      0 AutoGain, 1 Echo Cancellation (RecorderFilterType)
//   parameters  the number of parameters of the filter (numParameters)
//   slots       the number of pointers in the array
// Exit code: 0 passed, 1 failed, 64 usage.
'use strict';
const path = require('path');

const [gluePath, filterArg, parametersArg, slotsArg] = process.argv.slice(2);
const filter = Number(filterArg);
const parameters = Number(parametersArg);
const slots = Number(slotsArg);
if (!gluePath || ![filter, parameters, slots].every(Number.isInteger) || slots < 1) {
  console.error('usage: node web_param_names.js <glue.js> <filter> <parameters> <slots>');
  process.exit(64);
}

const kGuardBytes = 256;
const kPattern = 0xab;
const glue = path.resolve(gluePath);

require(glue)({
  locateFile: (file) => path.join(path.dirname(glue), file),
  print() {},
  printErr() {},
}).then((M) => {
  const failures = [];
  const arrayBytes = slots * 4;
  const namesPtr = M._malloc(arrayBytes + kGuardBytes);
  const paramsCountPtr = M._malloc(4);
  M.HEAPU8.fill(kPattern, namesPtr, namesPtr + arrayBytes + kGuardBytes);
  M.setValue(paramsCountPtr, -1, 'i32');

  M._flutter_recorder_getFilterParamNames(filter, namesPtr, paramsCountPtr, slots);

  let changed = 0;
  for (let i = arrayBytes; i < arrayBytes + kGuardBytes; i++) {
    if (M.HEAPU8[namesPtr + i] !== kPattern) changed++;
  }
  if (changed !== 0) {
    failures.push(`${changed} bytes written past an array of ${slots} pointers`);
  }

  const count = M.getValue(paramsCountPtr, 'i32');
  const expected = Math.min(parameters, slots);
  if (count !== expected) {
    failures.push(`count ${count}, expected ${expected}`);
  }

  const names = [];
  for (let i = 0; i < Math.min(Math.max(count, 0), slots); i++) {
    const namePtr = M.getValue(namesPtr + i * 4, '*');
    const name = namePtr === 0 ? '' : M.UTF8ToString(namePtr);
    if (name.length === 0) failures.push(`name ${i} is empty`);
    names.push(name);
    if (namePtr !== 0) M._free(namePtr);
  }
  if (new Set(names).size !== names.length) {
    failures.push(`names repeated: ${JSON.stringify(names)}`);
  }

  M._free(paramsCountPtr);
  M._free(namesPtr);

  console.log(`filter ${filter}, ${slots} slots: ${JSON.stringify(names)}`);
  for (const failure of failures) console.log(`FAIL: ${failure}`);
  process.exit(failures.length === 0 ? 0 : 1);
}, (error) => {
  console.error(error);
  process.exit(1);
});
