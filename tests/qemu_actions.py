#!/usr/bin/env python3
"""Tiny headless VNC driver for the ValeOS QEMU test. Internal screenshots only."""
import sys, time
from vncdotool import api
from PIL import Image
HOST = "127.0.0.1::5901"
def connect(): return api.connect(HOST)
def click(x, y):
    c = connect(); c.mouseMove(int(x), int(y)); time.sleep(0.2); c.mousePress(1); time.sleep(0.12); c.mouseRelease(1); time.sleep(0.3); c.disconnect()
def capture(path):
    c = connect(); c.captureScreen(path); c.disconnect()
def type_confirm():
    keys = "ABCDEFGHIJKLMNOPQRSTUVWXYZ<-CLR"
    for ch in "LOESCHEN":
        i = keys.index(ch); col = i % 14; row = i // 14
        click(32 + col * 64 + 29, 494 + row * 46 + 20); time.sleep(0.25)
def is_amber(path):
    im = Image.open(path).convert("RGB"); w, h = im.size
    r, g, b = im.getpixel((int(w * 0.10), h - 76))
    return r > 180 and 120 < g < 210 and b < 110
def wait_result(path, timeout=600):
    t0 = time.time(); last = 0
    while time.time() - t0 < timeout:
        capture(path)
        if is_amber(path): print("result: success screen (amber button found)"); return 0
        if time.time() - last > 20: print("waiting for install result, %.0fs" % (time.time() - t0)); sys.stdout.flush(); last = time.time()
        time.sleep(8)
    print("result: timeout"); return 1
if __name__ == "__main__":
    cmd = sys.argv[1]
    if cmd == "click": click(sys.argv[2], sys.argv[3])
    elif cmd == "capture": capture(sys.argv[2])
    elif cmd == "type_confirm": type_confirm()
    elif cmd == "wait_result": sys.exit(wait_result(sys.argv[2]))
    else: sys.exit(2)
