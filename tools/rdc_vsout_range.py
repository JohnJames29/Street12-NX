# street12-nx (2026-11-28): the range (minimum, maximum) of every output word of chosen draws' vertex stage over all
# their vertices (run inside qrenderdoc, like tools/rdc_gsout_attrs.py): to see whether an attribute spans what it
# should (a texture coordinate covering its atlas cell, a colour varying over the model) or sits on one value.
#   RDC_IN = capture, RDC_OUT = folder for vsout_range.txt, RDC_EVENTS = "e1,...", RDC_WORDS = floats a vertex
#   (default 24), RDC_STAGE = "vs" (default) or "gs".
import os
import struct
import traceback

import renderdoc as rd

IN = os.environ.get("RDC_IN")
OUT = os.environ.get("RDC_OUT")
EVENTS = [int(e) for e in os.environ.get("RDC_EVENTS", "").split(",") if e.strip()]
WORDS = int(os.environ.get("RDC_WORDS", "24"))
STAGE = rd.MeshDataStage.GSOut if os.environ.get("RDC_STAGE", "vs") == "gs" else rd.MeshDataStage.VSOut
log = open(os.path.join(OUT, "vsout_range.txt"), "w")


def say(*parts):
    log.write(" ".join(str(p) for p in parts) + "\n")
    log.flush()


try:
    cap = rd.OpenCaptureFile()
    if cap.OpenFile(IN, "", None) != rd.ResultCode.Succeeded:
        raise RuntimeError("open file")
    result = cap.OpenCapture(rd.ReplayOptions(), None)
    status, controller = result if isinstance(result, tuple) else (rd.ResultCode.Succeeded, result)
    for ev in EVENTS:
        controller.SetFrameEvent(ev, True)
        mesh = controller.GetPostVSData(0, 0, STAGE)
        if mesh.vertexResourceId == rd.ResourceId.Null():
            say("event", ev, "no data")
            continue
        data = controller.GetBufferData(mesh.vertexResourceId, mesh.vertexByteOffset, 0)
        stride = mesh.vertexByteStride
        words = min(WORDS, stride // 4)
        count = len(data) // stride if stride else 0
        lo = [float("inf")] * words
        hi = [float("-inf")] * words
        for v in range(count):
            vals = struct.unpack_from("%df" % words, data, v * stride)
            for i, x in enumerate(vals):
                if x == x:  # not NaN
                    lo[i] = min(lo[i], x)
                    hi[i] = max(hi[i], x)
        say("event", ev, "stride", stride, "vertices", count)
        for g in range(0, words, 4):
            say("  vec%d:" % (g // 4), " ".join("%.4g..%.4g" % (lo[i], hi[i]) for i in range(g, min(g + 4, words))))
    controller.Shutdown()
    cap.Shutdown()
    say("done")
except Exception:
    say("ERROR", traceback.format_exc())
finally:
    log.close()
    os._exit(0)
