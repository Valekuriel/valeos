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

def send_events(events, device=True):
    # The tablet is bound to the vga0 console, so abs and button events go to it.
    q = QMP()
    args = {"events": events}
    if device: args["device"] = DEVICE
    try: q.cmd("input-send-event", args)
    finally: q.close()

def send_pos(x, y):
    sx = max(0, min(32767, int(round(float(x) * 32767 / W))))
    sy = max(0, min(32767, int(round(float(y) * 32767 / H))))
    send_events([
        {"type": "abs", "data": {"axis": "x", "value": sx}},
        {"type": "abs", "data": {"axis": "y", "value": sy}},
    ])

def click(x, y):
    # Move first, wait until the guest has consumed the absolute position, then press and release.
    send_pos(x, y)
    time.sleep(0.3)
    send_events([{"type": "btn", "data": {"down": True, "button": "left"}}])
    time.sleep(0.15)
    send_events([{"type": "btn", "data": {"down": False, "button": "left"}}])
    time.sleep(0.35)

def drag(x1, y1, x2, y2, steps=10):
    send_pos(x1, y1)
    time.sleep(0.3)
    send_events([{"type": "btn", "data": {"down": True, "button": "left"}}])
    time.sleep(0.15)
    for i in range(1, steps + 1):
        send_pos(x1 + (x2 - x1) * i / steps, y1 + (y2 - y1) * i / steps)
        time.sleep(0.08)
    # Hold still before the release so the list has no scroll momentum.
    time.sleep(0.45)
    send_events([{"type": "btn", "data": {"down": False, "button": "left"}}])
    time.sleep(0.45)

QCODES = {" ": "spc", "-": "minus", ".": "dot", "_": "minus", "/": "slash", ",": "comma",
          "(": "9", ")": "0",
          "ä": "apostrophe", "ö": "semicolon", "ü": "bracket_left", "ß": "backslash"}
def qcode(ch):
    if ch in QCODES: return QCODES[ch]
    return ch.lower()

def type_text(text):
    # Key events go to the keyboard; no device binding is needed. Reuse one
    # QMP connection so QEMU does not time out on rapid reconnects.
    q = QMP()
    try:
        for ch in text:
            shift = ch.isupper() or ch in "_()"
            code = qcode(ch.lower() if ch.isupper() else ch)
            events = []
            if shift: events.append({"type": "key", "data": {"down": True, "key": {"type": "qcode", "data": "shift"}}})
            events += [
                {"type": "key", "data": {"down": True, "key": {"type": "qcode", "data": code}}},
                {"type": "key", "data": {"down": False, "key": {"type": "qcode", "data": code}}},
            ]
            if shift: events.append({"type": "key", "data": {"down": False, "key": {"type": "qcode", "data": "shift"}}})
            q.cmd("input-send-event", {"events": events})
            time.sleep(0.22)
    finally:
        q.close()
    time.sleep(0.3)

def key_event(qcode_name, down):
    send_events([{"type": "key", "data": {"down": down, "key": {"type": "qcode", "data": qcode_name}}}], device=False)

def press_key(qcode_name, hold=0.08):
    key_event(qcode_name, True)
    time.sleep(hold)
    key_event(qcode_name, False)
    time.sleep(0.25)

def combo(mods, code):
    # Hold modifiers, press the key, release in reverse order.
    for m in mods:
        key_event(m, True)
        time.sleep(0.08)
    key_event(code, True)
    time.sleep(0.08)
    key_event(code, False)
    time.sleep(0.08)
    for m in reversed(mods):
        key_event(m, False)
        time.sleep(0.08)
    time.sleep(0.25)

def dblclick(x, y):
    # Two clicks within UI_DOUBLE_CLICK_MS (600 ms): move once, then two short taps.
    send_pos(x, y)
    time.sleep(0.3)
    for _ in range(2):
        send_events([{"type": "btn", "data": {"down": True, "button": "left"}}])
        time.sleep(0.06)
        send_events([{"type": "btn", "data": {"down": False, "button": "left"}}])
        time.sleep(0.12)
    time.sleep(0.45)

def right_click(x, y):
    send_pos(x, y)
    time.sleep(0.3)
    send_events([{"type": "btn", "data": {"down": True, "button": "right"}}])
    time.sleep(0.15)
    send_events([{"type": "btn", "data": {"down": False, "button": "right"}}])
    time.sleep(0.35)

def capture(path):
    ppm = path + ".ppm"
    if os.path.exists(ppm): os.unlink(ppm)
    q = QMP()
    try:
        args = {"filename": os.path.abspath(ppm)}
        if DEVICE: args["device"] = DEVICE
        q.cmd("screendump", args)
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
    # Cursor-only movement changes about 220 pixels; require a real UI change.
    return sum(1 for v in d.getdata() if v) > 800

def type_confirm():
    # On-screen keyboard: 14 columns, 2 rows. The window content starts at
    # screen (64, 114); keys sit at local y=408/452 (h=38), center y=541/585.
    keys = "ABCDEFGHIJKLMNOPQRSTUVWXYZ<-CLR"
    for ch in "LOESCHEN":
        i = keys.index(ch); col = i % 14; row = i // 14
        click(115 + col * 60, 541 + row * 44); time.sleep(0.2)

def region_changed(a, b, x0, y0, x1, y1, min_px):
    # Count differing pixels inside a region; exit code 0 when more than min_px differ.
    ia = Image.open(a).convert("RGB").crop((x0, y0, x1, y1))
    ib = Image.open(b).convert("RGB").crop((x0, y0, x1, y1))
    if ia.size != ib.size: return True
    d = ImageChops.difference(ia, ib).convert("L").point(lambda v: 255 if v > 8 else 0)
    return sum(1 for v in d.getdata() if v) > min_px

def is_amber(path):
    # Amber "Neu starten" button on the install result page (window bottom left).
    im = Image.open(path).convert("RGB")
    for y in range(628, 666, 6):
        for x in range(96, 322, 10):
            r, g, b = im.getpixel((x, y))
            if r > 180 and 120 < g < 210 and b < 110:
                return True
    return False

def wait_result(path, timeout=240):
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
    elif cmd == "drag": drag(int(sys.argv[2]), int(sys.argv[3]), int(sys.argv[4]), int(sys.argv[5]))
    elif cmd == "type": type_text(sys.argv[2])
    elif cmd == "key": press_key(sys.argv[2])
    elif cmd == "combo": combo(sys.argv[2].split(","), sys.argv[3])
    elif cmd == "rightclick": right_click(int(sys.argv[2]), int(sys.argv[3]))
    elif cmd == "dblclick": dblclick(int(sys.argv[2]), int(sys.argv[3]))
    elif cmd == "move": send_pos(int(sys.argv[2]), int(sys.argv[3])); time.sleep(0.4)
    elif cmd == "keydown": key_event(sys.argv[2], True); time.sleep(0.25)
    elif cmd == "keyup": key_event(sys.argv[2], False); time.sleep(0.45)
    elif cmd == "capture": capture(sys.argv[2])
    elif cmd == "reset":
        q = QMP()
        try: q.cmd("system_reset")
        finally: q.close()
    elif cmd == "type_confirm": type_confirm()
    elif cmd == "wait_result": sys.exit(wait_result(sys.argv[2]))
    elif cmd == "changed": sys.exit(0 if changed(sys.argv[2], sys.argv[3]) else 1)
    elif cmd == "region_changed": sys.exit(0 if region_changed(sys.argv[2], sys.argv[3], *[int(v) for v in sys.argv[4:9]]) else 1)
    else: sys.exit(2)
