"""Serve the device's web page with sample data, for screenshots or UI work.

Usage: python sim/web_preview.py [port]
The HTML is extracted from src/web.cpp, and /api/* is answered with mock data.
"""
import http.server
import json
import pathlib
import random
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
PAGE = re.search(r'R"HTML\((.*?)\)HTML"', (ROOT / "src/web.cpp").read_text(), re.S).group(1)
TODAY = 20792  # 2026-12-05

rng = random.Random(7)
hist = {}
for d in range(TODAY - 330, TODAY):
    weekend = (d + 4) % 7 in (0, 6)
    if rng.random() < (0.3 if weekend else 0.8):
        hist[d] = rng.randint(1, 3 if weekend else 9)
hist[TODAY] = 4


def streak():
    d, s = TODAY, 0
    while hist.get(d, 0) > 0:
        s, d = s + 1, d - 1
    return s


def state():
    return {
        "today": TODAY,
        "hist": [[d, c] for d, c in sorted(hist.items())],
        "stats": {"today": hist.get(TODAY, 0), "streak": streak(), "total": sum(hist.values())},
        "cfg": {"w": 25, "s": 5, "l": 15, "e": 4, "t": 0},
        "timer": {"phase": "FOCO", "running": True, "alert": False, "rem": 924000},
        "bat": {"pct": 72, "mv": 3950, "chg": False},
    }


class Handler(http.server.BaseHTTPRequestHandler):
    def _send(self, code, body=b"", ctype="text/plain"):
        self.send_response(code)
        self.send_header("Content-Type", ctype)
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self):
        if self.path == "/":
            self._send(200, PAGE.encode(), "text/html; charset=utf-8")
        elif self.path == "/api/state":
            self._send(200, json.dumps(state()).encode(), "application/json")
        else:
            self._send(404)

    def do_POST(self):
        self._send(204)

    def log_message(self, *args):
        pass


port = int(sys.argv[1]) if len(sys.argv) > 1 else 8765
print(f"http://127.0.0.1:{port}")
http.server.ThreadingHTTPServer(("127.0.0.1", port), Handler).serve_forever()
