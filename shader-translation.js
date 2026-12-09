// Keep at most one HLSL job in flight per compiler worker.
export async function translateShaders(containers, translator, common, parseNumbers, compile, parallel, progress) {
  const fs = translator.FS;
  fs.mkdir('/in');
  fs.writeFile('/shader_common.h', common);
  let index = 0;
  for (const bytes of containers.values()) fs.writeFile('/in/' + index++ + '.bin', bytes);
  const rc = translator.callMain(['/in','/out','/shader_common.h']);
  if (rc !== undefined && rc !== 0) throw Error('Shader translator failed: ' + rc);
  const names = fs.readdir('/out')
    .filter(file => /^(?:vs|ps)_[a-f0-9]{16}\.hlsl$/i.test(file))
    .map(file => file.slice(0,-5)).sort();
  if (names.length !== containers.size ||
      names.some(name => !containers.has(name.toLowerCase()))) throw Error('Required translated shader identities differ.');
  for (let i = 0; i < index; i++) fs.unlink('/in/' + i + '.bin');
  fs.unlink('/shader_common.h');
  const results = [];
  let next = 0, stopped = false;
  async function consume() {
    while (!stopped && next < names.length) {
      const name = names[next++];
      const hlsl = fs.readFile('/out/' + name + '.hlsl', {encoding:'utf8'});
      const numbers = parseNumbers(fs.readFile('/out/' + name + '.txt', {encoding:'utf8'}));
      fs.unlink('/out/' + name + '.hlsl');
      fs.unlink('/out/' + name + '.txt');
      const glsl = await compile({name,hlsl},name);
      results.push({name,glsl,numbers});
      progress(results.length,names.length);
    }
  }
  const tasks = Array.from({length:parallel}, () => consume().catch(error => {
    stopped = true;
    throw error;
  }));
  const failed = (await Promise.allSettled(tasks)).find(result => result.status === 'rejected');
  if (failed) throw failed.reason;
  return results.sort((a,b) => a.name < b.name ? -1 : 1);
}
