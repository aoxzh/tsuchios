#!/usr/bin/env python3
"""save-transfer.py - computer side of TsuchiOS LAN save sharing.

Two modes:

  desktop -> handheld      send  --host <handheld-ip>[:8787] --file game.state2
                           send  --host <handheld-ip> --game "Super Mario" --dir <local-dir>

  handheld -> desktop      receive --port 8787 --dir ./tsuchi-saves
                           (then on the handheld: Save sharing > Send to PC)

Extra helpers:

  list --host <handheld-ip>[:8787] [--json]
  pull --host <handheld-ip> --name game.state2 [--dir .] [--all]

Only save files are accepted (states and battery saves), names are sanitized,
uploads are capped at 64 MB. No authentication: trusted LAN only. Standard
library only; no pip install.

The handheld's own server is the reference implementation
(src/saveshare.c); `receive` speaks the same three endpoints:
  GET /api/list, GET /f/<name>, POST /upload?name=<name>
"""
import argparse
import http.client
import json
import os
import re
import sys
import time
import urllib.parse

MAX_UPLOAD = 64 * 1024 * 1024
BATTERY = {".srm", ".sav", ".dsv", ".eep", ".fla", ".sra", ".mpk", ".nv", ".rtc", ".ss"}
STATE = re.compile(r"\.state(?:\d+|\.auto)?$", re.I)


def name_ok(name: str) -> bool:
    if not name or len(name) > 200 or name.startswith(".") or ".." in name:
        return False
    if any(c in name for c in "/\\\r\n"):
        return False
    if STATE.search(name):
        return True
    return os.path.splitext(name)[1].lower() in BATTERY


def unique_path(directory: str, name: str) -> str:
    dst = os.path.join(directory, name)
    if not os.path.exists(dst):
        return dst
    base, ext = os.path.splitext(name)
    for i in range(1, 1000):
        dst = os.path.join(directory, "%s (%d)%s" % (base, i, ext))
        if not os.path.exists(dst):
            return dst
    raise RuntimeError("too many copies of " + name)


def split_host(value: str):
    host, port = value, 8787
    if value.startswith("["):  # [::1]:8787
        end = value.find("]")
        host = value[1:end]
        if value[end + 1:].startswith(":"):
            port = int(value[end + 2:])
    elif value.count(":") == 1:
        host, p = value.rsplit(":", 1)
        port = int(p)
    return host, port


def game_files(directory: str, stem: str):
    out = []
    try:
        for name in sorted(os.listdir(directory)):
            if name.startswith(stem + ".") and name_ok(name):
                out.append(os.path.join(directory, name))
    except OSError as exc:
        raise SystemExit("cannot read %s: %s" % (directory, exc))
    return out


def post_file(host: str, port: int, path: str) -> None:
    name = os.path.basename(path)
    if not name_ok(name):
        raise SystemExit("not a save file: %s" % name)
    size = os.path.getsize(path)
    if size > MAX_UPLOAD:
        raise SystemExit("too large: %s" % path)
    conn = http.client.HTTPConnection(host, port, timeout=30)
    try:
        conn.putrequest("POST", "/upload?name=" + urllib.parse.quote(name))
        conn.putheader("Content-Type", "application/octet-stream")
        conn.putheader("Content-Length", str(size))
        conn.endheaders()
        with open(path, "rb") as f:
            while True:
                chunk = f.read(65536)
                if not chunk:
                    break
                conn.send(chunk)
        resp = conn.getresponse()
        body = resp.read().decode("utf-8", "replace").strip()
        if resp.status != 200:
            raise SystemExit("upload failed (%d): %s" % (resp.status, body))
    except OSError as exc:
        raise SystemExit("cannot reach %s:%d: %s" % (host, port, exc))
    finally:
        conn.close()
    print("sent %s (%d bytes) -> %s:%d" % (name, size, host, port))


def list_files(host: str, port: int):
    conn = http.client.HTTPConnection(host, port, timeout=15)
    try:
        conn.request("GET", "/api/list")
        resp = conn.getresponse()
        raw = resp.read()
        if resp.status != 200:
            raise SystemExit("list failed (%d): %s" % (resp.status, raw[:200].decode("utf-8", "replace")))
        return json.loads(raw.decode("utf-8"))
    except OSError as exc:
        raise SystemExit("cannot reach %s:%d: %s" % (host, port, exc))
    except ValueError as exc:
        raise SystemExit("bad list response: %s" % exc)
    finally:
        conn.close()


def pull(host: str, port: int, name: str, directory: str) -> None:
    if not name_ok(name):
        raise SystemExit("not a save name: %s" % name)
    os.makedirs(directory, exist_ok=True)
    conn = http.client.HTTPConnection(host, port, timeout=30)
    try:
        conn.request("GET", "/f/" + urllib.parse.quote(name))
        resp = conn.getresponse()
        if resp.status != 200:
            raise SystemExit("download failed (%d)" % resp.status)
        dst = unique_path(directory, name)
        with open(dst, "wb") as f:
            while True:
                chunk = resp.read(65536)
                if not chunk:
                    break
                f.write(chunk)
    except OSError as exc:
        raise SystemExit("cannot reach %s:%d: %s" % (host, port, exc))
    finally:
        conn.close()
    print("pulled %s -> %s" % (name, dst))


def html_escape(s: str) -> str:
    return s.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;").replace('"', "&quot;")


def make_receiver(directory: str):
    from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

    class Handler(BaseHTTPRequestHandler):
        server_version = "TsuchiOS-save-receiver/1"

        def log_message(self, fmt, *args):
            sys.stderr.write("receiver: " + (fmt % args) + "\n")

        def reply(self, code, ctype, body: bytes):
            self.send_response(code)
            self.send_header("Content-Type", ctype)
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)

        def files(self):
            out = []
            for name in sorted(os.listdir(directory)):
                if not name_ok(name):
                    continue
                p = os.path.join(directory, name)
                if not os.path.isfile(p):
                    continue
                st = os.stat(p)
                out.append({"name": name, "size": st.st_size, "mtime": int(st.st_mtime)})
            return out

        def do_GET(self):
            path = urllib.parse.urlsplit(self.path).path
            if path in ("/", "/index.html"):
                rows = "".join(
                    '<li><a href="/f/%s">%s</a> <small>%d KB</small></li>'
                    % (urllib.parse.quote(f["name"]), html_escape(f["name"]), f["size"] // 1024)
                    for f in self.files()
                )
                body = ("<!doctype html><meta charset=utf-8><title>TsuchiOS saves (PC)</title>"
                        "<body style='background:#15161b;color:#eee;font:16px sans-serif;padding:24px'>"
                        "<h2>TsuchiOS 电脑接收端</h2><ul>%s</ul></body>" % rows).encode("utf-8")
                self.reply(200, "text/html; charset=utf-8", body)
                return
            if path == "/api/list":
                self.reply(200, "application/json",
                           json.dumps({"files": self.files()}).encode("utf-8"))
                return
            if path.startswith("/f/"):
                name = urllib.parse.unquote(path[3:])
                if not name_ok(name):
                    self.reply(400, "text/plain", b"bad name\n")
                    return
                p = os.path.join(directory, name)
                if not os.path.isfile(p):
                    self.reply(404, "text/plain", b"not found\n")
                    return
                with open(p, "rb") as f:
                    data = f.read()
                self.reply(200, "application/octet-stream", data)
                return
            self.reply(404, "text/plain", b"not found\n")

        def do_POST(self):
            parts = urllib.parse.urlsplit(self.path)
            if parts.path != "/upload":
                self.reply(404, "text/plain", b"not found\n")
                return
            q = urllib.parse.parse_qs(parts.query)
            name = (q.get("name") or [""])[0]
            length = int(self.headers.get("Content-Length", "0") or 0)
            if not name_ok(name) or length <= 0 or length > MAX_UPLOAD:
                self.reply(400, "text/plain", b"bad name or size\n")
                return
            os.makedirs(directory, exist_ok=True)
            dst = unique_path(directory, name)
            tmp = dst + ".part"
            left = length
            with open(tmp, "wb") as f:
                while left > 0:
                    chunk = self.rfile.read(min(65536, left))
                    if not chunk:
                        break
                    f.write(chunk)
                    left -= len(chunk)
            if left != 0:
                os.remove(tmp)
                self.reply(400, "text/plain", b"short upload\n")
                return
            os.replace(tmp, dst)
            print("received %s (%d bytes)" % (dst, length))
            self.reply(200, "text/plain", b"ok\n")

    return ThreadingHTTPServer(("0.0.0.0", 0), Handler)


def cmd_send(args):
    host, port = split_host(args.host)
    paths = list(args.file or [])
    if args.game:
        if not args.dir:
            raise SystemExit("--game needs --dir with the saves folder")
        paths += game_files(args.dir, args.game)
    if not paths:
        raise SystemExit("nothing to send: use --file or --game/--dir")
    for path in paths:
        post_file(host, port, path)


def cmd_list(args):
    host, port = split_host(args.host)
    listing = list_files(host, port)
    if args.json:
        print(json.dumps(listing, ensure_ascii=False))
        return
    for f in listing.get("files", []):
        print("%s\t%d" % (f["name"], f["size"]))


def cmd_pull(args):
    host, port = split_host(args.host)
    if args.all:
        for f in list_files(host, port).get("files", []):
            pull(host, port, f["name"], args.dir)
    else:
        if not args.name:
            raise SystemExit("pull needs --name or --all")
        pull(host, port, args.name, args.dir)


def cmd_receive(args):
    directory = os.path.abspath(args.dir)
    os.makedirs(directory, exist_ok=True)
    server = make_receiver(directory)
    # Bind to the requested port (make_receiver binds 0 first, rebuild is simpler)
    from http.server import ThreadingHTTPServer
    server.server_close()
    server = ThreadingHTTPServer((args.bind, args.port), server.RequestHandlerClass)
    print("listening on http://%s:%d/  dir=%s" % (args.bind, args.port, directory), flush=True)
    print("on the handheld: Save sharing > Send to PC (save-pc.txt = <this PC>:%d)" % args.port,
          flush=True)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        print("\nstopped")
    finally:
        server.server_close()


def main():
    ap = argparse.ArgumentParser(description="TsuchiOS save transfer (PC side)")
    sub = ap.add_subparsers(dest="cmd", required=True)

    sp = sub.add_parser("send", help="PC -> handheld: upload saves")
    sp.add_argument("--host", required=True, help="handheld IP[:8787]")
    sp.add_argument("--file", action="append", help="save file (repeatable)")
    sp.add_argument("--game", help="send every save whose name starts with this stem")
    sp.add_argument("--dir", help="saves folder for --game")
    sp.set_defaults(func=cmd_send)

    lp = sub.add_parser("list", help="list saves on a handheld or receiver")
    lp.add_argument("--host", required=True)
    lp.add_argument("--json", action="store_true")
    lp.set_defaults(func=cmd_list)

    pp = sub.add_parser("pull", help="download saves from a handheld or receiver")
    pp.add_argument("--host", required=True)
    pp.add_argument("--name")
    pp.add_argument("--all", action="store_true")
    pp.add_argument("--dir", default=".")
    pp.set_defaults(func=cmd_pull)

    rp = sub.add_parser("receive", help="handheld -> PC: receive saves")
    rp.add_argument("--port", type=int, default=8787)
    rp.add_argument("--bind", default="0.0.0.0")
    rp.add_argument("--dir", default="./tsuchi-saves")
    rp.set_defaults(func=cmd_receive)

    args = ap.parse_args()
    args.func(args)


if __name__ == "__main__":
    main()