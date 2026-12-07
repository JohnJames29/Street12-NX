import createOldDxc from './_shader_tools/wasm/dxc_street12_2407.mjs';
import createNewDxc from './_shader_tools/wasm/dxc_street12_2609.mjs';
import createSpirvCross from './_shader_tools/wasm/spirv_cross.mjs';
import { loadPyodide } from './_shader_tools/vendor/pyodide/pyodide.mjs';
import { loadPython } from './_shader_tools/lib/py.js';
import { sha256 } from './shader-sources.js';

const quiet=()=>({print(){},printErr(){}});
async function makeDxc(factory,name,expected) {
  const response=await fetch('./_shader_tools/wasm/'+name);
  if(!response.ok) throw Error('Missing pinned WebAssembly DXC: '+name);
  const bytes=new Uint8Array(await response.arrayBuffer());
  if(await sha256(bytes)!==expected) throw Error('WebAssembly DXC fingerprint differs: '+name);
  const module=await WebAssembly.compile(bytes);
  return factory({...quiet(),instantiateWasm(imports,receive) {
    const instance=new WebAssembly.Instance(module,imports);
    receive(instance,module);
    return instance.exports;
  }});
}
const compilerResponse=await fetch('./_shader_tools/exact-dxc.json');
if(!compilerResponse.ok) throw Error('Pinned Street12 WebAssembly DXC build is unavailable.');
const compiler=await compilerResponse.json();
const old=await makeDxc(createOldDxc,'dxc_street12_2407.wasm',compiler.old);
let newer;
const cross=await makeDxc(createSpirvCross,'spirv_cross.wasm',compiler.cross);
const py=await loadPython(loadPyodide,new URL('./_shader_tools/vendor/pyodide/',import.meta.url).href,async name=>{
  const response=await fetch('./_shader_tools/py/'+name);
  if(!response.ok)throw Error('Missing synchronized GLSL pass: '+name);
  return response.text();
});
self.onmessage=async({data:{id,name,hlsl}})=>{
  try {
    const pixel=name.startsWith('ps_');
    const dxc=name==='ps_45CAA0A4813DE5FA' ?
      await (newer ??= makeDxc(createNewDxc,'dxc_street12_2609.wasm',compiler.new)) : old;
    const text=pixel?py.earlyAlpha([[name,hlsl]])[0][1]:hlsl;
    dxc.FS.writeFile('/s.hlsl',text);
    if(dxc.ccall('compile','number',['string','string','number'],['/s.hlsl','/s.spv',pixel?0:1])) {
      throw Error('Exact DXC rejected '+name);
    }
    cross.FS.writeFile('/s.spv',dxc.FS.readFile('/s.spv'));
    const result=cross.callMain(['/s.spv','--version','460','--vulkan-semantics','--relax-nan-checks','--output','/s.vk.glsl']);
    if(result!==0&&result!==undefined)throw Error('SPIRV-Cross rejected '+name);
    const source=cross.FS.readFile('/s.vk.glsl',{encoding:'utf8'});
    const stage=pixel?'frag':'vert';
    const glsl=new TextEncoder().encode(py.optimise(py.convert(source,stage),stage,name.slice(3)));
    postMessage({id,glsl},[glsl.buffer]);
  }catch(error){postMessage({id,error:error.message});}
};
postMessage({ready:true});
