// Vishwamitra Vedh for JavaScript (browsers and Node.js) on WebAssembly.
//
//   import { createVedh } from 'vishwamitra-vedh';
//   const vv = await createVedh();                 // Node: bundled wasm + data
//   const vv = await createVedh({ wasm, data });   // browser: URLs or bytes
//   vv.position(vv.julday(2000, 1, 1, 12, vv.GREGORIAN_CALENDAR), vv.MARS)
//
// Every C function vv_<name> becomes vv.<name>; constants drop the VV_
// prefix. Outputs are returned (a number, an array, {longitude, latitude,
// distance_au} or an object for several outputs); null means no event.
// Errors throw VedhError.
import { CONSTANTS, SIGNATURES } from './api.g.js';

export class VedhError extends Error {
  constructor(name, status) {
    super(`${name}: ${status === -1 ? 'invalid input or outside the data range'
      : status === -3 ? 'houses undefined here' : status}`);
    this.status = status;
  }
}

// Just enough WASI for a library that never prints or reads files: the
// environment is empty and file calls fail.
function wasiStub(getMemory) {
  const ENOSYS = 52;
  const view = () => new DataView(getMemory().buffer);
  return {
    environ_sizes_get: (count, size) => { view().setUint32(count, 0, true); view().setUint32(size, 0, true); return 0; },
    environ_get: () => 0,
    fd_close: () => ENOSYS, fd_fdstat_get: () => ENOSYS, fd_fdstat_set_flags: () => ENOSYS,
    fd_prestat_get: () => 8, fd_prestat_dir_name: () => ENOSYS, fd_read: () => ENOSYS,
    fd_seek: () => ENOSYS, fd_write: () => ENOSYS, path_open: () => ENOSYS,
    proc_exit: (code) => { throw new Error(`exit ${code}`); },
  };
}

async function bytesOf(source, fallbackUrl) {
  if (source instanceof ArrayBuffer || ArrayBuffer.isView(source)) return source;
  const url = source ?? fallbackUrl;
  if (typeof process !== 'undefined' && process.versions?.node && !(String(url).startsWith('http'))) {
    const { readFile } = await import('node:fs/promises');
    return readFile(url instanceof URL ? url : new URL(url, import.meta.url));
  }
  const response = await fetch(url);
  if (!response.ok) throw new Error(`cannot fetch ${url}: ${response.status}`);
  return response.arrayBuffer();
}

export async function createVedh(options = {}) {
  const wasmBytes = await bytesOf(options.wasm, new URL('./vishwamitra_vedh.wasm', import.meta.url));
  let memory;
  const { instance } = await WebAssembly.instantiate(wasmBytes, {
    wasi_snapshot_preview1: wasiStub(() => memory),
  });
  const x = instance.exports;
  memory = x.memory;
  x._initialize?.();

  const api = { VedhError };
  for (const [name, value] of Object.entries(CONSTANTS)) api[name.slice(3)] = value;

  const f64 = (ptr, n) => Array.from(new Float64Array(memory.buffer, ptr, n));
  const cstring = (ptr) => {
    if (!ptr) return null;
    const bytes = new Uint8Array(memory.buffer, ptr);
    let end = 0;
    while (bytes[end]) end++;
    return new TextDecoder().decode(bytes.subarray(0, end));
  };
  const allocString = (text) => {
    const bytes = new TextEncoder().encode(text);
    const ptr = x.malloc(bytes.length + 1);
    new Uint8Array(memory.buffer, ptr, bytes.length + 1).set([...bytes, 0]);
    return ptr;
  };

  for (const [name, { ret, params }] of Object.entries(SIGNATURES)) {
    const fn = x[name];
    if (!fn || name === 'vv_spk_state') continue;
    const inputs = params.filter((p) => p[1] === 'in');
    api[name.slice(3)] = (...args) => {
      if (args.length !== inputs.length) {
        throw new TypeError(`${name.slice(3)}() takes ${inputs.length} arguments`);
      }
      const values = [], outputs = [], freeList = [];
      let i = 0;
      for (const [pname, kind, type, size] of params) {
        if (kind === 'in') {
          const value = args[i++];
          if (type === 'const char *') {
            const ptr = allocString(String(value));
            freeList.push(ptr);
            values.push(ptr);
          } else values.push(value);
        } else {
          const bytes = kind === 'out_array' ? 8 * size : type === 'vv_position_result*' ? 24 : 8;
          const ptr = x.malloc(bytes);
          freeList.push(ptr);
          values.push(ptr);
          if (kind === 'out_array' && (name === 'vv_longitude_series' || name === 'vv_hindu_days')) {
            new Float64Array(memory.buffer, ptr, size).fill(0);
          }
          outputs.push([pname, kind, type, size, ptr]);
        }
      }
      try {
        const result = fn(...values);
        if (ret === 'const char *') return cstring(result);
        if (ret === 'void') return undefined;
        if (!outputs.length) return result;
        if (result === CONSTANTS.VV_NO_EVENT) return null;
        if (result < 0) throw new VedhError(name, result);
        const converted = outputs.map(([pname, kind, type, size, ptr]) => {
          if (kind === 'out_array') return f64(ptr, size);
          if (type === 'vv_position_result*') {
            const [longitude, latitude, distance_au] = f64(ptr, 3);
            return { longitude, latitude, distance_au };
          }
          if (type === 'int*') return new Int32Array(memory.buffer, ptr, 1)[0];
          if (type === 'constchar**') return cstring(new Uint32Array(memory.buffer, ptr, 1)[0]);
          return f64(ptr, 1)[0];
        });
        if (converted.length === 1) return converted[0];
        return Object.fromEntries(outputs.map((o, k) => [o[0], converted[k]]));
      } finally {
        freeList.forEach((ptr) => x.free(ptr));
      }
    };
  }

  // Events with an observer and result structure.
  api.nextEvent = (type, body, start, end, site = null) => {
    const site_ptr = site ? x.malloc(16) : 0;
    if (site) new Float64Array(memory.buffer, site_ptr, 2).set(site);
    const out = x.malloc(32);
    try {
      const status = x.vv_next_event(type, body, start, end, site_ptr, out);
      if (status === CONSTANTS.VV_NO_EVENT) return null;
      if (status < 0) throw new VedhError('vv_next_event', status);
      const [s, peak, e] = f64(out, 3);
      const [kind, visible] = new Int32Array(memory.buffer, out + 24, 2);
      return { start: s, peak, end: e, kind, visible };
    } finally {
      x.free(out);
      if (site_ptr) x.free(site_ptr);
    }
  };

  // WASM evaluates kernels provided as bytes. Native builds also accept a path.
  api.spkState = (input, target, center, et) => {
    if (!(input instanceof ArrayBuffer) && !ArrayBuffer.isView(input))
      throw new TypeError('spkState expects an ArrayBuffer or typed array');
    const bytes = ArrayBuffer.isView(input)
      ? new Uint8Array(input.buffer, input.byteOffset, input.byteLength)
      : new Uint8Array(input);
    if (!bytes.length) throw new VedhError('vv_spk_state_memory', -1);
    const ptr = x.malloc(bytes.length), out = x.malloc(48);
    try {
      if (!ptr || !out) throw new VedhError('vv_spk_state_memory', -1);
      new Uint8Array(memory.buffer, ptr, bytes.length).set(bytes);
      const status = x.vv_spk_state_memory(ptr, bytes.length, target, center, et, out);
      if (status === CONSTANTS.VV_NO_EVENT) return null;
      if (status < 0) throw new VedhError('vv_spk_state_memory', status);
      return f64(out, 6);
    } finally {
      if (ptr) x.free(ptr);
      if (out) x.free(out);
    }
  };

  // The wasm32 ABI stores both pointers and size_t in 32 bits.
  api.spkStateMany = (inputs, target, center, et) => {
    const name = 'vv_spk_state_buffers';
    if (!Array.isArray(inputs)) throw new TypeError('spkStateMany expects an array of buffers');
    if (!inputs.length || inputs.length > 0xffffffff / 4) throw new VedhError(name, -1);
    const allocated = [];
    const allocate = (size) => {
      const ptr = x.malloc(size);
      if (!ptr) throw new VedhError(name, -1);
      allocated.push(ptr);
      return ptr >>> 0;
    };
    try {
      const pointers = allocate(4 * inputs.length);
      const sizes = allocate(4 * inputs.length);
      const out = allocate(48);
      for (const [i, input] of inputs.entries()) {
        if (!(input instanceof ArrayBuffer) && !ArrayBuffer.isView(input))
          throw new TypeError('Each SPK kernel must be an ArrayBuffer or typed array');
        const bytes = ArrayBuffer.isView(input)
          ? new Uint8Array(input.buffer, input.byteOffset, input.byteLength)
          : new Uint8Array(input);
        if (!bytes.length || bytes.length > 0xffffffff) throw new VedhError(name, -1);
        const ptr = allocate(bytes.length);
        new Uint8Array(memory.buffer, ptr, bytes.length).set(bytes);
        new Uint32Array(memory.buffer, pointers, inputs.length)[i] = ptr;
        new Uint32Array(memory.buffer, sizes, inputs.length)[i] = bytes.length;
      }
      const status = x.vv_spk_state_buffers(pointers, sizes, inputs.length, target, center, et, out);
      if (status === CONSTANTS.VV_NO_EVENT) return null;
      if (status < 0) throw new VedhError(name, status);
      return f64(out, 6);
    } finally {
      allocated.forEach((ptr) => x.free(ptr));
    }
  };

  // The engine borrows this buffer until it installs a replacement or unloads.
  let dataPtr = 0;
  api.loadData = async (source) => {
    const input = await bytesOf(source, new URL('./vishwamitra-vedh-de440.vvd', import.meta.url));
    const bytes = ArrayBuffer.isView(input)
      ? new Uint8Array(input.buffer, input.byteOffset, input.byteLength)
      : new Uint8Array(input);
    if (!bytes.length) throw new VedhError('vv_load_data_memory', -1);
    const ptr = x.malloc(bytes.length);
    if (!ptr) throw new VedhError('vv_load_data_memory', -1);
    new Uint8Array(memory.buffer, ptr, bytes.length).set(bytes);
    const status = x.vv_load_data_memory(ptr, bytes.length);
    if (status) { x.free(ptr); throw new VedhError('vv_load_data_memory', status); }
    if (dataPtr) x.free(dataPtr);
    dataPtr = ptr;
  };
  api.unload_data = () => {
    x.vv_unload_data();
    if (dataPtr) x.free(dataPtr);
    dataPtr = 0;
  };
  if (options.data !== false) await api.loadData(options.data);
  return api;
}
