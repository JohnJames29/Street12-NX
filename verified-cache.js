import {sha256} from './shader-sources.js';

export const releaseCacheTag = 'uam110-sw8-bnx6';
const wasmHash = 'cbdf624ac4aa9b7a006275ea9065c532bcb4750eaeebc12999cb567b48834840';
const keyCount = 15884;
const encoder = new TextEncoder();

export function validateDksh(bytes, stage) {
  if (!(bytes instanceof Uint8Array) || bytes.length < 512) throw Error('Invalid DKSH size');
  const v = new DataView(bytes.buffer,bytes.byteOffset,bytes.byteLength);
  const header=v.getUint32(4,true), control=v.getUint32(8,true);
  const code=v.getUint32(12,true), program=v.getUint32(16,true);
  if (v.getUint32(0,true)!==0x48534b44 || header!==24 || control%256 || !code || code%256 ||
      control+code!==bytes.length || program<header || program+64>control || v.getUint32(20,true)!==1 ||
      v.getUint32(program,true)!==(stage===4 ? 1 : 0) || v.getUint32(program+4,true)>=code) {
    throw Error('Invalid DKSH program structure or stage');
  }
}

export async function buildCompatibleCache(shaders, catalog, wasm, compile, variants, report, warn, parallel) {
  if (await sha256(wasm) !== wasmHash) throw Error('Bundled uam compiler integrity check failed.');
  if (catalog.jobs?.length !== keyCount) throw Error('Incomplete variant catalogue.');
  const source = new Map(shaders.map(({name,glsl}) => {
    const text = new TextDecoder('utf-8',{fatal:true}).decode(glsl);
    if (!/^#version\s+\d+/.test(text) || !/\bvoid\s+main\s*\(/.test(text)) throw Error('Invalid GLSL entry: ' + name);
    return [name.toLowerCase(), {text,defaults:variants.specDefaults(text)}];
  }));
  if (source.size !== 379) throw Error('The expanded shader set is incomplete.');
  const seen = new Set();
  for (const {name,key,defines} of catalog.jobs) {
    if (!/^(?:vs|ps)_[a-f0-9]{16}(?:\.glsl)?$/i.test(name) ||
        !source.has(name.toLowerCase().replace(/\.glsl$/,'')) ||
        !/^[a-f0-9]{16}$/.test(key) || seen.has(key) ||
        typeof defines !== 'string' ||
        !/^(?:#define SPIRV_CROSS_CONSTANT_ID_\d+ \d+u\n)*$/.test(defines)) {
      throw Error('Invalid or duplicate variant description: ' + key);
    }
    seen.add(key);
  }
  const records = new Map(), signatures = new Map();
  let cursor = 0, done = 0, changedKeys = 0, changedCode = 0, collapsed = 0, stopped = false;
  async function consume() {
    while (!stopped && cursor < catalog.jobs.length) {
      const job = catalog.jobs[cursor++];
      const name = job.name.toLowerCase().replace(/\.glsl$/,'');
      const {text,defaults} = source.get(name);
      const requested = [...job.defines.matchAll(/ID_(\d+) (\d+)u/g)].map(m=>[Number(m[1]),Number(m[2])]);
      const code = variants.variantText(text, variants.declaredPairsOf(defaults,requested));
      const bytes = encoder.encode(code);
      const key = variants.fnv1a64(bytes).toString(16).padStart(16,'0');
      const stage = name.startsWith('ps_') ? 4 : 0;
      if (key !== job.key) changedKeys++;
      const signature = await sha256(bytes) + ':' + stage;
      if (signatures.has(key)) {
        if (signatures.get(key)!==signature) throw Error('Renderer cache key collision: '+key);
        collapsed++;
      } else {
        signatures.set(key,signature);
        const dksh = await compile(stage,code,key);
        validateDksh(dksh,stage);
        if (job.expected && await sha256(dksh)!==job.expected) {
          if (++changedCode <= 8) warn('Valid DKSH differs from reference bytes: ' + key + ' (' + name + ')');
        }
        records.set(key,dksh);
      }
      if (++done%100===0 || done===catalog.jobs.length) report(done,catalog.jobs.length);
    }
  }
  const tasks = Array.from({length:parallel}, () => consume().catch(error => {
    stopped = true;
    throw error;
  }));
  const failure = (await Promise.allSettled(tasks)).find(result => result.status === 'rejected');
  if (failure) throw failure.reason;
  if (!records.size || records.size + collapsed !== catalog.jobs.length) throw Error('Incomplete compiled cache.');
  if (changedKeys || changedCode || collapsed) {
    warn(`Reference comparison: ${changedKeys} rebuilt keys, ${changedCode} differing DKSH binaries, ${collapsed} equivalent variants.`);
  }
  return serializeCache(records);
}

// Also used by the maintainers' exact-reference comparison tool.
export function serializeCache(records) {
  if (!records.size) throw Error('Cannot write an empty cache.');
  const entries = [...records].sort(([a],[b]) => a<b ? -1 : a>b ? 1 : 0);
  const size = 24 + entries.reduce((sum,[,bytes])=>sum+12+bytes.length,0);
  const out = new Uint8Array(size);
  const view = new DataView(out.buffer);
  out.set(encoder.encode('BDKC'),0);
  view.setUint32(4,1,true);
  out.set(encoder.encode(releaseCacheTag),8);
  let at = 24;
  for (const [key,bytes] of entries) {
    view.setBigUint64(at,BigInt('0x'+key),true);
    view.setUint32(at+8,bytes.length,true);
    out.set(bytes,at+12);
    at += 12+bytes.length;
  }
  return out;
}
