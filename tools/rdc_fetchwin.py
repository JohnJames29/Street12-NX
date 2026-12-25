# street12-nx (2026-11-29, the deko3d crowd): what a draw's vertex shader reads through the address window (run inside
# qrenderdoc; tools/rdc_run.ps1 sets RDC_IN / RDC_OUT; RDC_EVENTS = "e1,e2,..."). For each event: the vertex stage's
# constant blocks (index, resource, offset, size) and storage buffers (read-write resources), the shared constants'
# window word (v[35].x, the window offset), the fetch slots RDC_SLOTS (fetch indices, default 94,95: their words at 576 +
# 4 * index) and the bound fetch entries (v[66..70]); then the window's bytes at each slot for RDC_RECORDS records of
# RDC_STRIDE bytes (default 4 x 12). The shared constants are found as the vertex block whose size is 1536 or more and
# whose v[66].x is a fetch index (64-95). Writes fetchwin.txt.
import os
import struct
import traceback

import renderdoc as rd

IN = os.environ.get("RDC_IN")
OUT = os.environ.get("RDC_OUT")
EVENTS = [int(e) for e in os.environ.get("RDC_EVENTS", "").split(",") if e.strip()]
SLOTS = [int(s) for s in os.environ.get("RDC_SLOTS", "94,95").split(",") if s.strip()]
RECORDS = int(os.environ.get("RDC_RECORDS", "4"))
STRIDE = int(os.environ.get("RDC_STRIDE", "12"))
log = open(os.path.join(OUT, "fetchwin.txt"), "w")


def say(*parts):
    log.write(" ".join(str(p) for p in parts) + "\n")
    log.flush()


def words(raw):
    return struct.unpack_from("<%dI" % (len(raw) // 4), raw)


try:
    cap = rd.OpenCaptureFile()
    if cap.OpenFile(IN, "", None) != rd.ResultCode.Succeeded:
        raise RuntimeError("open file")
    result = cap.OpenCapture(rd.ReplayOptions(), None)
    status, controller = result if isinstance(result, tuple) else (rd.ResultCode.Succeeded, result)
    for ev in EVENTS:
        controller.SetFrameEvent(ev, True)
        st = controller.GetPipelineState()
        say("event", ev)
        shared = None
        for i, used in enumerate(st.GetConstantBlocks(rd.ShaderStage.Vertex, False)):
            d = used.descriptor
            if d.resource == rd.ResourceId.Null():
                continue
            say("  cb %d resource %d offset %d size %d" % (i, int(d.resource), d.byteOffset, d.byteSize))
            if d.byteSize >= 1536 and shared is None:
                raw = controller.GetBufferData(d.resource, d.byteOffset, 1536)
                w = words(raw)
                if 64 <= w[66 * 4] < 96:
                    shared = w
                    say("    shared constants: this block")
        storage = []
        try:
            rw = st.GetReadWriteResources(rd.ShaderStage.Vertex, False)
        except Exception as e:
            rw = []
            say("  rw ?", e)
        for i, used in enumerate(rw):
            d = used.descriptor
            if d.resource == rd.ResourceId.Null():
                continue
            say("  rw %d resource %d offset %d size %d" % (i, int(d.resource), d.byteOffset, d.byteSize))
            storage.append(d)
        if shared is None:
            say("  no shared constants block found")
            continue
        win_off = shared[35 * 4]
        say("  window offset (v[35].x) %d; fetch data bytes v[35].y %d" % (win_off, shared[35 * 4 + 1]))
        for k in range(5):
            e = shared[(66 + k) * 4:(66 + k) * 4 + 4]
            say("  bound_fetch[%d] = %d %d %d %X" % ((k,) + tuple(e)))
        for s in SLOTS:
            slot = shared[(576 + 4 * s) // 4]
            say("  slot[%d] = %08X (offset %d endian %d)" % (s, slot, slot & ~3, slot & 3))
            for d in storage:
                for r in range(RECORDS):
                    at = d.byteOffset + win_off + (slot & ~3) + r * STRIDE
                    try:
                        raw = controller.GetBufferData(d.resource, at, STRIDE)
                    except Exception as ex:
                        say("    rw resource %d record %d ?" % (int(d.resource), r), ex)
                        continue
                    say("    rw resource %d record %d at %d: %s" % (int(d.resource), r, at,
                                                                   " ".join("%08X" % x for x in words(raw))))
    controller.Shutdown()
    cap.Shutdown()
    say("done")
except Exception:
    say("ERROR", traceback.format_exc())
log.close()
os._exit(0)
