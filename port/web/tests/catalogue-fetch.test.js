'use strict';
const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const vm = require('node:vm');

const source = fs.readFileSync(require.resolve('../src/web_library.js'), 'utf8');

test('download stamps read the named OPFS file and ignore stale replies', async () => {
  const words = new Int32Array(new SharedArrayBuffer(12));
  const time = 1760000000123;
  const calls = [];
  const directory = {
    getDirectoryHandle: async (...args) => { calls.push(args); return directory; },
    getFileHandle: async (...args) => {
      calls.push(args);
      if (args[0] === 'missing.map') throw Error('missing');
      return {getFile: async () => ({lastModified: time})};
    }
  };
  let library, path;
  vm.runInNewContext(source, {
    addToLibrary: value => { library = value; },
    navigator: {storage: {getDirectory: async () => directory}},
    HEAP32: words, UTF8ToString: () => path, _free: () => {}
  });
  async function read(name, id = 7) {
    path = name;
    words.set([id, 0, 0]);
    library.web_js_download_stamp(1, 0, 7);
    await new Promise(setImmediate);
  }
  const file = '/data/custom_maps/Community Maps/Test.map';
  await read(file);
  assert.deepEqual(calls, [['custom_maps'], ['Community Maps'], ['Test.map']]);
  assert.equal(words[0], -7);
  assert.equal(words[1] * 4294967296 + (words[2] >>> 0), time);
  await read('/data/../Test.map');
  assert.deepEqual([...words], [0, 0, 0]);
  assert.equal(calls.length, 3);
  await read('/data/missing.map');
  assert.deepEqual([...words], [0, 0, 0]);
  await read(file, 8);
  assert.deepEqual([...words], [8, 0, 0]);
});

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

test('only the owning game tab can release the community transfer lock', async () => {
  let held = false;
  const requests = [];
  const navigator = {locks: {async request(name, options, run) {
    assert.equal(name, 'opence-community-transfer');
    assert.ok(options.ifAvailable);
    if (held) return run(null);
    held = true;
    try { await run({name}); } finally { held = false; }
  }}};
  function tab() {
    let library;
    const words = new Int32Array(new SharedArrayBuffer(8));
    vm.runInNewContext(source, { Module: {}, HEAP32: words, navigator, addToLibrary: l => { library = l; } });
    return (id, release = false) => {
      words[1] = id;
      library.web_js_download_lock(release ? 0 : 4, id);
      if (!release) requests.push(words[1]);
    };
  }
  const first = tab(), second = tab();
  first(1);
  second(1);
  first(2, true);
  second(2);
  first(1, true);
  await new Promise(resolve => setImmediate(resolve));
  second(3);
  second(3, true);
  assert.deepEqual(requests, [-1, 0, 0, -3]);
});
