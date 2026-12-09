// A compiler slot owns a single non-reentrant WASM compiler.
export class CompilerFailure extends Error {}

export function shaderWorkerCount(requested, cpu, memory) {
  if (requested !== undefined) {
    if (!Number.isInteger(requested) || requested < 1 || requested > 4) throw Error('Use 1 to 4 compiler workers.');
    return requested;
  }
  const affordable = memory ? Math.floor(memory / 2) - 1 : 2;
  return Math.max(1, Math.min(4, (cpu || 2) - 1, affordable));
}

function compilerSlot(create, output, warn, timeout) {
  let worker, ready, pending, error, sequence = 0, queue = Promise.resolve();
  function fail(reason) {
    error ??= new CompilerFailure(reason);
    pending?.finish(error);
  }
  function receive(id) {
    if (error) return Promise.reject(error);
    return new Promise((resolve, reject) => {
      const timer = setTimeout(() => fail('Compiler worker timed out'), timeout);
      pending = { id, finish(failure, value) {
        clearTimeout(timer);
        pending = undefined;
        failure ? reject(failure) : resolve(value);
      } };
    });
  }
  function start() {
    error = undefined;
    worker = create();
    worker.onerror = event => {
      event.preventDefault?.();
      fail(event.message || 'Compiler worker failed');
    };
    worker.onmessageerror = () => fail('Compiler worker returned unreadable data');
    worker.onmessage = ({data}) => {
      if (!pending) return;
      if (data?.ready && pending.id === undefined) pending.finish();
      else if (data?.id === pending.id && pending.id !== undefined) {
        if (data.error) fail(data.error);
        else if (!(data[output] instanceof Uint8Array)) fail('Compiler returned invalid output');
        else pending.finish(null, data[output]);
      }
    };
    ready = receive();
  }
  function close() {
    if (!worker) return;
    worker.onmessage = worker.onerror = worker.onmessageerror = null;
    worker.terminate();
    worker = undefined;
    pending?.finish(new CompilerFailure('Compiler worker closed'));
  }
  async function attemptJob(job, label) {
    for (let attempt = 0; attempt < 2; attempt++) {
      try {
        if (!worker) start();
        await ready;
        if (!job) return;
        const id = sequence++;
        const result = receive(id);
        try { worker.postMessage({id, ...job}); }
        catch (cause) { fail(cause.message); }
        return await result;
      } catch (cause) {
        close();
        if (attempt) throw new CompilerFailure(label + ': ' + cause.message, {cause});
        warn(label + ': retrying in a fresh worker after ' + cause.message);
      }
    }
  }
  return {close, run(job,label) {
    const task = queue.then(() => attemptJob(job,label));
    queue = task.catch(() => {});
    return task;
  }};
}

export async function withShaderPool({name, count, create, output, report, warn, timeout=180_000}, work) {
  for (;;) {
    report(`${name} compiler workers: ${count}`);
    const slots = Array.from({length:count}, () => compilerSlot(create, output, warn, timeout));
    let cursor = 0;
    try {
      const startup = await Promise.allSettled(slots.map(slot => slot.run(null, name + ' startup')));
      const failed = startup.find(result => result.status === 'rejected');
      if (failed) throw failed.reason;
      return await work((job,label) => slots[cursor++ % count].run(job,label), count);
    } catch (error) {
      if (!(error instanceof CompilerFailure) || count === 1) throw error;
      warn(`${name} parallel compilation failed. Retrying the stage with one worker: ${error.message}`);
      count = 1;
    } finally {
      slots.forEach(slot => slot.close());
    }
  }
}
