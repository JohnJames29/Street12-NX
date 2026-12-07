import { ZipWriter, zipSize } from './vendor/ultimate/zip.js';

export const root = 'switch/street12-nx/';
export const blockSize = 4 * 1024 * 1024;
const encoder = new TextEncoder();

export async function readIdentity(file) {
  const read = async (offset, length) => {
    if (offset + length > file.size) throw new Error('Truncated XEX header.');
    return new DataView(await file.slice(offset, offset + length).arrayBuffer());
  };
  const header = await read(0, 24);
  if (header.getUint32(0) !== 0x58455832) throw new Error('default.xex must be an Xbox 360 XEX2 file.');
  const count = header.getUint32(20);
  if (count > 256) throw new Error('Invalid XEX optional-header count.');
  const options = await read(24, count * 8);
  let offset;
  for (let i = 0; i < count; i++) {
    if (options.getUint32(i * 8) !== 0x40006) continue;
    if (offset !== undefined) throw new Error('Duplicate XEX execution-info header.');
    offset = options.getUint32(i * 8 + 4);
  }
  if (offset === undefined || offset < 24 + count * 8) throw new Error('Missing or invalid XEX execution info.');
  const data = await read(offset, 24);
  const hex = (index) => data.getUint32(index).toString(16).toUpperCase().padStart(8, '0');
  return { mediaId: hex(0), version: data.getUint32(4), baseVersion: data.getUint32(8), titleId: hex(12) };
}

export function indexSelection(files) {
  const index = new Map();
  for (const file of files) {
    const path = file.webkitRelativePath.split('/');
    if (path.some(part => !part || part === '.' || part === '..' || /[\\:]/.test(part))) {
      throw new Error('The selected folder contains an invalid path.');
    }
    const start = 1;
    if (!start || start >= path.length) continue;
    const key = path.slice(start).join('/').toLowerCase();
    if (index.has(key)) throw new Error('The selection includes duplicate paths. Select a single folder.');
    index.set(key, file);
  }
  return index;
}

function manifestEntries(index, manifest, label) {
  return manifest.map(entry => {
    const file = index.get(entry.path.toLowerCase());
    if (!file) throw new Error(`${label} is missing ${entry.path}.`);
    if (file.size !== entry.size) throw new Error(`${entry.path} has the wrong size for this release.`);
    return { ...entry, file };
  });
}

export async function prepare(game, release, manifest) {
  if ([...game.keys()].some(path => path.endsWith('.xexp') || path === 'titleupdate' || path.startsWith('titleupdate/'))) {
    throw new Error('This release requires the original disc without title updates.');
  }
  const launcher = game.get('default.xex');
  if (!launcher) throw new Error('Select the extracted disc folder containing default.xex.');
  const identity = await readIdentity(launcher);
  if (identity.titleId !== '4541097B' || identity.mediaId !== '78AA9072' ||
      identity.version !== 3 || identity.baseVersion !== 3) {
    throw new Error(`Unsupported disc: title ${identity.titleId}, media ${identity.mediaId}, version ${identity.version}, base ${identity.baseVersion}.`);
  }
  return {
    identity,
    files: [
      ...manifestEntries(release, manifest.release, 'The extracted Switch release'),
      ...manifestEntries(game, manifest.game, 'The game folder').map(entry => ({ ...entry, path: root + 'GameData/' + entry.path })),
    ],
  };
}

async function digest(bytes) {
  return new Uint8Array(await crypto.subtle.digest('SHA-256', bytes));
}
function hex(bytes) {
  return Array.from(bytes, n => n.toString(16).padStart(2, '0')).join('');
}

export async function* verifiedChunks({ file, path, fingerprint }, advance) {
  const hashes = new Uint8Array(Math.ceil(file.size / blockSize) * 32);
  for (let offset = 0; offset < file.size; offset += blockSize) {
    const bytes = new Uint8Array(await file.slice(offset, offset + blockSize).arrayBuffer());
    hashes.set(await digest(bytes), offset / blockSize * 32);
    advance(bytes.length, path);
    yield bytes;
  }
  if (hex(await digest(hashes)) !== fingerprint) {
    throw new Error(`Data verification failed for ${path}. Use an unmodified copy of the verified revision.`);
  }
}

export async function writePackage(sink, plan, instructions, progress = () => {}) {
  const text = encoder.encode(instructions);
  const entries = [
    { path: 'INSTALL.txt', size: text.length },
    ...plan.files.map(entry => ({ path: entry.path, size: entry.size })),
  ];
  const total = zipSize(entries);
  const zip = new ZipWriter(sink);
  let done = 0;
  const advance = (bytes, path) => {
    done += bytes;
    progress({ done, total, path });
  };
  try {
    await zip.addBytes(entries[0].path, text);
    for (const file of plan.files) await zip.addFile(file.path, file.size, verifiedChunks(file, advance));
    const size = await zip.finish();
    if (size !== total) throw new Error('Unexpected ZIP size.');
    return size;
  } catch (error) {
    await sink.abort(error).catch(() => {});
    throw error;
  }
}
