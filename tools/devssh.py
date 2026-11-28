#!/usr/bin/env python3
"""Minimal paramiko-based SSH/SCP helper for the H700 handheld.

Usage:
  python devssh.py run "<remote shell command>"
  python devssh.py sh <local-script>      # base64-pipe a local script verbatim
  python devssh.py put <local> <remote>
  python devssh.py putdir <local-dir> <remote-dir>
  python devssh.py get <remote> <local>
"""
import base64
import os
import stat
import sys

import paramiko


def _env(name, default):
    """TSUCHI_* is the documented name; H700_* stays for old build scripts."""
    return os.environ.get("TSUCHI_" + name) or os.environ.get("H700_" + name) or default


HOST = _env("HOST", "tsuchi.local")
PORT = int(_env("PORT", "22"))
USER = _env("USER", "root")
PASS = _env("PASS", "root")
KEY = os.environ.get("TSUCHI_KEY") or None


def connect(timeout=20, host=None, port=None, user=None, password=None, key=None):
    c = paramiko.SSHClient()
    c.set_missing_host_key_policy(paramiko.AutoAddPolicy())
    c.connect(
        host or HOST,
        port=port or PORT,
        username=user or USER,
        password=password or PASS,
        key_filename=key or KEY,
        timeout=timeout,
        banner_timeout=timeout,
        auth_timeout=timeout,
        look_for_keys=not (key or KEY),
        allow_agent=not (key or KEY),
    )
    return c


def run(cmd, timeout=None, **conn):
    c = connect(**conn)
    try:
        stdin, stdout, stderr = c.exec_command(cmd, timeout=timeout)
        out = stdout.read().decode("utf-8", "replace")
        err = stderr.read().decode("utf-8", "replace")
        rc = stdout.channel.recv_exit_status()
        return rc, out, err
    finally:
        c.close()


def run_script(path):
    data = open(path, "rb").read().replace(b"\r\n", b"\n")
    payload = base64.b64encode(data).decode("ascii")
    cmd = "echo %s | base64 -d | bash" % payload
    return run(cmd)


def _mkdirs(sftp, remote_dir):
    parts = remote_dir.strip("/").split("/")
    cur = ""
    for p in parts:
        cur += "/" + p
        try:
            sftp.stat(cur)
        except IOError:
            sftp.mkdir(cur)


def put(local, remote, **conn):
    c = connect(**conn)
    try:
        sftp = c.open_sftp()
        _mkdirs(sftp, os.path.dirname(remote).replace("\\", "/"))
        sftp.put(local, remote)
        mode = os.stat(local).st_mode
        sftp.chmod(remote, stat.S_IMODE(mode) | stat.S_IRUSR | stat.S_IWUSR)
        sftp.close()
    finally:
        c.close()


def putdir(local_dir, remote_dir, **conn):
    c = connect(**conn)
    try:
        sftp = c.open_sftp()
        _mkdirs(sftp, remote_dir)
        for root, _dirs, files in os.walk(local_dir):
            rel = os.path.relpath(root, local_dir).replace("\\", "/")
            rdir = remote_dir if rel == "." else remote_dir + "/" + rel
            _mkdirs(sftp, rdir)
            for f in files:
                lp = os.path.join(root, f)
                rp = rdir + "/" + f
                sftp.put(lp, rp)
                mode = os.stat(lp).st_mode
                sftp.chmod(rp, stat.S_IMODE(mode) | stat.S_IRUSR | stat.S_IWUSR)
        sftp.close()
    finally:
        c.close()


def get(remote, local, **conn):
    c = connect(**conn)
    try:
        sftp = c.open_sftp()
        sftp.get(remote, local)
        sftp.close()
    finally:
        c.close()


if __name__ == "__main__":
    if len(sys.argv) < 2:
        print(__doc__)
        sys.exit(2)
    op = sys.argv[1]
    if op == "run":
        rc, out, err = run(sys.argv[2])
    elif op == "sh":
        rc, out, err = run_script(sys.argv[2])
    elif op == "put":
        put(sys.argv[2], sys.argv[3])
        sys.exit(0)
    elif op == "putdir":
        putdir(sys.argv[2], sys.argv[3])
        sys.exit(0)
    elif op == "get":
        get(sys.argv[2], sys.argv[3])
        sys.exit(0)
    else:
        print(__doc__)
        sys.exit(2)
    sys.stdout.write(out)
    if err:
        sys.stderr.write(err)
    sys.exit(rc)
