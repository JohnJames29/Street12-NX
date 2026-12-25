import { prepare, verifiedChunks } from './core.js';

// The only disc files the shaders are made from.
const shaderSources = ['default.xex', 'data0.big'];

// An update can read the GameData folder of an existing installation, also from a folder above it.
export function findGameData(files) {
  if (files.has('default.xex')) return files;
  const found = [...files.keys()].filter(path => /(^|\/)gamedata\/default\.xex$/.test(path));
  if (found.length !== 1) throw new Error('Select the GameData folder of your installation, or your original game.');
  const base = found[0].slice(0, -'default.xex'.length);
  return new Map([...files].filter(([path]) => path.startsWith(base)).map(([path, file]) => [path.slice(base.length), file]));
}

export async function prepareStandalone(game, manifest, entries, fetchFile, report=()=>{}, update=false) {
  const wanted = update ? manifest.game.filter(({path})=>shaderSources.includes(path)) : manifest.game;
  const plan = await prepare(game,new Map(),{ ...manifest, game: wanted, release: [] });
  if (update) {
    for (const file of plan.files) for await (const _ of verifiedChunks(file,()=>{}));
    plan.files = [];
  }
  if (!entries.length) throw new Error('The private installation bundle is missing.');
  if(entries.some(({path})=>/\/deko3d_(glsl|shaders)\.bin$/i.test(path))) {
    throw new Error('The browser-only bundle must exclude pre-generated shaders.');
  }
  const payload = [];
  for (const entry of entries) {
    report(entry.path);
    const response = await fetchFile(entry.path);
    if (!response.ok) throw new Error(`Missing installer payload: ${entry.path}.`);
    const file = await response.blob();
    if (file.size !== entry.size) throw new Error(`Truncated installer payload: ${entry.path}.`);
    payload.push({...entry,file});
  }
  return { ...plan, files: [...payload,...plan.files] };
}
