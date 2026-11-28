#!/usr/bin/env python3
"""Cross-build Tsuchi from Windows (WSL), no device needed.

Targets
  arm64 : aarch64-linux-gnu-gcc -static   -> work/cross/tsuchi     (BaseOS)
  armhf : arm-linux-gnueabihf-gcc -static -> work/cross/tsuchi32   (stock FW)

Toolchains (once, inside WSL):
  apt-get install -y gcc-aarch64-linux-gnu libc6-dev-arm64-cross linux-libc-dev-arm64-cross
  apt-get install -y gcc-arm-linux-gnueabihf libc6-dev-armhf-cross linux-libc-dev-armhf-cross

Usage:
  python tools/build_cross.py                 # aarch64
  python tools/build_cross.py --arch armhf    # 32-bit stock firmware
  python tools/build_cross.py --smoke         # build + qemu render/search check
"""

from __future__ import annotations

import argparse
import hashlib
import os
import subprocess
import sys

TOOLS = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(TOOLS)
OUT_DIR = os.path.join(ROOT, "work", "cross")
SMOKE_ROOT = "/root/tsuchi-smoke"

TARGETS = {
    "arm64": {"cc": "aarch64-linux-gnu-gcc", "elf": "ELF 64-bit", "qemu": "qemu-aarch64", "bin": "tsuchi"},
    "armhf": {"cc": "arm-linux-gnueabihf-gcc", "elf": "ELF 32-bit", "qemu": "qemu-arm", "bin": "tsuchi32"},
}


def log(msg):
    print(msg, flush=True)


def fail(msg):
    print("ERROR: " + msg, file=sys.stderr, flush=True)
    raise SystemExit(1)


def wsl_path(win_path):
    p = os.path.abspath(win_path).replace("\\", "/")
    if len(p) > 1 and p[1] == ":":
        p = "/mnt/" + p[0].lower() + p[2:]
    return p


def run_wsl(distro, script, timeout=900, check=True):
    cmd = ["wsl", "-d", distro, "--", "bash", "-lc", script]
    p = subprocess.run(cmd, capture_output=True, text=True, timeout=timeout,
                       encoding="utf-8", errors="replace")
    if check and p.returncode != 0:
        print((p.stdout or "")[-3000:], file=sys.stderr)
        print((p.stderr or "")[-3000:], file=sys.stderr)
        fail("wsl command failed (rc=%d)" % p.returncode)
    return p


def md5_file(path):
    h = hashlib.md5()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--arch", choices=sorted(TARGETS), default="arm64")
    ap.add_argument("--distro", default=os.environ.get("TSUCHI_WSL", "Ubuntu-26.04"))
    ap.add_argument("--smoke", action="store_true")
    ap.add_argument("--keep-debug", action="store_true")
    args = ap.parse_args()

    t = TARGETS[args.arch]
    os.makedirs(OUT_DIR, exist_ok=True)
    bin_path = os.path.join(OUT_DIR, t["bin"])
    src = wsl_path(os.path.join(ROOT, "src"))
    out = wsl_path(bin_path)
    flags = "-O2 -g" if args.keep_debug else "-O2"

    log("target       : %s via %s" % (args.arch, t["cc"]))
    log("source       : %s" % src)
    log("output       : %s" % os.path.relpath(bin_path, ROOT))

    cc = "cd {s} && {cc} {f} -static -o {o} *.c -lm -lpthread".replace(
        "{s}", src).replace("{cc}", t["cc"]).replace("{f}", flags).replace("{o}", out)
    run_wsl(args.distro, cc)
    if not os.path.exists(bin_path):
        fail("binary was not produced")

    line = run_wsl(args.distro, "file %s" % out).stdout.strip()
    log(line)
    if t["elf"] not in line:
        fail("unexpected ELF class: %s" % line)

    needed = run_wsl(args.distro, "objdump -p %s 2>/dev/null | grep NEEDED || true" % out).stdout.strip()
    log("needs        : %s" % (needed if needed else "nothing (statically linked)"))

    size = os.path.getsize(bin_path)
    log("size         : %d bytes (%.2f MB)  md5=%s" % (size, size / 1048576.0, md5_file(bin_path)))

    if args.smoke:
        log("smoke        : %s offscreen render + search" % t["qemu"])
        font = wsl_path(os.path.join(ROOT, "assets", "default.ttf"))
        script = (
            "command -v {q} >/dev/null || { echo NO_QEMU; exit 0; }; "
            "rm -rf {r} && mkdir -p {r}/assets/Roms/FC {r}/assets/icons {r}/cfg && "
            "cp {f} {r}/assets/font.ttf && "
            "echo x > '{r}/assets/Roms/FC/001 C test game.nes' && "
            "echo x > '{r}/assets/Roms/FC/002 test 洛克人.zip' && "
            "TSUCHI_ROMS={r}/assets/Roms {q} {b} --bench 10 --assets {r}/assets --config {r}/cfg 2>&1 | tail -3"
        ).replace("{q}", t["qemu"]).replace("{r}", SMOKE_ROOT).replace("{f}", font).replace("{b}", out)
        p = run_wsl(args.distro, script)
        log(p.stdout.strip())
        if "NO_QEMU" in p.stdout:
            log("skipped (install qemu-user)")
        elif "bench:" not in p.stdout:
            fail("smoke test did not reach the render benchmark")

        # One-card boot: no Roms folder on any card and TSUCHI_ROMS unset (the
        # launcher script exports nothing then). The launcher must still come
        # up with an empty library; it used to exit rc=1 ("data load failed")
        # and BaseOS restarted it forever with a black screen.
        log("smoke        : no Roms folder anywhere (one-card first boot)")
        script = (
            "command -v {q} >/dev/null || { echo NO_QEMU; exit 0; }; "
            "rm -rf {r} && mkdir -p {r}/assets/icons {r}/cfg && "
            "cp {f} {r}/assets/font.ttf && "
            "env -u TSUCHI_ROMS {q} {b} --bench 5 --assets {r}/assets --config {r}/cfg 2>&1; echo rc=$?"
        ).replace("{q}", t["qemu"]).replace("{r}", SMOKE_ROOT).replace("{f}", font).replace("{b}", out)
        p = run_wsl(args.distro, script, check=False)
        log(p.stdout.strip())
        if "NO_QEMU" not in p.stdout and ("bench:" not in p.stdout or "rc=0" not in p.stdout):
            fail("launcher does not start without a Roms folder")

    log("")
    log("BUILD OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
