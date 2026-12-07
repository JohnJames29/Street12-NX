import { prepare } from './core.js';

export async function prepareStandalone(game, manifest, entries, fetchFile, report=()=>{}) {
  const plan = await prepare(game,new Map(),{ ...manifest, release: [] });
  if (!entries.length) throw new Error('The private installation bundle is missing.');
  if(entries.some(({path})=>/\/deko3d_(glsl|shaders)\.bin$/i.test(path))) {
    throw new Error('The browser-only bundle must exclude pre-generated shaders.');
  }
  const payload = [];
  for (const entry of entries) {
    report(entry.path);
    const response = await fetchFile(entry.path);
    if (!response.ok) throw new Error(`Missing installer payload: ${entry.path}.`);
    if (Number(response.headers.get('content-length')) !== entry.size) {
      throw new Error(`Wrong length for installer payload: ${entry.path}.`);
    }
    const file = await response.blob();
    if (file.size !== entry.size) throw new Error(`Truncated installer payload: ${entry.path}.`);
    payload.push({...entry,file});
  }
  return { ...plan, files: [...payload,...plan.files] };
}
