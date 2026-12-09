import json, sys
from http.server import BaseHTTPRequestHandler, HTTPServer

ADVISORY = {
    "id": "GHSA-fake-1111", "summary": "Prototype pollution in lodash",
    "database_specific": {"severity": "HIGH"},
    "affected": [{"package": {"ecosystem": "npm", "name": "lodash"},
                  "ranges": [{"type": "SEMVER", "events": [{"introduced": "0"}, {"fixed": "99.0.0"}]}]}]}

class H(BaseHTTPRequestHandler):
    def log_message(self, *a): pass
    def reply(self, code, obj):
        data = json.dumps(obj).encode()
        self.send_response(code); self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(data))); self.end_headers(); self.wfile.write(data)
    def do_POST(self):
        body = json.loads(self.rfile.read(int(self.headers["Content-Length"])))
        ok = self.path == "/v1/querybatch" and self.headers.get("Content-Type") == "application/json"
        if not ok: return self.reply(400, {"error": "bad request"})
        results = []
        for q in body["queries"]:
            assert q["package"]["ecosystem"] == "npm" and isinstance(q["version"], str)
            results.append({"vulns": [{"id": "GHSA-fake-1111", "modified": "x"}]} if q["package"]["name"] == "lodash" else {})
        self.reply(200, {"results": results})
    def do_GET(self):
        if self.path == "/v1/vulns/GHSA-fake-1111": return self.reply(200, ADVISORY)
        self.reply(404, {"error": "not found"})

HTTPServer(("127.0.0.1", int(sys.argv[1])), H).serve_forever()