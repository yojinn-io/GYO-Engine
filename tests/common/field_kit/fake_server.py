"""A stand-in server program for the field kit runners' tests: answers every GET with the ready status and a Date
header, writes a line to stdout and to stderr, and a file into its data folder; runs until it is stopped.

    python fake_server.py PORT STATUS DATA
"""
import http.server
import sys
from pathlib import Path

port, status, data = int(sys.argv[1]), int(sys.argv[2]), Path(sys.argv[3])


class Handler(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        self.send_response(status)
        self.end_headers()
        self.wfile.write(b'{"error":"no_session"}')

    def log_message(self, form, *arguments):
        print("request " + form % arguments, file=sys.stderr, flush=True)


(data / "state.json").write_text('{"fake":true}\n', encoding="utf-8")
print("fake server listening", flush=True)
print("fake server warning: a line of interest", file=sys.stderr, flush=True)
http.server.HTTPServer(("0.0.0.0", port), Handler).serve_forever()
