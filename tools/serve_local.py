# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 fuujii256 - webBlueMSX+ https://github.com/fuujii256/WebBlueMSX-Plus
"""Serve the built player (dist/) on this PC and open it in the browser.

    python tools/serve_local.py [MEDIA] [--port N] [--no-browser]

MEDIA (optional) is a ROM/disk/tape file on this PC. It is served at
/local/<name> and the page opens with ?rom=local/<name>, so it starts
automatically. The file is re-read on every request: rebuild it and
reload the page to try the new version.

Only 127.0.0.1 is listened on, so other machines cannot connect.
"""
import argparse
import http.server
import socket
import sys
import threading
import webbrowser
from functools import partial
from pathlib import Path
from urllib.parse import quote, unquote, urlsplit

ROOT = Path(__file__).resolve().parents[1]
DIST = ROOT / "dist"
MEDIA_EXTS = {".rom", ".mx1", ".mx2", ".zip", ".dsk", ".di1", ".di2", ".cas"}
DEFAULT_PORT = 8765


class Handler(http.server.SimpleHTTPRequestHandler):
    # Windows' registry can map .js to text/plain; pin the types the player needs.
    extensions_map = {
        **http.server.SimpleHTTPRequestHandler.extensions_map,
        ".html": "text/html; charset=utf-8",
        ".js": "text/javascript",
        ".wasm": "application/wasm",
        ".data": "application/octet-stream",
        ".txt": "text/plain; charset=utf-8",
    }

    def __init__(self, *args, media=None, **kwargs):
        self.media = media
        super().__init__(*args, **kwargs)

    def end_headers(self):
        # Always fetch the current build instead of a cached one.
        self.send_header("Cache-Control", "no-store")
        super().end_headers()

    def do_GET(self):
        path = unquote(urlsplit(self.path).path)
        if path.startswith("/local/"):
            self.send_media(path[len("/local/"):])
        else:
            super().do_GET()

    def send_media(self, name):
        if self.media is None or name != self.media.name:
            self.send_error(404)
            return
        try:
            data = self.media.read_bytes()
        except OSError as err:
            self.send_error(500, f"cannot read {self.media}: {err}")
            return
        self.send_response(200)
        self.send_header("Content-Type", "application/octet-stream")
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)

    def log_request(self, code="-", size="-"):
        if isinstance(code, int) and code >= 400:
            super().log_request(code, size)


class Server(http.server.ThreadingHTTPServer):
    # On Windows SO_REUSEADDR would let two servers share a port silently.
    allow_reuse_address = False
    daemon_threads = True

    def server_bind(self):
        if hasattr(socket, "SO_EXCLUSIVEADDRUSE"):
            self.socket.setsockopt(socket.SOL_SOCKET, socket.SO_EXCLUSIVEADDRUSE, 1)
        super().server_bind()

    def handle_error(self, request, client_address):
        # A browser closing a tab resets its connections; that is not an error.
        if isinstance(sys.exc_info()[1], ConnectionError):
            return
        super().handle_error(request, client_address)


def main():
    parser = argparse.ArgumentParser(description="webBlueMSX+ をこの PC で起動します。")
    parser.add_argument("media", nargs="?", help="自動で挿入する ROM／ディスク／テープ")
    parser.add_argument("--port", type=int, default=DEFAULT_PORT,
                        help=f"使用するポート（既定 {DEFAULT_PORT}、使用中なら空きポート）")
    parser.add_argument("--no-browser", action="store_true", help="ブラウザを開かない")
    args = parser.parse_args()

    if not (DIST / "index.html").is_file() or not (DIST / "bluemsx.wasm").is_file():
        print(f"ビルド済みのプレイヤーが見つかりません: {DIST}")
        print("先に make でビルドしてください（README の「ビルドと実行」を参照）。")
        return 1

    media = None
    if args.media:
        media = Path(args.media).resolve()
        if not media.is_file():
            print(f"ファイルが見つかりません: {media}")
            return 1
        if media.suffix.lower() not in MEDIA_EXTS:
            print(f"対応していない拡張子です: {media.name}")
            print("対応形式: " + " ".join(sorted(MEDIA_EXTS)))
            return 1

    handler = partial(Handler, directory=str(DIST), media=media)
    try:
        server = Server(("127.0.0.1", args.port), handler)
    except OSError:
        server = Server(("127.0.0.1", 0), handler)
        print(f"ポート {args.port} は使用中のため、空いているポートを使います。")

    url = f"http://127.0.0.1:{server.server_address[1]}/"
    if media:
        url += "?rom=" + quote("local/" + media.name, safe="/")
        print(f"挿入するファイル: {media}")
    print(f"webBlueMSX+ を起動しました: {url}")
    print("終了するには、このウィンドウを閉じるか Ctrl+C を押してください。")

    if not args.no_browser:
        threading.Timer(0.3, webbrowser.open, (url,)).start()
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        server.server_close()
    return 0


if __name__ == "__main__":
    sys.exit(main())
