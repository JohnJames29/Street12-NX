import { sha256 } from './shader-sources.js';

export const releaseCacheTag = 'uam110-sw8-bnx6';
const wasmHash='cbdf624ac4aa9b7a006275ea9065c532bcb4750eaeebc12999cb567b48834840';
const keyCount=15884;

export function variantSource(source, defines) {
  const at=source.indexOf('\n')+1;
  return source.slice(0,at)+defines+source.slice(at);
}

export async function buildVerifiedCache(shaders, catalog, wasm, compile, keyOf, report=()=>{}, parallel=4) {
  if (catalog.jobs.length!==keyCount || await sha256(wasm)!==wasmHash) {
    throw new Error('The exact Street12 release uam build or variant catalogue is missing.');
  }
  const source = new Map(shaders.map(({name,glsl})=>[name.toLowerCase(),new TextDecoder().decode(glsl)]));
  if(source.size!==379) throw new Error('The expanded shader set is incomplete.');
  const seen=new Set();
  for(const {name,key} of catalog.jobs) {
    if(!source.has(name.toLowerCase().replace(/\.glsl$/, '')) || !/^[0-9a-f]{16}$/.test(key) || seen.has(key)) {
      throw new Error('Invalid release variant catalogue.');
    }
    seen.add(key);
  }
  let next=0,done=0;
  const records=new Map();
  await Promise.all(Array.from({length:parallel},async()=>{
    while(next<catalog.jobs.length) {
      const {name,defines,key,expected}=catalog.jobs[next++];
      const text=variantSource(source.get(name.toLowerCase().replace(/\.glsl$/,'')),defines);
      if(keyOf(new TextEncoder().encode(text)).toString(16).padStart(16,'0')!==key) {
        throw new Error(`Reference GLSL differs for variant ${key}.`);
      }
      const dksh=await compile(name.startsWith('ps_')?4:0,text);
      if(await sha256(dksh)!==expected) throw new Error(`Compiled DKSH differs for variant ${key}.`);
      records.set(key,dksh);
      if(++done%100===0 || done===catalog.jobs.length) report(done,catalog.jobs.length);
    }
  }));
  return serializeCache(records);
}

export function serializeCache(records) {
  if (records.size !== keyCount) throw new Error('Incomplete verified cache.');
  const entries=[...records].sort(([a],[b])=>a.localeCompare(b));
  const size=24+entries.reduce((n,[,bytes])=>n+12+bytes.length,0);
  const out=new Uint8Array(size);
  const view=new DataView(out.buffer);
  out.set(new TextEncoder().encode('BDKC'),0);
  view.setUint32(4,1,true);
  out.set(new TextEncoder().encode(releaseCacheTag),8);
  let at=24;
  for(const [key,bytes] of entries) {
    view.setBigUint64(at,BigInt('0x'+key),true);
    view.setUint32(at+8,bytes.length,true);
    out.set(bytes,at+12);
    at+=12+bytes.length;
  }
  return out;
}
