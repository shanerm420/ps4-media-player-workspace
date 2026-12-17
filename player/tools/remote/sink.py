#!/usr/bin/env python3
"""sink.py - the other end of the app's log push, on the owner's own network.

The console is the client (there is no route into a home LAN from the build
desk), so something has to receive a POST. This is the smallest thing that can:
standard library only, one port, a token, and a file per push.

    python3 tools/remote/sink.py --port 8770 --token <secret> --dir _scratch/logs

Then in config.ini on the console:

    [net]
    log_url = http://<this-pc-ip>:8770/log
    update_url = http://<this-pc-ip>:8770/update.json
    token = <secret>
    auto_send = 1

It writes one JSON file per push (so nothing is overwritten) plus `latest.json`
for the newest, and serves `update.json` from --dir if it exists. Nothing here
touches the console, and nothing listens outside the given port.

Endpoints
    POST /log          body is the app's JSON; stored as <utc>-<build>.json
    GET  /update.json  the file in --dir, or 404 with a hint
    GET  /health       {"ok":true,"pushes":N}
"""
import argparse
import datetime
import json
import os
import re
import sys
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

ARGS = None
PUSHES = 0


class Handler(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def _json(self, code, obj):
        body = json.dumps(obj).encode()
        self.send_response(code)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def _authorized(self):
        if not ARGS.token:
            return True
        got = self.headers.get("Authorization", "")
        return got == "Bearer " + ARGS.token

    def do_POST(self):
        global PUSHES
        if self.path.rstrip("/") != "/log":
            self._json(404, {"ok": False, "error": "unknown path"})
            return
        if not self._authorized():
            self._json(401, {"ok": False, "error": "bad token"})
            return
        n = int(self.headers.get("Content-Length") or 0)
        raw = self.rfile.read(n) if n else b""
        try:
            doc = json.loads(raw.decode("utf-8", "replace"))
        except ValueError:
            doc = {"unparsed": raw.decode("utf-8", "replace")}

        build = str(doc.get("build", "unknown"))
        build = re.sub(r"[^A-Za-z0-9._-]", "_", build)[:48]
        stamp = datetime.datetime.utcnow().strftime("%Y%m%dT%H%M%SZ")
        name = "%s-%s.json" % (stamp, build)
        path = os.path.join(ARGS.dir, name)
        doc["_received"] = stamp
        doc["_from"] = self.client_address[0]
        with open(path, "w", encoding="utf-8") as f:
            json.dump(doc, f, indent=2)
        with open(os.path.join(ARGS.dir, "latest.json"), "w", encoding="utf-8") as f:
            json.dump(doc, f, indent=2)
        PUSHES += 1
        print("push %-4d %s  from %s  %d bytes" %
              (PUSHES, name, self.client_address[0], len(raw)))
        self._json(200, {"ok": True, "stored": name})

    def do_GET(self):
        path = self.path.split("?")[0].rstrip("/") or "/"
        if path == "/health":
            self._json(200, {"ok": True, "pushes": PUSHES})
            return
        if path == "/update.json":
            p = os.path.join(ARGS.dir, "update.json")
            if not os.path.exists(p):
                self._json(404, {"ok": False,
                                 "hint": "write %s with {version,url,md5}" % p})
                return
            with open(p, "rb") as f:
                body = f.read()
            self.send_response(200)
            self.send_header("Content-Type", "application/json")
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)
            return
        self._json(404, {"ok": False, "error": "unknown path"})

    def log_message(self, fmt, *a):
        sys.stderr.write("sink: " + fmt % a + "\n")


def main():
    global ARGS
    ap = argparse.ArgumentParser()
    ap.add_argument("--port", type=int, default=8770)
    ap.add_argument("--token", default="")
    ap.add_argument("--dir", default="_scratch/logs")
    ARGS = ap.parse_args()
    os.makedirs(ARGS.dir, exist_ok=True)
    srv = ThreadingHTTPServer(("0.0.0.0", ARGS.port), Handler)
    print("sink listening on 0.0.0.0:%d, writing to %s, token %s"
          % (ARGS.port, os.path.abspath(ARGS.dir),
             "set" if ARGS.token else "OFF"))
    try:
        srv.serve_forever()
    except KeyboardInterrupt:
        print("\nsink stopped after %d pushes" % PUSHES)


if __name__ == "__main__":
    main()
