'use strict';
const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const vm = require('node:vm');

const source = fs.readFileSync(require.resolve('../src/web_library.js'), 'utf8');

// Run the page half of the real fetch with a shared reply slot. C normally
// owns the allocation and hands each request a fresh slot ID.
async function get(chunks, maximum, fixedOrigin, slotId = 7, rangeStart = 0) {
  const memory = new SharedArrayBuffer(512);
  const words = new Int32Array(memory);
  const bytes = new Uint8Array(memory);
  const strings = {};
  let library, options, complete;
  const done = new Promise(resolve => { complete = resolve; });
  vm.runInNewContext(source, {
    addToLibrary: value => { library = value; },
    AbortController, setTimeout, clearTimeout: timer => { clearTimeout(timer); complete(); },
    HEAP32: words, HEAPU8: bytes,
    _malloc: () => 256, _free: () => {},
    UTF8ToString: () => 'https://example.invalid/',
    stringToUTF8: (text, position) => { strings[position] = text; },
    fetch: async (_, request) => {
      options = request;
      const body = new ReadableStream({
        start(controller) {
          for (const chunk of chunks) controller.enqueue(Uint8Array.from(chunk));
          controller.close();
        }
      });
      return new Response(body, {headers: {'Signature': 'sig', 'Signature-Key': 'key'}});
    }
  });
  words[0] = slotId;
  library.web_js_fetch(1, 0, 7, maximum, fixedOrigin, rangeStart);
  await done;
  return {words, bytes, options, strings};
}

test('catalogue requests stay on the approved origin and omit credentials', async () => {
  const {options, words, bytes} = await get([[1], [2, 3]], 3, true);
  assert.equal(options.redirect, 'error');
  assert.equal(options.credentials, 'omit');
  assert.equal(options.referrerPolicy, 'no-referrer');
  assert.deepEqual([...words.slice(1, 5)], [1, 200, 256, 3]);
  assert.deepEqual([...bytes.slice(256, 260)], [1, 2, 3, 0]);
});

test('map ranges use inclusive offsets and keep the catalogue origin restrictions', async () => {
  const first = await get([[1, 2]], 2, true, 7, 1);
  const next = await get([[3]], 1, true, 7, 3);
  assert.equal(first.options.headers.Range, 'bytes=0-1');
  assert.equal(next.options.headers.Range, 'bytes=2-2');
  assert.equal(next.options.redirect, 'error');
  assert.equal(next.options.credentials, 'omit');
  assert.equal(next.options.referrerPolicy, 'no-referrer');
});

test('an oversized chunk aborts the response without publishing a partial catalogue', async () => {
  const {options, words} = await get([[1, 2], [3, 4]], 3, true);
  assert.equal(options.signal.aborted, true);
  assert.deepEqual([...words.slice(1, 5)], [1, 0, 0, 0]);
});

test('master lists keep their signature headers and late replies leave a new slot alone', async () => {
  const {options, strings} = await get([[1]], 8, false);
  assert.equal(options.redirect, undefined);
  assert.deepEqual(strings, {20: 'sig', 148: 'key'});
  const {words} = await get([[1]], 8, true, 8);
  assert.deepEqual([...words.slice(0, 5)], [8, 0, 0, 0, 0]);
});
