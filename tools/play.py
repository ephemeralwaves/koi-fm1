#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Aureole in the browser: serves app/build (tools/build.sh --web) to this computer only. play.py [PORT] [--no-open]"""
import functools, http.server, sys, threading, webbrowser
from pathlib import Path
root = Path(__file__).resolve().parent.parent / "app" / "build"
port = next((int(a) for a in sys.argv[1:] if a.isdigit()), 8097)
class H(http.server.SimpleHTTPRequestHandler):
    # (Windows' registry can call .js text/plain, which a browser refuses)
    extensions_map = {**http.server.SimpleHTTPRequestHandler.extensions_map, ".js": "text/javascript", ".wasm": "application/wasm"}
    def do_GET(self):
        if self.path == "/":
            self.send_response(302)
            self.send_header("Location", "/emu/")
            self.end_headers()
        else: super().do_GET()
    def end_headers(self):
        self.send_header("Cache-Control", "no-store")
        super().end_headers()
    def log_message(self, *a): pass
if not (root / "emu" / "app.wasm").exists():
    sys.exit("no browser version yet: run  sh tools/build.sh --web  in WSL")
s = http.server.ThreadingHTTPServer(("127.0.0.1", port), functools.partial(H, directory=str(root)))
url = f"http://localhost:{port}/emu/"
print(f"Aureole: {url}   (Ctrl+C stops it)", flush=True)
if "--no-open" not in sys.argv: threading.Timer(0.3, webbrowser.open, [url]).start()
try: s.serve_forever()
except KeyboardInterrupt: pass
