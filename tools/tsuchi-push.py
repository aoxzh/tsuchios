#!/usr/bin/env python3
"""Push a file or directory to a TsuchiOS handheld over SSH.

This is the computer-side half of `osctl update`/remote install: the MCP server
and any shell agent can copy a game, BIOS, asset or `.bosupd` without opening
the card.

  python tools/tsuchi-push.py game.gba /mnt/sdcard/Roms/GBA/game.gba
  python tools/tsuchi-push.py --host 192.0.2.42 roms/ /mnt/sdcard/Roms/GBA/
  python tools/tsuchi-push.py --host tsuchi.local update.bosupd /mnt/sdcard/

Environment: TSUCHI_HOST, TSUCHI_USER, TSUCHI_PASS, TSUCHI_PORT, TSUCHI_KEY.
The actual SSH/SFTP session is tools/devssh.py, shared with the build tools.
"""
import argparse
import json
import os
import posixpath
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))


def remote_path(local, remote):
    """A remote path ending in / is a directory; keep the local basename."""
    if remote.endswith("/"):
        return posixpath.join(remote, os.path.basename(local.rstrip("/")))
    return remote


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("local")
    ap.add_argument("remote")
    ap.add_argument("--host", default=os.environ.get("TSUCHI_HOST", "tsuchi.local"))
    ap.add_argument("--user", default=os.environ.get("TSUCHI_USER", "root"))
    ap.add_argument("--password", default=os.environ.get("TSUCHI_PASS", "root"))
    ap.add_argument("--port", type=int, default=int(os.environ.get("TSUCHI_PORT", "22")))
    ap.add_argument("--key", default=os.environ.get("TSUCHI_KEY"))
    args = ap.parse_args()

    try:
        import devssh
    except ImportError:
        sys.exit("tsuchi-push: pip install paramiko")

    connection = {
        "host": args.host,
        "port": args.port,
        "user": args.user,
        "password": args.password,
        "key": args.key,
    }
    remote = remote_path(args.local, args.remote)
    try:
        if os.path.isdir(args.local):
            devssh.putdir(args.local, remote, **connection)
            files = sum(len(names) for _root, _dirs, names in os.walk(args.local))
        else:
            devssh.put(args.local, remote, **connection)
            files = 1
    except Exception as error:  # paramiko/OS errors are for the person, not a traceback
        sys.exit(f"tsuchi-push: {error}")
    print(json.dumps({"ok": True, "host": args.host, "files": files, "remote": remote}))


if __name__ == "__main__":
    main()
