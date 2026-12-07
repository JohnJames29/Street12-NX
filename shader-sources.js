// FIFA Street's version 2 chunkzip wrapper around the two shader archives.
export async function decodeChunkZip(bytes) {
  const view = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
  if (bytes.length < 48 || new TextDecoder().decode(bytes.subarray(0, 8)) !== 'chunkzip' || view.getUint32(8) !== 2) {
    throw new Error('Not a supported chunkzip v2 archive.');
  }
  const size = view.getUint32(12);
  const stride = view.getUint32(16);
  const count = view.getUint32(20);
  const alignment = view.getUint32(24);
  if (size > 32 * 1024 * 1024 || !size || stride !== 0x28000 || count !== Math.ceil(size / stride) || alignment !== 16) {
    throw new Error('Invalid chunkzip archive dimensions.');
  }
  const output = new Uint8Array(size);
  let at = 40;
  for (let i = 0; i < count; i++) {
    if (at + 8 > bytes.length) throw new Error('Truncated chunkzip block header.');
    const length = view.getUint32(at);
    const kind = view.getUint32(at + 4);
    const start = at + 8;
    if (!length || start + length > bytes.length || kind > 1) throw new Error('Invalid chunkzip block.');
    const stored = bytes.subarray(start, start + length);
    const expected = Math.min(stride, size - i * stride);
    if (kind === 0) {
      if (stored.length !== expected) throw new Error('Wrong raw chunkzip block length.');
      output.set(stored, i * stride);
    } else {
      const reader = new Blob([stored]).stream().pipeThrough(new DecompressionStream('deflate-raw')).getReader();
      let written = 0;
      try {
        for (;;) {
          const {value, done} = await reader.read();
          if (done) break;
          if (written + value.length > expected) throw new Error('Oversized chunkzip block.');
          output.set(value, i * stride + written);
          written += value.length;
        }
      } finally {
        await reader.cancel().catch(() => {});
      }
      if (written !== expected) throw new Error('Wrong decompressed chunkzip block length.');
    }
    at = Math.ceil((start + length + 8) / alignment) * alignment - 8;
  }
  return output;
}

export const sha256 = async bytes => Array.from(new Uint8Array(await crypto.subtle.digest('SHA-256', bytes)),
  value => value.toString(16).padStart(2, '0')).join('');

export async function extractShaders(files, manifest, decodeImage, report = () => {}) {
  if (manifest.expected !== manifest.found || manifest.missing.length) throw new Error('Incomplete shader manifest.');
  const containers = new Map();
  const images = new Map();
  for (const record of manifest.records) {
    const file = files.get(record.file.toLowerCase());
    if (!file) throw new Error(`Missing shader source: ${record.file}.`);
    let bytes;
    if (record.module === 'decoded-xex') {
      if (!images.has(record.file)) images.set(record.file, await decodeImage(file));
      const image = images.get(record.file);
      bytes = image.subarray(record.offset, record.offset + record.stored);
    } else {
      bytes = new Uint8Array(await file.slice(record.offset, record.offset + record.stored).arrayBuffer());
      if (record.codec === 'chunkzip') bytes = await decodeChunkZip(bytes);
      else if (record.codec !== 'raw') throw new Error(`Unsupported shader codec ${record.codec}.`);
    }
    if (bytes.length !== record.size) throw new Error(`Invalid shader source length: ${record.file}.`);
    for (const container of record.containers) {
      const data = bytes.slice(container.at, container.at + container.length);
      if (data.length !== container.length || await sha256(data) !== container.sha256) {
        throw new Error(`Shader source fingerprint differs for ${container.name}.`);
      }
      if (containers.has(container.name)) throw new Error(`Duplicate shader ${container.name}.`);
      containers.set(container.name, data);
    }
    report(containers.size, manifest.expected);
  }
  if (containers.size !== manifest.expected) throw new Error('Required shaders are missing.');
  return containers;
}

export function validateGlslPackage(bytes, expectedNames) {
  const view = new DataView(bytes.buffer,bytes.byteOffset,bytes.byteLength);
  if (bytes.length < 32 || view.getUint32(0,false) !== 0x42444b47 || view.getUint32(4,true) !== 2) {
    throw new Error('Unexpected installed GLSL package format.');
  }
  const expected = new Set(expectedNames);
  const count = view.getUint32(8,true);
  const table = view.getUint32(16,true);
  const data = view.getUint32(20,true);
  const info = view.getUint32(24,true);
  const tag = new TextDecoder().decode(bytes.subarray(info,info+16)).replace(/\0+$/, '');
  if (count !== expected.size || tag !== 'renut7-bnxglsl1' || table < 32 ||
      table + 56 * count > info || data < info + 24 + 96 * count || data > bytes.length) {
    throw new Error('Installed GLSL package table does not match the Street12 manifest.');
  }
  for (let index = 0; index < count; index++) {
    const at = table + index * 56;
    const hash = view.getBigUint64(at,true).toString(16).padStart(16,'0');
    const start = view.getUint32(at+8,true);
    const size = view.getUint32(at+12,true);
    const stage = view.getUint32(at+20,true);
    if ((stage !== 0 && stage !== 4) || !size || data+start+size > bytes.length ||
        !expected.delete((stage === 4 ? 'ps_' : 'vs_')+hash)) throw new Error('Unexpected shader entry in GLSL package.');
  }
}
