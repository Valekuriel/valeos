#!/usr/bin/env python3
"""Static package feed for the QEMU update test.

Serves one GitHub-release-like JSON feed and the .vpkg/.sha256 files from a
directory. The guest reaches the host under QEMU user networking at 10.0.2.2.

Usage: tests/qemu_update_feed.py <pkgdir> <version> <port-file> [public-host] [port]
All URLs in the feed use http://<public-host>:<port>/...
"""
import json
import os
import sys
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

PKGDIR = sys.argv[1]
VERSION = sys.argv[2]
PORT_FILE = sys.argv[3]
HOST = sys.argv[4] if len(sys.argv) > 4 else "10.0.2.2"
BIND_PORT = int(sys.argv[5]) if len(sys.argv) > 5 else 0
TAG = "v" + VERSION
TYPES = ["security", "performance", "qol", "driver", "system"]
PORT = 0


def base_url():
    return "http://%s:%d" % (HOST, PORT)


def packages_feed():
    assets = []
    for t in TYPES:
        name = "valeos-%s-%s.vpkg" % (VERSION, t)
        fp = os.path.join(PKGDIR, name)
        assets.append({"name": name, "size": os.path.getsize(fp),
                       "browser_download_url": base_url() + "/" + name})
        assets.append({"name": name + ".sha256", "size": os.path.getsize(fp + ".sha256"),
                       "browser_download_url": base_url() + "/" + name + ".sha256"})
    release = {
        "tag_name": TAG,
        "name": "Test " + VERSION,
        "prerelease": True,
        "draft": False,
        "published_at": "2026-12-30T12:00:00Z",
        "html_url": "https://github.com/Valekuriel/valeos/releases/tag/" + TAG,
        "body": "",
        "assets": assets,
    }
    return json.dumps([release]).encode("utf-8")


class Handler(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def log_message(self, fmt, *args):
        pass

    def do_GET(self):
        path = self.path.split("?", 1)[0]
        if path == "/packages.json":
            body = packages_feed()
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
        fp = os.path.join(PKGDIR, name)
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
                    chunk = f.read(65536)
                    if not chunk:
                        break
                    self.wfile.write(chunk)
                    self.wfile.flush()
        except (BrokenPipeError, ConnectionResetError):
            pass


def main():
    global PORT
    srv = ThreadingHTTPServer(("0.0.0.0", BIND_PORT), Handler)
    PORT = srv.server_address[1]
    with open(PORT_FILE + ".tmp", "w") as f:
        f.write(str(PORT) + "\n")
    os.replace(PORT_FILE + ".tmp", PORT_FILE)
    srv.serve_forever()


if __name__ == "__main__":
    main()
