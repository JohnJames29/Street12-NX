import { indexDisc } from './disc.js';
import { indexSelection, writePackage } from './core.js';
import { findGameData, prepareStandalone } from './standalone.js';
import { generateShaderFiles } from './browser-shaders.js';

const game=document.querySelector('#game');
const iso=document.querySelector('#iso');
const install=document.querySelector('#install');
const progress=document.querySelector('#progress');
const status=document.querySelector('#status');
const modes=[...document.querySelectorAll('input[name=mode]')];
const inputs=[game,iso,install,...modes];
const updating=()=>document.querySelector('#mode-update').checked;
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
function showMode() {
  document.querySelector('#install-hint').hidden=updating();
  document.querySelector('#update-hint').hidden=!updating();
  document.querySelector('#game-label').textContent=updating() ? 'GameData folder or original game folder' : 'Original Xbox 360 game folder';
  install.textContent=updating() ? 'Create update ZIP' : 'Create SD-card ZIP';
}
modes.forEach(mode=>mode.addEventListener('change',showMode));
showMode();
update();

install.addEventListener('click',async()=>{
  inputs.forEach(input=>input.disabled=true);
  progress.hidden=true;
  const updateOnly=updating();
  try {
    const handle=await showSaveFilePicker({
      suggestedName:updateOnly ? 'Street12-NX-v1.0.0-Update.zip' : 'Street12-NX-v1.0.0-SD.zip',
      types:[{description:'SD-card ZIP',accept:{'application/zip':['.zip']}}],
    });
    status.textContent='Checking the original disc…';
    const [manifest,bundle,instructions]=setup;
    const selected=iso.files.length ? await indexDisc(iso.files[0]) : indexSelection(game.files);
    const files=updateOnly ? findGameData(selected) : selected;
    const plan=await prepareStandalone(files,manifest,bundle.entries,
      path=>fetch('./bundle/'+path.split('/').map(encodeURIComponent).join('/')),
      path=>{status.textContent='Reading verified installation files · '+path;},updateOnly);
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
    status.textContent=updateOnly
      ? `ZIP ready · ${(size/2**20).toFixed(0)} MiB. Extract it to the SD root and replace every file. Do not delete the old folder.`
      : `ZIP ready · ${(size/2**30).toFixed(2)} GiB. Extract it to the SD root.`;
  } catch(error) {
    progress.hidden=true;
    status.textContent=error.name==='AbortError'?'Save cancelled.':error.message;
  } finally {
    inputs.forEach(input=>input.disabled=false);
    update();
  }
});
