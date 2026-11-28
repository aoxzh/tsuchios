#!/usr/bin/env python3
"""Build (and optionally install) a self-contained tsuchi frontend pack.

BaseOS picks the frontend from the card it mounts at /mnt/sdcard: TF2 when a
second card is present, otherwise the boot card's own FAT partition (p7).  The
pack therefore belongs on that card -- the same card that holds the ROMs.
That is the whole distribution model:

  * one card (most H700 units): flash BaseOS, then copy this pack next to Roms/
  * two cards: BaseOS stays on its card, the pack goes on the games card
  * swapping games cards: each games card carries the pack; no extra stub

The old 500-byte `System/launch_frontend.sh` stub for a *second* card is gone;
it only existed because tsuchi used to live on the OS card, which BaseOS does
not look at while TF2 is mounted.

Usage:
  python tools/make_dist.py --from <card>                  # build work/dist/tsuchi
  python tools/make_dist.py --from <card> --no-runtime     # ~12 MB without emulators
  python tools/make_dist.py --from <card> --install <card>     # dry run of a card copy
  python tools/make_dist.py --from <card> --install <card> --apply

`--from` is a card (or any directory) that has tsuchi/font.ttf.  The binary is
preferred from work/cross/tsuchi so the pack always matches the current source
build; `--from` only supplies the assets (and the emulator runtime).
"""

from __future__ import annotations

import argparse
import os
import shutil
import sys

TOOLS = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(TOOLS)
DIST = os.path.join(ROOT, "work", "dist", "tsuchi")
BIN = os.path.join(ROOT, "work", "cross", "tsuchi")
SYSTEM_SRC = os.path.join(TOOLS, "baseos", "System")
SYSTEM_FILES = ["launch_frontend.sh", "play.sh", "shaders.conf", "wifi-up.sh", "ssh-ctl.sh", "tsuchi-ctl", "stock-app.sh", "stock-input.sh", "wifi.conf.example"]
ASSET_ITEMS = ["font.ttf", "icons", "tex", "sfx", "covers.pack"]
RUNTIME = "minui"

README = """TsuchiOS launcher - BaseOS frontend pack
=====================================

The launcher belongs to the system card (card 1, TF1 p7), not to the games
card.  BaseOS mounts card 1 read-only at /mnt/system and looks for a frontend
on the active card only -- patch 0001 teaches it to fall back to card 1, so
swapping games cards never swaps (or loses) the launcher.

Cards must end up looking like this:

  card 1 (the card BaseOS boots from)
    /mnt/system/
      System/
        launch_frontend.sh    frontend entry point (required)
        patches/              BaseOS rootfs patches (0001: card-1 frontend)
        play.sh               emulator hand-off
        wifi-up.sh            Wi-Fi/SSH bring-up
        tsuchi-ctl            agent CLI (state/key/screen/shot/launch)
      stock/                  optional 32-bit RetroArch runtime
        deep/retro/           retroarch + cores + shaders + overlays
        lib32/ libarmhf/      vendor Mali/EGL + armhf deps
      tsuchi/                 launcher assets + covers.pack
        ra/                   in-game HUD overlay (play.sh)
      baseos.conf             hostname=, mdns=, ssh_password=

  card 2 (games card, any card, swappable)
    Roms/<SYSTEM>/            your games
    Saves/                    saves

Install:
  1. flash BaseOS 1.4.x on card 1
  2. copy System/ and tsuchi/ to card 1 (remount rw while TF2 is active)
  3. apply the frontend patch once:  sh System/apply-patches.sh --device root@<ip>
     (re-run after every BaseOS A/B update; launch_frontend.sh also self-heals)
  4. optional: download the Anbernic H700 Stock OS Modification for RG CubeXX
     (https://github.com/cbepx-me/Anbernic-H700-RG-xx-StockOS-Modification/releases)
     and build the runtime with tools/stock/make_runtime.sh

Wi-Fi: copy System/wifi.conf.example to System/wifi.conf, set ssid= and
password=, reboot.  SSH: root@<hostname>.local with ssh_password= from
baseos.conf (default "root").

TsuchiOS by @aoxzh - follow on X: https://x.com/aoxzh
"""


def log(msg):
    print(msg, flush=True)


def fail(msg):
    print("ERROR: " + msg, file=sys.stderr, flush=True)
    raise SystemExit(1)


def wsl_path(p):
    """Accept C:\\dir, E:, E:/dir, /mnt/e/dir and return a path this OS sees."""
    p = os.path.expanduser(str(p)).rstrip("\\/")
    if len(p) == 2 and p[1] == ":":
        p += "/"
    p = p.replace("\\", "/")
    if len(p) > 1 and p[1] == ":" and p[0].isalpha():
        drive = p[0].lower()
        if os.path.isdir("/mnt/" + drive):
            p = "/mnt/" + drive + p[2:]
    return p or "/"


def tree_size(path):
    total = 0
    for base, _dirs, files in os.walk(path):
        for f in files:
            try:
                total += os.path.getsize(os.path.join(base, f))
            except OSError:
                pass
    return total


def copy_item(src, dst):
    if not os.path.exists(src):
        return False
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    if os.path.isdir(dst):
        shutil.rmtree(dst)
    elif os.path.exists(dst):
        os.remove(dst)
    if os.path.isdir(src):
        shutil.copytree(src, dst)
    else:
        shutil.copy2(src, dst)
    return True


def build(src_root, out, with_runtime, with_wifi_conf=False):
    if not os.path.isfile(os.path.join(src_root, "tsuchi", "font.ttf")):
        fail("%s does not look like a tsuchi card (no tsuchi/font.ttf)" % src_root)
    # Rebuild from scratch: a previous --with-wifi-conf pack must not leak
    # credentials (or stale assets) into a distribution build.
    shutil.rmtree(out, ignore_errors=True)
    os.makedirs(out, exist_ok=True)

    missing = []
    for name in ASSET_ITEMS:
        s = os.path.join(src_root, "tsuchi", name)
        d = os.path.join(out, "tsuchi", name)
        if not copy_item(s, d):
            missing.append(name)

    # Open icon packs (Material / Phosphor / Lucide), built from pinned npm
    # releases by tools/icons/build_icon_packs.py. Licences travel with them.
    packs = os.path.join(ROOT, "work", "icon-packs", "icons", "packs")
    if os.path.isdir(packs):
        copy_item(packs, os.path.join(out, "tsuchi", "icons", "packs"))
    else:
        log("note: no icon packs (run tools/icons/build_icon_packs.py work/icon-packs in WSL)")

    # UI translations (lang/<code>.txt), chosen in Settings -> Language.
    copy_item(os.path.join(ROOT, "lang"), os.path.join(out, "tsuchi", "lang"))
    # Extra colour themes (themes/*.txt), after the two built-in ones.
    copy_item(os.path.join(ROOT, "themes"), os.path.join(out, "tsuchi", "themes"))
    # TsuchiOS in-game HUD: a transparent RetroArch overlay shipped with the
    # pack (play.sh enables it when a system has no bezel overlay).
    copy_item(os.path.join(ROOT, "assets", "ra"), os.path.join(out, "tsuchi", "ra"))
    # The boot logo's font (Lexend, OFL): the opening animation draws the
    # wordmark with it so it matches the bootloader picture pixel for pixel.
    copy_item(os.path.join(ROOT, "os", "assets", "boot.ttf"), os.path.join(out, "tsuchi", "boot.ttf"))

    for name in SYSTEM_FILES:
        s = os.path.join(SYSTEM_SRC, name)
        d = os.path.join(out, "System", name)
        if not os.path.isfile(s):
            fail("missing repo file: %s" % s)
        copy_item(s, d)

    # BaseOS rootfs patches travel with the pack so an update can be re-applied
    # from the card without a PC-side checkout.
    patch_src = os.path.join(TOOLS, "baseos", "patches")
    for name in sorted(os.listdir(patch_src)):
        if name.endswith(".sh"):
            copy_item(os.path.join(patch_src, name),
                      os.path.join(out, "System", "patches", name))
    copy_item(os.path.join(TOOLS, "baseos", "apply-patches.sh"),
              os.path.join(out, "System", "apply-patches.sh"))

    if os.path.isfile(BIN):
        copy_item(BIN, os.path.join(out, "System", "tsuchi"))
        binary_src = os.path.relpath(BIN, ROOT)
    elif os.path.isfile(os.path.join(src_root, "System", "tsuchi")):
        copy_item(os.path.join(src_root, "System", "tsuchi"),
                  os.path.join(out, "System", "tsuchi"))
        binary_src = os.path.join(src_root, "System", "tsuchi")
    else:
        fail("no tsuchi binary: build work/cross/tsuchi or pass a card with System/tsuchi")

    if with_wifi_conf:
        src_conf = os.path.join(src_root, "System", "wifi.conf")
        if os.path.isfile(src_conf):
            copy_item(src_conf, os.path.join(out, "System", "wifi.conf"))
            log("wifi.conf    : copied from %s (contains plain-text credentials)" % src_root)
        else:
            log("wifi.conf    : %s has no System/wifi.conf, skipped" % src_root)

    if with_runtime:
        s = os.path.join(src_root, "tsuchi", RUNTIME)
        if not copy_item(s, os.path.join(out, "tsuchi", RUNTIME)):
            log("note: no tsuchi/%s on %s; pack built without emulators" % (RUNTIME, src_root))
    elif os.path.isdir(os.path.join(out, "tsuchi", RUNTIME)):
        shutil.rmtree(os.path.join(out, "tsuchi", RUNTIME))

    with open(os.path.join(out, "README.txt"), "w", encoding="utf-8") as f:
        f.write(README)
    for f in ("launch_frontend.sh", "play.sh", "wifi-up.sh"):
        try:
            os.chmod(os.path.join(out, "System", f), 0o755)
        except OSError:
            pass

    size = tree_size(out)
    log("pack         : %s" % os.path.relpath(out, ROOT))
    log("binary       : %s (%d bytes)" % (binary_src, os.path.getsize(os.path.join(out, "System", "tsuchi"))))
    log("runtime      : %s" % ("tsuchi/" + RUNTIME if with_runtime and os.path.isdir(os.path.join(out, "tsuchi", RUNTIME)) else "not included"))
    log("size         : %.1f MB" % (size / 1048576.0))
    if missing:
        log("assets absent: %s" % ", ".join(missing))
    return out


def install(pack, target, apply):
    if not os.path.isdir(pack):
        fail("no pack at %s (run the build first)" % pack)
    if not os.path.isdir(target):
        fail("target card directory does not exist: %s" % target)
    target = os.path.abspath(target)
    plan = []
    for base, dirs, files in os.walk(pack):
        rel = os.path.relpath(base, pack)
        for f in files:
            src = os.path.join(base, f)
            dst = os.path.join(target, rel, f) if rel != "." else os.path.join(target, f)
            if rel == "System" and f == "wifi.conf":
                # Never overwrite credentials already on the target card.
                if os.path.exists(os.path.join(target, "System", "wifi.conf")):
                    continue
            plan.append((src, dst))
    plan.sort(key=lambda x: x[1])

    # Credentials and user data on the target are never replaced by the pack.
    preserved = []
    for rel in ("System/wifi.conf", "baseos.conf", "tsuchi/index.cache"):
        p = os.path.join(target, rel)
        if os.path.exists(p):
            preserved.append(rel)

    log("install      : %d files -> %s%s" % (len(plan), target, "" if apply else "  (dry run, use --apply)"))
    if preserved:
        log("preserved    : %s" % ", ".join(preserved))
    for src, dst in plan:
        rel = os.path.relpath(dst, target)
        if not apply:
            log("  copy %s" % rel)
            continue
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        shutil.copy2(src, dst)
    if apply:
        log("installed    : %.1f MB" % (tree_size(os.path.join(target, "tsuchi")) / 1048576.0))
    return plan


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--from", dest="src", default=None, help="card/dir with tsuchi assets")
    ap.add_argument("--out", default=DIST, help="pack output directory (default work/dist/tsuchi)")
    ap.add_argument("--no-runtime", action="store_true", help="do not include tsuchi/minui (saves ~45 MB)")
    ap.add_argument("--with-wifi-conf", action="store_true",
                    help="also copy System/wifi.conf from the source card (own migration only)")
    ap.add_argument("--install", metavar="CARD", help="copy the finished pack to this card root")
    ap.add_argument("--no-build", action="store_true", help="install the pack already in --out (skip assembling)")
    ap.add_argument("--apply", action="store_true", help="really write to the card (default dry run)")
    args = ap.parse_args()

    src = wsl_path(args.src) if args.src else None
    out = wsl_path(args.out)
    if args.no_build:
        if not os.path.isdir(out):
            fail("no pack at %s (drop --no-build or run a build first)" % out)
        log("pack         : %s (existing, not rebuilt)" % os.path.relpath(out, ROOT))
    else:
        if not src:
            fail("--from is required (a card or a directory with tsuchi/font.ttf)")
        if not os.path.isdir(src):
            fail("source card not found: %s" % src)
        build(src, out, not args.no_runtime, args.with_wifi_conf)
    if args.install:
        install(out, wsl_path(args.install), args.apply)
    return 0


if __name__ == "__main__":
    sys.exit(main())
