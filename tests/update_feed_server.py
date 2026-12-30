#!/usr/bin/env python3
"""Local test feed for the ValeOS update tests (no internet access).

Serves a GitHub-release-like JSON feed, dummy update assets and their
SHA-256 files on 127.0.0.1. The beta asset is sent slowly in chunks so the
harness can observe progress and cancel it. Usage:
  tests/update_feed_server.py <dir> <port-file>
The chosen port is written to <port-file> once the server is listening.
"""
import hashlib
import json
import os
import subprocess
import sys
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

ROOT = sys.argv[1]
PORT_FILE = sys.argv[2]
REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
os.makedirs(ROOT, exist_ok=True)


def make_asset(name, size, byte):
    data = bytes([byte]) * size
    with open(os.path.join(ROOT, name), "wb") as f:
        f.write(data)
    digest = hashlib.sha256(data).hexdigest()
    with open(os.path.join(ROOT, name + ".sha256"), "w") as f:
        f.write(digest + "  " + name + "\n")
    return len(data), digest


BETA_SIZE, BETA_SHA = make_asset("beta.bin", 512 * 1024, 0x42)
STABLE_SIZE, STABLE_SHA = make_asset("stable.bin", 4096, 0x53)
BAD_SIZE, _ = make_asset("bad.bin", 4096, 0x58)
# Deliberately wrong checksum for the mismatch test.
with open(os.path.join(ROOT, "bad.bin.sha256"), "w") as f:
    f.write("0" * 64 + "  bad.bin\n")

# ---- update package artifacts for the package harness (mode 9) ----
PKG_VERSION = "0.2.0-beta.1"
PKG_TAG = "v" + PKG_VERSION
PKG_TYPES = ["security", "performance", "qol", "driver", "system"]
SYSROOT = os.path.join(ROOT, "sysroot")
BOOTSRC = os.path.join(ROOT, "bootsrc")


def build_test_packages():
    for d in (SYSROOT + "/usr/bin", SYSROOT + "/usr/sbin", SYSROOT + "/usr/lib/valeos",
              SYSROOT + "/usr/share/valeos/performance", BOOTSRC):
        os.makedirs(d, exist_ok=True)
    for b in ("valeos-shell", "valeos-boot", "valeosctl", "valeos-passwd"):
        with open(os.path.join(SYSROOT, "usr/bin", b), "w") as f:
            f.write("old-" + b + "\n")
    with open(os.path.join(SYSROOT, "usr/sbin/valeosd"), "w") as f:
        f.write("old-valeosd\n")
    with open(os.path.join(SYSROOT, "usr/lib/valeos/helper.sh"), "w") as f:
        f.write("old-script\n")
    os.makedirs(os.path.join(SYSROOT, "usr/share/valeos/qol"), exist_ok=True)
    with open(os.path.join(SYSROOT, "usr/share/valeos/qol/tips.txt"), "w") as f:
        f.write("old tips from iso\n")
    with open(os.path.join(SYSROOT, "usr/share/valeos/performance/profile.conf"), "w") as f:
        f.write("old profile\n")
    with open(os.path.join(SYSROOT, "usr/lib/valeos/security-policy.conf"), "w") as f:
        f.write("old policy\n")
    with open(os.path.join(BOOTSRC, "vmlinuz-lts"), "w") as f:
        f.write("old-kernel\n")
    with open(os.path.join(BOOTSRC, "initramfs.img"), "w") as f:
        f.write("old-initramfs\n")
    subprocess.run([
        "bash", os.path.join(REPO, "tools/build-update-packages.sh"),
        ROOT, SYSROOT, BOOTSRC, PKG_VERSION, "0.1.0-beta.14",
    ], check=True, stdout=subprocess.DEVNULL)


build_test_packages()
PKG_ASSETS = []
for t in PKG_TYPES:
    n = "valeos-%s-%s.vpkg" % (PKG_VERSION, t)
    PKG_ASSETS.append((n, os.path.getsize(os.path.join(ROOT, n)), n, t))

PORT = 0


def base_url():
    return "http://127.0.0.1:%d" % PORT


def feed(releases):
    return json.dumps(releases).encode("utf-8")


def release(tag, name, prerelease, published, body, assets, draft=False):
    b = base_url()
    return {
        "tag_name": tag,
        "name": name,
        "prerelease": prerelease,
        "draft": draft,
        "published_at": published,
        "html_url": "https://github.com/Valekuriel/valeos/releases/tag/" + tag,
        "body": body,
        "assets": [
            {"name": n, "size": s, "browser_download_url": b + "/" + u}
            for (n, s, u) in assets
        ],
    }


def main_feed():
    return feed([
        release(
            "v0.2.0-beta.1", "Beta 0.2.0-beta.1", True,
            "2026-12-30T10:00:00Z",
            "Notes beta: test release with a slow asset.\nSecond line.",
            [
                ("valeos-0.2.0-beta.1-rootfs.squashfs", BETA_SIZE, "beta.bin"),
                ("valeos-0.2.0-beta.1-rootfs.squashfs.sha256", 80, "beta.bin.sha256"),
            ],
        ),
        release(
            "v0.1.1", "Stable 0.1.1", False,
            "2026-12-20T10:00:00Z",
            "Stable notes for the channel test.",
            [
                ("valeos-0.1.1.iso", STABLE_SIZE, "stable.bin"),
                ("valeos-0.1.1.iso.sha256", 80, "stable.bin.sha256"),
            ],
        ),
        release(
            "v9.9.9", "Draft 9.9.9", False,
            "2026-12-31T10:00:00Z", "Must be ignored.",
            [("draft.bin", 10, "beta.bin")], draft=True,
        ),
        release(
            "v0.1.0-beta.13", "Old beta", True,
            "2026-12-01T10:00:00Z", "Older than the running version.",
            [("old.bin", 10, "beta.bin")],
        ),
    ])


def bad_feed():
    return feed([
        release(
            "v0.2.0-beta.2", "Beta 0.2.0-beta.2", True,
            "2026-12-31T10:00:00Z", "Checksum mismatch test.",
            [
                ("valeos-0.2.0-beta.2-rootfs.squashfs", BAD_SIZE, "bad.bin"),
                ("valeos-0.2.0-beta.2-rootfs.squashfs.sha256", 80, "bad.bin.sha256"),
            ],
        ),
    ])


def packages_feed(bad=False, bad_sig=False):
    assets = []
    for (n, sz, u, t) in PKG_ASSETS:
        if (bad or bad_sig) and t != "security":
            continue
        url = "/slow/" + u if t == "performance" else "/" + u
        if bad_sig and t == "security":
            url = "/badsig/" + u
        sha_url = "/badpkg.sha256" if (bad and t == "security") else "/" + n + ".sha256"
        assets.append((n, sz, url.lstrip("/")))
        assets.append((n + ".sha256", 80, sha_url.lstrip("/")))
    assets.append(("valeos-%s-amd64.iso" % PKG_VERSION, STABLE_SIZE, "stable.bin"))
    return feed([
        release(
            PKG_TAG, "Packages " + PKG_VERSION, True, "2026-12-30T12:00:00Z",
            "Update packages: security, performance, qol, driver, system.",
            assets,
        ),
    ])


class Handler(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def log_message(self, fmt, *args):
        pass

    def do_GET(self):
        path = self.path.split("?", 1)[0]
        if path == "/releases.json":
            body = main_feed()
            self.send_response(200)
            self.send_header("Content-Type", "application/json")
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)
            return
        if path == "/packages.json":
            body = packages_feed(False)
            self.send_response(200)
            self.send_header("Content-Type", "application/json")
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)
            return
        if path == "/packages-bad.json":
            body = packages_feed(True)
            self.send_response(200)
            self.send_header("Content-Type", "application/json")
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)
            return
        if path == "/packages-badsig.json":
            body = packages_feed(False, True)
            self.send_response(200)
            self.send_header("Content-Type", "application/json")
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)
            return
        if path.startswith("/badsig/"):
            name = path[len("/badsig/"):]
            if "/" in name or name.startswith("."):
                self.send_error(404)
                return
            if name.endswith(".sig"):
                body = b"\x00" * 64
                self.send_response(200)
                self.send_header("Content-Type", "application/octet-stream")
                self.send_header("Content-Length", str(len(body)))
                self.end_headers()
                self.wfile.write(body)
                return
            fp = os.path.join(ROOT, name)
            if not os.path.isfile(fp):
                self.send_error(404)
                return
            with open(fp, "rb") as f:
                body = f.read()
            self.send_response(200)
            self.send_header("Content-Type", "application/octet-stream")
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)
            return
        if path == "/badpkg.sha256":
            body = ("0" * 64 + "  " + "bad.vpkg" + "\n").encode("utf-8")
            self.send_response(200)
            self.send_header("Content-Type", "text/plain")
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)
            return
        if path.startswith("/slow/"):
            name = path[len("/slow/"):]
            if "/" in name or name.startswith("."):
                self.send_error(404)
                return
            fp = os.path.join(ROOT, name)
            if not os.path.isfile(fp):
                self.send_error(404)
                return
            size = os.path.getsize(fp)
            self.send_response(200)
            self.send_header("Content-Type", "application/octet-stream")
            self.send_header("Content-Length", str(size))
            self.end_headers()
            try:
                with open(fp, "rb") as f:
                    while True:
                        chunk = f.read(16)
                        if not chunk:
                            break
                        self.wfile.write(chunk)
                        self.wfile.flush()
                        time.sleep(0.25)
            except (BrokenPipeError, ConnectionResetError):
                pass
            return
        if path == "/bad.json":
            body = bad_feed()
            self.send_response(200)
            self.send_header("Content-Type", "application/json")
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)
            return
        name = path.lstrip("/")
        if "/" in name or name.startswith("."):
            self.send_error(404)
            return
        fp = os.path.join(ROOT, name)
        if not os.path.isfile(fp):
            self.send_error(404)
            return
        size = os.path.getsize(fp)
        self.send_response(200)
        self.send_header("Content-Type", "application/octet-stream")
        self.send_header("Content-Length", str(size))
        self.end_headers()
        try:
            with open(fp, "rb") as f:
                while True:
                    chunk = f.read(16384 if name == "beta.bin" else 65536)
                    if not chunk:
                        break
                    self.wfile.write(chunk)
                    self.wfile.flush()
                    if name == "beta.bin":
                        time.sleep(0.05)
        except (BrokenPipeError, ConnectionResetError):
            pass


def main():
    global PORT
    srv = ThreadingHTTPServer(("127.0.0.1", 0), Handler)
    PORT = srv.server_address[1]
    with open(PORT_FILE + ".tmp", "w") as f:
        f.write(str(PORT) + "\n")
    os.replace(PORT_FILE + ".tmp", PORT_FILE)
    srv.serve_forever()


if __name__ == "__main__":
    main()
