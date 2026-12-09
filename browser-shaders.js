import { sha256 } from './shader-sources.js';
import { blockSize, root } from './core.js';

export async function generateShaderFiles(files, report) {
  const requested = new URLSearchParams(location.search).get('workers');
  const worker=new Worker('./shader-worker.js',{type:'module'});
  let result;
  try {
    result=await new Promise((resolve,reject)=>{
      worker.onerror=event=>reject(Error(event.message || 'Browser shader build failed.'));
      worker.onmessage=({data})=>{
        if(data.error)reject(Error(data.error));
        else if(data.complete)resolve(data);
        else {
          if (data.warning) console.warn(data.message);
          report(data.message);
        }
      };
      worker.postMessage({files,buildCache:true,browserOnly:true,
        workers:requested === null ? undefined : Number(requested)});
    });
  } finally { worker.terminate(); }
  return Promise.all([['deko3d_glsl.bin',result.output],['deko3d_shaders.bin',result.cache]]
    .map(async ([name,bytes])=>{
      if(!bytes?.length)throw Error('Incomplete generated shader files.');
      const hashes=new Uint8Array(Math.ceil(bytes.length/blockSize)*32);
      for(let offset=0;offset<bytes.length;offset+=blockSize){
        const hex=await sha256(bytes.subarray(offset,offset+blockSize));
        hashes.set(Uint8Array.from(hex.match(/../g),n=>parseInt(n,16)),offset/blockSize*32);
      }
      const file=new Blob([bytes]);
      return {path:root+name, size:file.size, file, fingerprint:await sha256(hashes)};
    }));
}
