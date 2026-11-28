#!/usr/bin/env python3
"""Build Tsuchi on the H700 and run offscreen screenshot smoke tests.

Pipeline:
  1. Take a point-in-time snapshot of src/ (another agent may be editing it).
  2. Upload the snapshot to /mnt/data/tsuchi/build/src/.
  3. Build the 32-bit ARM launcher with arm-linux-gnueabihf-gcc. It is
     dynamically linked against libasound (ALSA) for in-process UI sounds.
  4. Build the 64-bit offscreen test binary with gcc.
  5. Verify ELF architecture on the device. Pull both binaries to work/build_check/.
  6. Render apps/system/info/home offscreen (no display access), pull the BMPs,
     convert them to PNG with Pillow and report their paths.

The device is never rebooted and no running process is touched.

Usage:
  python tools/build_tsuchi.py
  python tools/build_tsuchi.py --no-smoke
  python tools/build_tsuchi.py --smoke-timeout 120
"""

from __future__ import annotations

import argparse
import datetime
import hashlib
import json
import os
import shutil
import struct
import subprocess
import sys
import time

TOOLS = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(TOOLS)
sys.path.insert(0, TOOLS)

import devssh  # noqa: E402

SRC = os.path.join(ROOT, "src")
WORK = os.path.join(ROOT, "work", "build_check")
SNAPSHOT = os.path.join(WORK, "src_snapshot")

REMOTE_BUILD = "/mnt/data/tsuchi/build"
REMOTE_SRC = REMOTE_BUILD + "/src"
REMOTE_TSUCHI = REMOTE_BUILD + "/tsuchi"
REMOTE_DEV = REMOTE_BUILD + "/tsuchi_dev"
REMOTE_CFG = REMOTE_BUILD + "/cfg"
REMOTE_ASSETS = "/mnt/sdcard/tsuchi"

ARM_CMD = (
    "cd %s && arm-linux-gnueabihf-gcc -O2 -g -static -o %s "
    "%s/*.c -lm -lpthread" % (REMOTE_BUILD, REMOTE_TSUCHI, REMOTE_SRC)
)
DEV_CMD = (
    "cd %s && gcc -O2 -o %s %s/*.c -lm -lpthread"
    % (REMOTE_BUILD, REMOTE_DEV, REMOTE_SRC)
)

SCREENS = [
    ("apps", ["--screen", "apps"]),
    ("system", ["--screen", "system"]),
    ("info", ["--screen", "info"]),
    ("home", ["--screen", "home", "--sys", "0", "--pos", "0"]),
]


def log(msg):
    print(msg, flush=True)


def fail(msg):
    print("ERROR: " + msg, file=sys.stderr, flush=True)
    raise SystemExit(1)


def md5_file(path):
    h = hashlib.md5()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def sha256_file(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def git_info():
    info = {"describe": None, "head": None, "commit_date": None}
    try:
        for key, args in (
            ("describe", ["describe", "--always", "--dirty"]),
            ("head", ["rev-parse", "HEAD"]),
            ("commit_date", ["log", "-1", "--format=%cI"]),
        ):
            p = subprocess.run(
                ["git", "-C", ROOT] + args,
                capture_output=True,
                text=True,
                timeout=15,
            )
            if p.returncode == 0:
                info[key] = p.stdout.strip()
    except (OSError, subprocess.SubprocessError):
        pass
    return info


def ssh(cmd, timeout=120):
    return devssh.run(cmd, timeout=timeout)


def snapshot_src():
    log("[1/6] snapshot src/ -> %s" % os.path.relpath(SNAPSHOT, ROOT))
    last_err = None
    for attempt in range(3):
        if os.path.isdir(SNAPSHOT):
            shutil.rmtree(SNAPSHOT)
        try:
            shutil.copytree(SRC, SNAPSHOT)
            break
        except OSError as exc:
            last_err = exc
            log("      snapshot race (%s), retrying..." % exc)
            time.sleep(0.5)
    else:
        fail("cannot snapshot src/: %s" % last_err)

    files = sorted(
        f for f in os.listdir(SNAPSHOT) if os.path.isfile(os.path.join(SNAPSHOT, f))
    )
    c_files = [f for f in files if f.endswith(".c")]
    if "tsuchi.h" not in files or not c_files:
        fail("src snapshot looks incomplete: %r" % files)

    entries = []
    for name in files:
        path = os.path.join(SNAPSHOT, name)
        st = os.stat(path)
        entries.append(
            {
                "name": name,
                "size": st.st_size,
                "mtime": datetime.datetime.fromtimestamp(st.st_mtime).isoformat(
                    timespec="seconds"
                ),
                "md5": md5_file(path),
                "sha256": sha256_file(path),
            }
        )
    log("      %d files (%d .c), %d bytes"
        % (len(files), len(c_files), sum(e["size"] for e in entries)))
    for e in entries:
        log("      %-18s %8d  %s" % (e["name"], e["size"], e["md5"]))
    return entries


def upload_src():
    log("[2/6] upload snapshot -> %s" % REMOTE_SRC)
    rc, out, err = ssh("rm -rf %s && mkdir -p %s %s" % (REMOTE_SRC, REMOTE_SRC, REMOTE_BUILD))
    if rc != 0:
        fail("cannot prepare remote build dir: %s" % (err or out).strip())
    devssh.putdir(SNAPSHOT, REMOTE_SRC)
    # intro.c includes ../os/src/bootmark.h. The snapshot carries src/ only, so
    # mirror that one shared header at the same relative path on the device.
    devssh.put(os.path.join(ROOT, "os", "src", "bootmark.h"),
               REMOTE_BUILD + "/os/src/bootmark.h")

    rc, out, err = ssh(
        "cd %s && md5sum *.c *.h 2>/dev/null" % REMOTE_SRC, timeout=60
    )
    if rc != 0:
        fail("remote md5sum failed: %s" % (err or out).strip())
    remote = {}
    for line in out.splitlines():
        parts = line.split()
        if len(parts) >= 2:
            remote[parts[1]] = parts[0]
    local = {}
    for name in os.listdir(SNAPSHOT):
        path = os.path.join(SNAPSHOT, name)
        if os.path.isfile(path) and (name.endswith(".c") or name.endswith(".h")):
            local[name] = md5_file(path)
    bad = [n for n in local if remote.get(n) != local[n]]
    if bad:
        fail("uploaded source mismatch: %s" % ", ".join(bad))
    log("      verified %d source files by md5" % len(local))


def compile_binary(label, cmd, log_name, timeout):
    log_path = os.path.join(WORK, log_name)
    log("      %s" % label)
    started = time.time()
    rc, out, err = ssh(cmd, timeout=timeout)
    elapsed = time.time() - started
    text = out + err
    with open(log_path, "w", encoding="utf-8") as f:
        f.write("$ " + cmd + "\n\n" + text)
    warnings = text.count("warning:")
    log("      rc=%d, %.1fs, %d warning(s), log: %s"
        % (rc, elapsed, warnings, os.path.relpath(log_path, ROOT)))
    if rc != 0:
        tail = "\n".join(text.splitlines()[-40:])
        print(tail, file=sys.stderr, flush=True)
        fail("%s failed (rc=%d)" % (label, rc))
    return log_path


def verify_binaries():
    log("[5/6] verify ELF architecture and pull binaries")
    rc, out, err = ssh(
        "cd %s && file tsuchi tsuchi_dev && stat -c '%%s %%n' tsuchi tsuchi_dev "
        "&& md5sum tsuchi tsuchi_dev" % REMOTE_BUILD,
        timeout=60,
    )
    if rc != 0:
        fail("file/stat failed: %s" % (err or out).strip())
    log(out.rstrip())

    lines = {os.path.basename(l.split(":")[0]): l for l in out.splitlines() if ":" in l}
    arm_line = lines.get("tsuchi", "")
    dev_line = lines.get("tsuchi_dev", "")
    if "ELF 32-bit" not in arm_line or "ARM" not in arm_line or "dynamically linked" not in arm_line:
        fail("tsuchi is not a 32-bit ARM ELF: %s" % arm_line)
    if "ELF 64-bit" not in dev_line or "aarch64" not in dev_line:
        fail("tsuchi_dev is not a 64-bit aarch64 ELF: %s" % dev_line)

    sizes = {}
    md5s = {}
    for line in out.splitlines():
        parts = line.split()
        if len(parts) == 2 and parts[1] in ("tsuchi", "tsuchi_dev") and parts[0].isdigit():
            sizes[parts[1]] = int(parts[0])
        if len(parts) == 2 and parts[1] in ("tsuchi", "tsuchi_dev") and len(parts[0]) == 32:
            md5s[parts[1]] = parts[0]

    local = {}
    for name in ("tsuchi", "tsuchi_dev"):
        dst = os.path.join(WORK, name)
        devssh.get("%s/%s" % (REMOTE_BUILD, name), dst)
        local[name] = md5_file(dst)
        if local[name] != md5s.get(name):
            fail("%s md5 mismatch after download: %s != %s"
                 % (name, local[name], md5s.get(name)))
        log("      %-9s %9d bytes  md5=%s  -> %s"
            % (name, sizes.get(name, os.path.getsize(dst)), local[name],
               os.path.relpath(dst, ROOT)))
    return sizes, local


def bmp_dimensions(path):
    with open(path, "rb") as f:
        head = f.read(26)
    if len(head) < 26 or head[:2] != b"BM":
        return None
    w, h = struct.unpack("<ii", head[18:26])
    return w, abs(h)


def image_stats(png_path):
    try:
        from PIL import Image, ImageStat
    except ImportError:
        return None
    im = Image.open(png_path)
    im.load()
    rgb = im.convert("RGB")
    colors = rgb.getcolors(maxcolors=200000)
    stat = ImageStat.Stat(rgb)
    mean = sum(stat.mean) / 3.0
    return {
        "size": list(im.size),
        "mode": im.mode,
        "unique_colors": len(colors) if colors is not None else ">=200000",
        "mean_rgb": round(mean, 1),
        "extrema": [list(x) for x in rgb.getextrema()],
    }


def convert_bmp(bmp_path, png_path):
    try:
        from PIL import Image
        im = Image.open(bmp_path)
        im.load()
        im.save(png_path)
        return image_stats(png_path)
    except Exception as exc:
        log("        local Pillow conversion failed: %s" % exc)
        return None


def convert_bmp_remote(bmp_path, png_path):
    remote_png = bmp_path[:-4] + ".png"
    py = (
        "from PIL import Image; "
        "Image.open(%r).convert('RGB').save(%r)" % (bmp_path, remote_png)
    )
    rc, out, err = ssh("python3 -c \"%s\"" % py.replace('"', '\\"'), timeout=60)
    if rc != 0:
        return False, None
    devssh.get(remote_png, png_path)
    return True, None


def smoke_tests(smoke_timeout):
    log("[6/6] offscreen smoke tests (TSUCHI_ASSETS=%s TSUCHI_CONFIG=%s)"
        % (REMOTE_ASSETS, REMOTE_CFG))
    rc, out, err = ssh("rm -rf %s && mkdir -p %s" % (REMOTE_CFG, REMOTE_CFG), timeout=30)
    if rc != 0:
        fail("cannot prepare config dir: %s" % (err or out).strip())

    results = []
    failures = []
    for name, args in SCREENS:
        remote_bmp = "/tmp/build_%s.bmp" % name
        cmd = (
            "TSUCHI_ASSETS=%s TSUCHI_CONFIG=%s timeout %d %s --shot %s %s"
            % (REMOTE_ASSETS, REMOTE_CFG, smoke_timeout, REMOTE_DEV,
               remote_bmp, " ".join(args))
        )
        log("      --screen %s" % name)
        started = time.time()
        rc, out, err = ssh(cmd, timeout=smoke_timeout + 60)
        elapsed = time.time() - started
        text = (out + err).strip()
        if rc != 0:
            failures.append("%s: rc=%d\n%s" % (name, rc, text[-2000:]))
            log("        FAILED rc=%d (%.1fs)" % (rc, elapsed))
            continue

        rc2, _, _ = ssh("test -s %s" % remote_bmp, timeout=30)
        if rc2 != 0:
            failures.append("%s: screenshot missing on device" % name)
            log("        FAILED: missing %s" % remote_bmp)
            continue

        local_bmp = os.path.join(WORK, "build_%s.bmp" % name)
        local_png = os.path.join(WORK, "build_%s.png" % name)
        devssh.get(remote_bmp, local_bmp)
        dims = bmp_dimensions(local_bmp)
        stats = convert_bmp(local_bmp, local_png)
        method = "local Pillow"
        if stats is None:
            ok, stats = convert_bmp_remote(remote_bmp, local_png)
            method = "device Pillow" if ok else "none"
        if not os.path.exists(local_png):
            failures.append("%s: PNG conversion failed" % name)
            log("        FAILED: PNG conversion failed")
            continue

        results.append(
            {
                "screen": name,
                "command": cmd,
                "seconds": round(elapsed, 1),
                "bmp": os.path.relpath(local_bmp, ROOT),
                "png": os.path.relpath(local_png, ROOT),
                "bmp_size": os.path.getsize(local_bmp),
                "dims": dims,
                "stats": stats,
                "convert": method,
            }
        )
        stat_txt = ""
        if stats:
            stat_txt = ", %s colors, mean %.1f" % (
                stats["unique_colors"], stats["mean_rgb"])
            if stats["unique_colors"] == 1:
                log("        WARNING: screenshot looks blank")
        log("        ok %.1fs -> %s (%dx%d%s)"
            % (elapsed, os.path.relpath(local_png, ROOT),
               dims[0] if dims else -1, dims[1] if dims else -1, stat_txt))

    for failure in failures:
        print("SMOKE FAILURE: " + failure, file=sys.stderr, flush=True)
    return results, failures


def write_reports(git, src_entries, sizes, md5s, screenshots, failures):
    info = {
        "built_at": datetime.datetime.now().isoformat(timespec="seconds"),
        "git": git,
        "source_snapshot": os.path.relpath(SNAPSHOT, ROOT),
        "source_files": src_entries,
        "remote_build": REMOTE_BUILD,
        "binaries": {
            "tsuchi": {
                "arch": "32-bit ARM (dynamic, libasound)",
                "size": sizes.get("tsuchi"),
                "md5": md5s.get("tsuchi"),
                "local": os.path.join("work", "build_check", "tsuchi"),
            },
            "tsuchi_dev": {
                "arch": "64-bit aarch64",
                "size": sizes.get("tsuchi_dev"),
                "md5": md5s.get("tsuchi_dev"),
                "local": os.path.join("work", "build_check", "tsuchi_dev"),
            },
        },
        "screenshots": screenshots,
        "failures": failures,
    }
    json_path = os.path.join(WORK, "build_info.json")
    with open(json_path, "w", encoding="utf-8") as f:
        json.dump(info, f, ensure_ascii=False, indent=2)

    lines = [
        "Tsuchi build report",
        "==================",
        "built at      : %s" % info["built_at"],
        "git describe  : %s" % git.get("describe"),
        "git head      : %s" % git.get("head"),
        "source snapshot: %s (%d files)"
        % (info["source_snapshot"], len(src_entries)),
        "",
        "32-bit launcher: %d bytes  md5=%s" % (sizes.get("tsuchi") or 0, md5s.get("tsuchi")),
        "64-bit offscreen: %d bytes  md5=%s" % (sizes.get("tsuchi_dev") or 0, md5s.get("tsuchi_dev")),
        "",
    ]
    if screenshots:
        lines.append("Screenshots:")
        for s in screenshots:
            lines.append("  %-7s %s  (%dx%d)" % (
                s["screen"], s["png"],
                s["dims"][0] if s["dims"] else -1,
                s["dims"][1] if s["dims"] else -1))
    if failures:
        lines += ["", "Failures:"] + ["  " + f.replace("\n", "\n  ") for f in failures]
    report_path = os.path.join(WORK, "build_report.txt")
    with open(report_path, "w", encoding="utf-8") as f:
        f.write("\n".join(lines) + "\n")
    return json_path, report_path


def main():
    ap = argparse.ArgumentParser(
        description="Build Tsuchi on the H700 and run offscreen smoke tests."
    )
    ap.add_argument("--no-smoke", action="store_true", help="skip offscreen screenshots")
    ap.add_argument("--timeout", type=int, default=600, help="compile timeout (s)")
    ap.add_argument("--smoke-timeout", type=int, default=90,
                    help="per-screen timeout on device (s)")
    args = ap.parse_args()

    os.makedirs(WORK, exist_ok=True)
    git = git_info()
    log("Tsuchi build @ %s" % datetime.datetime.now().isoformat(timespec="seconds"))
    log("git: %s (%s)" % (git["describe"], git["head"]))
    log("note: src/ is snapshotted now; concurrent edits after this point are not included")

    rc, out, err = ssh("date -Ins; uname -m", timeout=30)
    if rc != 0:
        fail("device unreachable: %s" % (err or out).strip())
    log("device: %s" % out.strip().replace("\n", " | "))

    src_entries = snapshot_src()
    upload_src()

    log("[3/6] build 32-bit ARM launcher")
    compile_binary("arm-linux-gnueabihf-gcc -O2 -g -static", ARM_CMD,
                   "build_arm.log", args.timeout)

    log("[4/6] build 64-bit offscreen binary")
    compile_binary("gcc -O2", DEV_CMD, "build_dev.log", args.timeout)

    sizes, md5s = verify_binaries()

    screenshots = []
    failures = []
    if args.no_smoke:
        log("[6/6] smoke tests skipped (--no-smoke)")
    else:
        screenshots, failures = smoke_tests(args.smoke_timeout)

    json_path, report_path = write_reports(
        git, src_entries, sizes, md5s, screenshots, failures)
    log("")
    log("binaries : %s / %s" % (os.path.join("work", "build_check", "tsuchi"),
                                os.path.join("work", "build_check", "tsuchi_dev")))
    if screenshots:
        log("shots    : %s" % ", ".join(s["png"] for s in screenshots))
    log("report   : %s" % os.path.relpath(report_path, ROOT))
    log("info     : %s" % os.path.relpath(json_path, ROOT))

    if failures:
        fail("%d smoke test(s) failed" % len(failures))
    log("")
    log("BUILD OK")


if __name__ == "__main__":
    main()
