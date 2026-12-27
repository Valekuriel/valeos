#!/usr/bin/env python3
"""Headless QEMU driver over the QMP unix socket. No window, no VNC."""
import json, os, socket, sys, time
from PIL import Image, ImageChops

SOCK = os.environ.get("VALEOS_QMP", "/tmp/valeos-qmp.sock")
SCREEN = os.environ.get("VALEOS_SCREEN", "1280x800")
DEVICE = os.environ.get("VALEOS_QMP_DEVICE", "vga0")
W, H = [int(v) for v in SCREEN.split("x")]

class QMP:
    def __init__(self):
        self.s = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        self.s.settimeout(20); self.s.connect(SOCK); self.f = self.s.makefile("rwb", buffering=0)
        self._read()
        self.cmd("qmp_capabilities")
    def _read(self):
        while True:
            line = self.f.readline()
            if not line: raise RuntimeError("QMP closed")
            msg = json.loads(line)
            if "event" in msg: continue
            return msg
    def cmd(self, execute, arguments=None):
        req = {"execute": execute}
        if arguments is not None: req["arguments"] = arguments
        self.f.write((json.dumps(req) + "\n").encode())
        r = self._read()
        if "error" in r: raise RuntimeError("QMP %s: %s" % (execute, r["error"]))
        return r.get("return")
    def close(self):
        try: self.s.close()
        except Exception: pass

def send_events(events):
    # The tablet is bound to the vga0 console, so both abs and button events go to it.
    q = QMP()
    try: q.cmd("input-send-event", {"device": DEVICE, "events": events})
    finally: q.close()

def click(x, y):
    sx = max(0, min(32767, int(round(float(x) * 32767 / W))))
    sy = max(0, min(32767, int(round(float(y) * 32767 / H))))
    # Move first, wait until the guest has consumed the absolute position, then press and release.
    send_events([
        {"type": "abs", "data": {"axis": "x", "value": sx}},
        {"type": "abs", "data": {"axis": "y", "value": sy}},
    ])
    time.sleep(0.3)
    send_events([{"type": "btn", "data": {"down": True, "button": "left"}}])
    time.sleep(0.15)
    send_events([{"type": "btn", "data": {"down": False, "button": "left"}}])
    time.sleep(0.35)

def capture(path):
    ppm = path + ".ppm"
    if os.path.exists(ppm): os.unlink(ppm)
    q = QMP()
    try: q.cmd("screendump", {"filename": os.path.abspath(ppm)})
    finally: q.close()
    for _ in range(50):
        if os.path.exists(ppm) and os.path.getsize(ppm) > 0: break
        time.sleep(0.1)
    Image.open(ppm).save(path)
    try: os.unlink(ppm)
    except OSError: pass

def changed(a, b):
    ia = Image.open(a).convert("RGB"); ib = Image.open(b).convert("RGB")
    if ia.size != ib.size: return True
    d = ImageChops.difference(ia, ib).convert("L").point(lambda v: 255 if v > 8 else 0)
    return sum(1 for v in d.getdata() if v) > 200

def type_confirm():
    keys = "ABCDEFGHIJKLMNOPQRSTUVWXYZ<-CLR"
    for ch in "LOESCHEN":
        i = keys.index(ch); col = i % 14; row = i // 14
        click(32 + col * 64 + 29, 494 + row * 46 + 20); time.sleep(0.2)

def is_amber(path):
    im = Image.open(path).convert("RGB"); w, h = im.size
    for pt in ((40, h - 90), (300, h - 60), (int(w * 0.10), h - 90)):
        r, g, b = im.getpixel(pt)
        if r > 180 and 120 < g < 210 and b < 110:
            return True
    return False

def wait_result(path, timeout=420):
    t0 = time.time(); last = 0
    while time.time() - t0 < timeout:
        capture(path)
        if is_amber(path):
            print("result: success screen (amber button found)"); return 0
        if time.time() - last > 20:
            print("waiting for install result, %.0fs" % (time.time() - t0)); sys.stdout.flush(); last = time.time()
        time.sleep(8)
    print("result: timeout"); return 1

if __name__ == "__main__":
    cmd = sys.argv[1]
    if cmd == "click": click(int(sys.argv[2]), int(sys.argv[3]))
    elif cmd == "capture": capture(sys.argv[2])
    elif cmd == "type_confirm": type_confirm()
    elif cmd == "wait_result": sys.exit(wait_result(sys.argv[2]))
    elif cmd == "changed": sys.exit(0 if changed(sys.argv[2], sys.argv[3]) else 1)
    else: sys.exit(2)
