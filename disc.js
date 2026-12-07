import { listXiso } from './vendor/ultimate/xiso.js';

export async function indexDisc(image) {
  let reads = 0;
  let readBytes = 0;
  const files = await listXiso(async (offset, length) => {
    readBytes += length;
    if (++reads > 8192 || readBytes > 64 * 1024 * 1024 || length > 16 * 1024 * 1024 || offset < 0 || offset + length > image.size) {
      throw new Error('Invalid disc directory extent.');
    }
    return new Uint8Array(await image.slice(offset, offset + length).arrayBuffer());
  }, image.size);
  if (!files) throw new Error('This file is not a supported Xbox game disc image.');
  const result = new Map();
  for (const file of files) {
    const path = file.path.toLowerCase();
    if (path.split('/').some(part => !part || part === '.' || part === '..' || /[\\:\x00-\x1f]/.test(part)) || result.has(path)) {
      throw new Error(`Invalid or duplicate disc path: ${file.path}.`);
    }
    result.set(path, image.slice(file.offset, file.offset + file.size));
  }
  return result;
}
