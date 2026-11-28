import argparse
import os
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import urlsplit


ROOT = Path(__file__).resolve().parent
CAPTURE_SWF = ROOT / "bin" / "pb2-capture.swf"
APPDATA = os.environ.get("APPDATA")
if not APPDATA:
    raise SystemExit("APPDATA is not set; cannot locate the cached PB2 SWF.")

PB2_SWF = Path(APPDATA) / "data.pb2modlauncher" / "data" / "pb2_re34.swf"
ROUTES = {
    "/pb2-capture.swf": CAPTURE_SWF,
    "/pb2_re34.swf": PB2_SWF,
}
HEALTH_BODY = b"pb2-capture-runner-v1"


class CaptureHandler(BaseHTTPRequestHandler):
    def do_GET(self):
        self._respond(include_body=True)

    def do_HEAD(self):
        self._respond(include_body=False)

    def do_POST(self):
        if urlsplit(self.path).path != "/offline-map":
            self.send_error(404)
            return

        body = b"Offline mode: map is not available in the embedded cache."
        self.send_response(404)
        self.send_header("Content-Type", "text/plain; charset=utf-8")
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(body)

    def _respond(self, include_body):
        path = urlsplit(self.path).path
        if path == "/health":
            self.send_response(200)
            self.send_header("Content-Type", "text/plain; charset=utf-8")
            self.send_header("Content-Length", str(len(HEALTH_BODY)))
            self.send_header("Cache-Control", "no-store")
            self.end_headers()
            if include_body:
                self.wfile.write(HEALTH_BODY)
            return

        file_path = ROUTES.get(path)
        if file_path is None:
            self.send_error(404)
            return

        try:
            file_size = file_path.stat().st_size
        except FileNotFoundError:
            self.send_error(404, "Requested SWF is not available.")
            return

        self.send_response(200)
        self.send_header("Content-Type", "application/x-shockwave-flash")
        self.send_header("Content-Length", str(file_size))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        if include_body:
            with file_path.open("rb") as swf:
                while True:
                    chunk = swf.read(64 * 1024)
                    if not chunk:
                        break
                    self.wfile.write(chunk)

    def log_message(self, format_string, *args):
        return


def main():
    global ROUTES
    parser = argparse.ArgumentParser()
    parser.add_argument("--port", type=int, default=8765)
    parser.add_argument("--pb2-swf", default=str(PB2_SWF))
    args = parser.parse_args()

    ROUTES["/pb2_re34.swf"] = Path(args.pb2_swf).resolve()
    for swf_path in ROUTES.values():
        if not swf_path.is_file():
            raise SystemExit("Required SWF was not found: {}".format(swf_path))

    server = ThreadingHTTPServer(("127.0.0.1", args.port), CaptureHandler)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        server.server_close()


if __name__ == "__main__":
    main()
