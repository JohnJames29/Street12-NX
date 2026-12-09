import {buildCompatibleCache} from './verified-cache.js';
import {extractShaders, sha256, validateGlslPackage} from './shader-sources.js';
import {withShaderPool, shaderWorkerCount} from './shader-pool.js';
import {translateShaders} from './shader-translation.js';

function report(message) { postMessage({message}); }
async function get(path, type='json') {
  const response = await fetch(new URL(path,import.meta.url));
  if (!response.ok) throw Error(`Missing ${path} (HTTP ${response.status}).`);
  return response[type]();
}

const quiet = () => ({print() {},printErr() {}});
const compiler = path => new Worker(new URL(path, import.meta.url), {type:'module'});

self.onmessage = async ({data}) => {
  const warnings = [];
  const warn = warning => {
    warnings.push(warning);
    postMessage({message:warning, warning:true});
  };
  try {
    const count = shaderWorkerCount(data.workers,navigator.hardwareConcurrency,navigator.deviceMemory);
    const [{default:createTranslator},{default:createLzx},{readXexImage},{lzxStep},
      {parseNumbers,writeInstalledPackage},manifest,common] = await Promise.all([
      import('./_shader_tools/wasm/renut_hlsl.mjs'),import('./_shader_tools/wasm/lzx.mjs'),
      import('./_shader_tools/lib/xex.js'),import('./_shader_tools/lib/sources.js'),
      import('./_shader_tools/lib/package.js'),get('./shader-records.json'),get('./shader_common.h','arrayBuffer'),
    ]);
    const lzx = await createLzx(quiet());
    const decode = async file => (await readXexImage(new Uint8Array(await file.arrayBuffer()),lzxStep(lzx))).image;
    const containers = await extractShaders(data.files,manifest,decode,
      (done,total)=>report(`Verified shader source records · ${done}/${total}`));
    if (data.extractOnly) { postMessage({complete:true,count:containers.size}); return; }
    const status = await get('./shader-tools-status');
    if (data.browserOnly && !status.browserExact) throw Error('The matching browser DXC builds are unavailable.');
    const browser = status.browserExact && (data.browserOnly || !status.exactReference);
    const glslProgram = browser ? './exact-glsl-worker.js' : status.exactReference
      ? './reference-glsl-worker.js' : './_shader_tools/glsl_worker.js';
    const shaders = await withShaderPool({name:'GLSL',count,create:()=>compiler(glslProgram),
      output:'glsl',report,warn},async (run,parallel)=>{
      const translator = await createTranslator(quiet());
      let last = -1;
      return translateShaders(containers,translator,new Uint8Array(common),parseNumbers,run,parallel,(done,total)=>{
        const percent = Math.floor(done*100/total);
        if (percent !== last) report(`Translating shaders · ${last=percent}%`);
      });
    });
    const decoder = new TextDecoder('utf-8',{fatal:true});
    const output = writeInstalledPackage(shaders.map(shader=>({...shader,glsl:decoder.decode(shader.glsl)})));
    validateGlslPackage(output,containers.keys());
    const expected = browser ? await get('./_shader_tools/glsl-reference.json').catch(()=>null) : null;
    const fingerprints = expected || data.audit
      ? await Promise.all(shaders.map(async ({name,glsl})=>[name,await sha256(glsl)])) : undefined;
    if (expected) {
      const mismatches = fingerprints.filter(([name,hash])=>expected[name.toLowerCase()] && expected[name.toLowerCase()]!==hash);
      if (mismatches.length) warn(`${mismatches.length}/${shaders.length} GLSL reference fingerprints differ.`);
    }
    let cache;
    if (data.buildCache) {
      if (!browser && !status.exactReference) throw Error('The release cache requires the compatible compiler chain.');
      const [variants,catalog,wasm] = await Promise.all([
        import('./_shader_tools/lib/variants.js'),get('./_shader_tools/variant-catalog.json'),
        get('./_shader_tools/wasm/uam.wasm','arrayBuffer'),
      ]);
      cache = await withShaderPool({name:'DKSH',count,create:()=>compiler('./_shader_tools/uam_worker.js'),
        output:'dksh',report,warn},(run,parallel)=>buildCompatibleCache(shaders,catalog,new Uint8Array(wasm),
        (stage,text,key)=>run({stage,text},key),variants,
        (done,total)=>report(`Compiling DKSH variants · ${done}/${total}`),warn,parallel));
    }
    postMessage({complete:true,count:shaders.length,output,cache,warnings,fingerprints:data.audit ? fingerprints : undefined},
      cache ? [output.buffer,cache.buffer] : [output.buffer]);
  } catch (error) {
    postMessage({error:error.message});
  }
};
