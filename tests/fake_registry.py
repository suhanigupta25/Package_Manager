"""A tiny fake npm registry for testing SafePkg without the internet.

Usage: python3 fake_registry.py PORT [PACKAGE MODE]
Packages: app -> lib -> core (each 1.0.0). MODE for PACKAGE is one of:
  http500    the tarball request fails
  truncate   the tarball is cut in half
  wrongver   the tarball contains a different version in package.json
"""
import gzip, io, json, sys, tarfile
from http.server import BaseHTTPRequestHandler, HTTPServer

PORT = int(sys.argv[1])
BAD = sys.argv[2] if len(sys.argv) > 2 else None
MODE = sys.argv[3] if len(sys.argv) > 3 else None
DEPS = {"app": {"lib": "^1.0.0"}, "lib": {"core": "^1.0.0"}, "core": {}}

def version_doc(name):
    return {"name": name, "version": "1.0.0", "dependencies": DEPS[name],
            "dist": {"tarball": f"http://127.0.0.1:{PORT}/tarballs/{name}-1.0.0.tgz"}}

def tarball(name):
    version = "9.9.9" if (name == BAD and MODE == "wrongver") else "1.0.0"
    files = {"package/package.json": json.dumps({"name": name, "version": version}),
             "package/index.js": f"module.exports = '{name}';\n"}
    raw = io.BytesIO()
    with tarfile.open(fileobj=raw, mode="w") as tar:
        for path, text in files.items():
            data = text.encode(); info = tarfile.TarInfo(path); info.size = len(data)
            tar.addfile(info, io.BytesIO(data))
    data = gzip.compress(raw.getvalue())
    return data[: len(data) // 2] if (name == BAD and MODE == "truncate") else data

class Handler(BaseHTTPRequestHandler):
    def log_message(self, *args): pass
    def send(self, code, body, kind="application/json"):
        self.send_response(code); self.send_header("Content-Type", kind)
        self.send_header("Content-Length", str(len(body))); self.end_headers(); self.wfile.write(body)
    def do_GET(self):
        parts = self.path.strip("/").split("/")
        if parts[0] == "tarballs":
            name = parts[1].rsplit("-", 1)[0]
            if name == BAD and MODE == "http500": return self.send(500, b"boom")
            return self.send(200, tarball(name), "application/octet-stream")
        name = parts[0]
        if name not in DEPS: return self.send(404, b'{"error":"not found"}')
        if len(parts) == 2: return self.send(200, json.dumps(version_doc(name)).encode())
        doc = {"name": name, "dist-tags": {"latest": "1.0.0"}, "versions": {"1.0.0": version_doc(name)}}
        self.send(200, json.dumps(doc).encode())

HTTPServer(("127.0.0.1", PORT), Handler).serve_forever()