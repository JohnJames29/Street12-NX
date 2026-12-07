import { buildVerifiedCache } from './verified-cache.js';
import { extractShaders, sha256, validateGlslPackage } from './shader-sources.js';

function shaderTool(url, resultKey) {
  const worker = new Worker(url, { type: 'module' });
  const pending = new Map();
  let serial = 0;
  let failure;
  let ready;
  let rejectReady;
  const initialized = new Promise((resolve, reject) => { ready = resolve; rejectReady = reject; });
  worker.onerror = event => {
    failure = new Error(event.message || 'Shader compiler worker failed.');
    rejectReady(failure);
    for (const {reject} of pending.values()) reject(failure);
    pending.clear();
  };
  worker.onmessage = ({data}) => {
    if (data.ready) return ready();
    const job = pending.get(data.id);
    if (!job) return;
    pending.delete(data.id);
    if (data.error) job.reject(new Error(data.error));
    else job.resolve(data[resultKey]);
  };
  return {
    async run(params) {
      await initialized;
      if (failure) throw failure;
      const id = serial++;
      return new Promise((resolve, reject) => {
        pending.set(id, { resolve, reject });
        worker.postMessage({ id, ...params });
      });
    },
    close: () => worker.terminate(),
  };
}
function report(message) { postMessage({ message }); }
async function get(url, type = 'json') {
  const result = await fetch(url);
  if (!result.ok) throw new Error(`Missing ${url}. Start the server with the pinned shader toolchain configured.`);
  return result[type]();
}

self.onmessage = async ({data}) => {
  const compilers = [];
  const uam = [];
  try {
    const [{default: createTranslator}, {default: createLzx}, {readXexImage}, {lzxStep},
      {makeGlsl, packageShaders}, manifest, common] = await Promise.all([
      import('./_shader_tools/wasm/renut_hlsl.mjs'), import('./_shader_tools/wasm/lzx.mjs'),
      import('./_shader_tools/lib/xex.js'), import('./_shader_tools/lib/sources.js'),
      import('./_shader_tools/lib/build.js'), get('./shader-records.json'), get('./shader_common.h', 'arrayBuffer'),
    ]);
    const quiet = () => ({ print() {}, printErr() {} });
    const lzx = await createLzx(quiet());
    const decode = async file => (await readXexImage(new Uint8Array(await file.arrayBuffer()), lzxStep(lzx))).image;
    const containers = await extractShaders(data.files, manifest, decode,
      (count, total) => report(`Verified shader source records · ${count}/${total}`));
    if (data.extractOnly) { postMessage({ complete: true, count: containers.size }); return; }
    const status = await get('./shader-tools-status');
    if (data.browserOnly && !status.browserExact) throw new Error('The matching browser-only DXC builds are unavailable.');
    const pure = status.browserExact && (data.browserOnly || !status.exactReference);
    const program = pure ? './exact-glsl-worker.js' : status.exactReference ? './reference-glsl-worker.js' : './_shader_tools/glsl_worker.js';
    const translator = await createTranslator(quiet());
    const failures = [];
    for (let i = 0; i < Math.max(1, Math.min(4, (navigator.hardwareConcurrency || 2) - 1)); i++) compilers.push(shaderTool(program,'glsl'));
    let next = 0;
    const compile = (name, hlsl) => compilers[next++ % compilers.length].run({name,hlsl});
    const result = await makeGlsl([...containers.values()], translator, compile, new Uint8Array(common),
      report, fraction => report(`Translating shaders · ${Math.floor(fraction * 100)}%`), error => failures.push(error));
    const stems = new Set(result.shaders.map(shader => shader.name.toLowerCase()));
    const missing = [...containers.keys()].filter(name => !stems.has(name));
    if (result.failed || missing.length || stems.size !== containers.size) {
      throw new Error(`Shader output incomplete: ${result.shaders.length}/${containers.size}. ${failures.slice(0, 3).join(' ')}`);
    }
    if (pure) {
      const expected = await get('./_shader_tools/glsl-reference.json');
      if(Object.keys(expected).length!==379) throw Error('Incomplete reference GLSL hash list.');
      const mismatched = [];
      for(const {name,glsl} of result.shaders) {
        if(await sha256(glsl)!==expected[name.toLowerCase()]) mismatched.push(name);
      }
      if(mismatched.length) throw Error(`Browser GLSL differs for ${mismatched.length}/379 shaders: ${mismatched.slice(0,5).join(', ')}`);
    }
    const output = await packageShaders(result.shaders);
    validateGlslPackage(output, containers.keys());
    const fingerprints = data.audit ? await Promise.all(result.shaders.map(async ({name,glsl}) =>
      [name, Array.from(new Uint8Array(await crypto.subtle.digest('SHA-256',glsl)),
        value => value.toString(16).padStart(2,'0')).join('')])) : undefined;
    let cache;
    if (data.buildCache) {
      if (!pure && !status.exactReference) throw new Error('The verified cache requires an exact DXC chain.');
      compilers.forEach(compiler => compiler.close());
      const [{fnv1a64}, catalog, wasm] = await Promise.all([
        import('./_shader_tools/lib/variants.js'),get('./_shader_tools/variant-catalog.json'),
        get('./_shader_tools/wasm/uam.wasm','arrayBuffer'),
      ]);
      const count = Math.max(1,Math.min(8,(navigator.hardwareConcurrency || 2)-1));
      for (let i=0;i<count;i++) uam.push(shaderTool('./_shader_tools/uam_worker.js','dksh'));
      let next = 0;
      cache = await buildVerifiedCache(result.shaders,catalog,new Uint8Array(wasm),
        (stage,text)=>uam[next++%uam.length].run({stage,text}),fnv1a64,
        (current,total)=>report(`Verifying DKSH variants · ${current}/${total}`),count);
    }
    postMessage({ complete: true, count: result.shaders.length, output, cache, fingerprints },
      cache ? [output.buffer,cache.buffer] : [output.buffer]);
  } catch (error) { postMessage({ error: error.message }); }
  finally { compilers.forEach(compiler => compiler.close()); uam.forEach(worker => worker.close()); }
};
