import { indexDisc } from './disc.js';
import { indexSelection, writePackage } from './core.js';
import { prepareStandalone } from './standalone.js';
import { generateShaderFiles } from './browser-shaders.js';

const game=document.querySelector('#game');
const iso=document.querySelector('#iso');
const install=document.querySelector('#install');
const progress=document.querySelector('#progress');
const status=document.querySelector('#status');
const inputs=[game,iso,install];
let setup;
try {
  if(!window.showSaveFilePicker || !crypto.subtle) throw Error('Open the local installer in desktop Chrome or Edge.');
  const results=await Promise.all([fetch('game.json'),fetch('bundle.json'),fetch('INSTALL.txt'),fetch('shader-tools-status')]);
  if(!results[1].ok) throw Error('The private installer bundle has not been prepared on this machine.');
  if(results.some(response=>!response.ok)) throw Error('An installer file could not be loaded.');
  if(!(await results[3].json()).browserExact) throw Error('The pinned browser-only DXC builds are not available on this machine.');
  setup=await Promise.all([results[0].json(),results[1].json(),results[2].text()]);
} catch(error) { status.textContent=error.message; }
const update=()=>{install.disabled=!setup || !(game.files.length || iso.files.length);};
game.addEventListener('change',()=>{if(game.files.length)iso.value='';update();});
iso.addEventListener('change',()=>{if(iso.files.length)game.value='';update();});
update();

install.addEventListener('click',async()=>{
  inputs.forEach(input=>input.disabled=true);
  progress.hidden=true;
  try {
    const handle=await showSaveFilePicker({
      suggestedName:'Street12-NX-v0.91.0-SD.zip',
      types:[{description:'SD-card ZIP',accept:{'application/zip':['.zip']}}],
    });
    status.textContent='Checking the original disc…';
    const [manifest,bundle,instructions]=setup;
    const files=iso.files.length ? await indexDisc(iso.files[0]) : indexSelection(game.files);
    const plan=await prepareStandalone(files,manifest,bundle.entries,
      path=>fetch('./bundle/'+path.split('/').map(encodeURIComponent).join('/')),
      path=>{status.textContent='Reading verified installation files · '+path;});
    const shaders=await generateShaderFiles(files,message=>{status.textContent=message;});
    plan.files.unshift(...shaders);
    const writable=await handle.createWritable();
    progress.value=0;
    progress.hidden=false;
    const size=await writePackage(writable,plan,instructions,({done,total,path})=>{
      progress.value=done/total;
      const label=`Verifying and packing ${path} · ${Math.floor(done/total*100)}%`;
      if(status.textContent!==label)status.textContent=label;
    });
    progress.value=1;
    status.textContent=`ZIP ready · ${(size/2**30).toFixed(2)} GiB. Extract it to the SD root.`;
  } catch(error) {
    progress.hidden=true;
    status.textContent=error.name==='AbortError'?'Save cancelled.':error.message;
  } finally {
    inputs.forEach(input=>input.disabled=false);
    update();
  }
});
