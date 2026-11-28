#!/usr/bin/env python3
"""Deploy a built Tsuchi to the H700. Dry-run unless --go is given.

What gets deployed (all uploads are staged as *.new, md5-verified, then renamed):
  work/build_check/tsuchi          -> /mnt/data/tsuchi/tsuchi      (backup: tsuchi.prev)
  assets/appicons/*.png           -> /mnt/sdcard/tsuchi/icons/
  tools/tsuchi_guard.sh            -> /mnt/data/tsuchi/tsuchi_guard.sh (backup: .prev)

Why a reboot is required:
  tsuchi_guard.sh starts tsuchi and watches its heartbeat. The running guard/tsuchi
  pair cannot be safely killed: killing tsuchi with rc != 0 makes the guard write
  /mnt/sdcard/tsuchi/stock and reboot into the stock launcher, and killing the
  guard leaves the boot chain in an undefined state. Deploying only replaces
  files on disk; the running process keeps the old code. After --go, reboot
  (optionally with --reboot) so the guard starts the new binary.

Safety:
  * Default is dry-run. Nothing is uploaded or changed without --go.
  * The live tsuchi/guard are never killed.
  * /mnt/sdcard/tsuchi/stock is never touched. If it exists, --go refuses to
    continue unless --force is passed, because the guard will boot stock.
  * On failure the old tsuchi stays in place (tsuchi is renamed last).

Usage:
  python tools/deploy_tsuchi.py                 # show plan + device state
  python tools/deploy_tsuchi.py --go            # deploy files, no reboot
  python tools/deploy_tsuchi.py --go --reboot   # deploy, then reboot
  python tools/deploy_tsuchi.py --go --skip-icons
"""

from __future__ import annotations

import argparse
import hashlib
import os
import shlex
import struct
import sys

TOOLS = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(TOOLS)
sys.path.insert(0, TOOLS)

import devssh  # noqa: E402

WORK = os.path.join(ROOT, "work", "build_check")
DEFAULT_BINARY = os.path.join(WORK, "tsuchi")
DEFAULT_ICONS = os.path.join(ROOT, "assets", "appicons")
DEFAULT_SFX = os.path.join(ROOT, "assets", "sfx")
DEFAULT_GUARD = os.path.join(TOOLS, "tsuchi_guard.sh")

REMOTE_TSUCHI = "/mnt/data/tsuchi/tsuchi"
REMOTE_TSUCHI_PREV = REMOTE_TSUCHI + ".prev"
REMOTE_GUARD = "/mnt/data/tsuchi/tsuchi_guard.sh"
REMOTE_ICONS = "/mnt/sdcard/tsuchi/icons"
REMOTE_SFX = "/mnt/sdcard/tsuchi/sfx"
REMOTE_SD_STOCK = "/mnt/sdcard/tsuchi/stock"
REMOTE_DATA_STOCK = "/mnt/data/tsuchi/stock"


def log(msg=""):
    print(msg, flush=True)


def fail(msg):
    print("ERROR: " + msg, file=sys.stderr, flush=True)
    raise SystemExit(1)


def q(path):
    return shlex.quote(path)


def md5_file(path):
    h = hashlib.md5()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def ssh(cmd, timeout=120):
    return devssh.run(cmd, timeout=timeout)


def remote_md5(path):
    rc, out, err = ssh("md5sum %s 2>/dev/null" % q(path), timeout=30)
    if rc != 0:
        return None
    parts = out.split()
    return parts[0] if parts else None


def remote_exists(path):
    rc, _, _ = ssh("test -e %s" % q(path), timeout=30)
    return rc == 0


def elf_info(path):
    """Return (class, machine) from the ELF header, or None."""
    with open(path, "rb") as f:
        head = f.read(20)
    if len(head) < 20 or head[:4] != b"\x7fELF":
        return None
    return head[4], struct.unpack("<H", head[18:20])[0]


def fmt_size(n):
    if n is None:
        return "?"
    return "%d bytes (%.2f MB)" % (n, n / 1048576.0)


def print_device_state():
    log("[device] read-only preflight")
    rc, out, err = ssh("date -Ins; uname -m", timeout=30)
    if rc != 0:
        fail("device unreachable: %s" % (err or out).strip())
    for line in out.strip().splitlines():
        log("  " + line)

    rc, out, _ = ssh(
        "file %s 2>&1; stat -c '%%s' %s 2>/dev/null; md5sum %s 2>/dev/null"
        % (q(REMOTE_TSUCHI), q(REMOTE_TSUCHI), q(REMOTE_TSUCHI)),
        timeout=30,
    )
    if out.strip():
        for line in out.strip().splitlines():
            log("  tsuchi: " + line)

    rc, out, _ = ssh(
        "for p in %s %s; do if [ -e \"$p\" ]; then echo \"present $p\"; "
        "else echo \"absent  $p\"; fi; done"
        % (q(REMOTE_SD_STOCK), q(REMOTE_DATA_STOCK)),
        timeout=30,
    )
    stock = False
    for line in out.strip().splitlines():
        log("  stock: " + line)
        if line.startswith("present"):
            stock = True

    rc, out, _ = ssh(
        "if grep -q tsuchi_guard /mnt/vendor/ctrl/dmenu_ln 2>/dev/null; then "
        "echo patched; else echo NOT-patched; fi",
        timeout=30,
    )
    patched = out.strip() == "patched"
    log("  dmenu_ln: %s" % out.strip())

    rc, out, _ = ssh(
        "ps -ef 2>/dev/null | grep -E 'tsuchi|dmenu' | grep -v grep || true",
        timeout=30,
    )
    if out.strip():
        log("  running (DO NOT kill):")
        for line in out.strip().splitlines():
            log("    " + line)
    else:
        log("  running: none")

    rc, out, _ = ssh("df -h /mnt/data /mnt/sdcard 2>/dev/null | tail -n +2", timeout=30)
    for line in out.strip().splitlines():
        log("  disk: " + line)

    return {"stock": stock, "patched": patched}


def plan(label, local, remote, mode, backup=None, note=""):
    size = os.path.getsize(local)
    digest = md5_file(local)
    log("  %-16s %s" % (label, os.path.relpath(local, ROOT)))
    log("  %-16s -> %s  (%s)" % ("", remote, fmt_size(size)))
    log("  %-16s md5 %s%s" % ("", digest, ("  " + note) if note else ""))
    if backup:
        log("  %-16s backup: %s" % ("", backup))
    return {
        "label": label,
        "local": local,
        "remote": remote,
        "mode": mode,
        "backup": backup,
        "size": size,
        "md5": digest,
    }


class DeployError(Exception):
    pass


class Deployer:
    def __init__(self):
        self.staged = []

    def chmod(self, path, mode):
        rc, out, err = ssh("chmod %s %s" % (mode, q(path)), timeout=30)
        if rc == 0:
            return
        # /mnt/sdcard is a FAT/exFAT volume: modes are cosmetic there, so a
        # chmod failure must not abort an otherwise valid asset upload.
        if path.startswith("/mnt/sdcard/"):
            log("    warning: chmod %s on %s failed (ignored on SD)" % (mode, path))
            return
        raise DeployError("chmod %s failed: %s" % (path, (err or out).strip()))

    def stage(self, local, final, mode):
        tmp = final + ".new"
        self.staged.append(tmp)
        log("  uploading %s -> %s" % (os.path.relpath(local, ROOT), tmp))
        devssh.put(local, tmp)
        self.chmod(tmp, mode)
        local_hash = md5_file(local)
        remote_hash = remote_md5(tmp)
        if remote_hash != local_hash:
            raise DeployError(
                "md5 mismatch for %s: local %s remote %s"
                % (tmp, local_hash, remote_hash)
            )
        log("    md5 ok %s" % local_hash)
        return tmp, local_hash

    def commit(self, tmp, final, mode, backup=None, expected_md5=None):
        if backup and remote_exists(final):
            rc, out, err = ssh("cp -a %s %s" % (q(final), q(backup)), timeout=60)
            if rc != 0:
                raise DeployError("backup %s failed: %s" % (backup, (err or out).strip()))
            log("  backed up %s -> %s" % (final, backup))
        rc, out, err = ssh("mv -f %s %s" % (q(tmp), q(final)), timeout=60)
        if rc != 0:
            raise DeployError("install %s failed: %s" % (final, (err or out).strip()))
        self.chmod(final, mode)
        if expected_md5 and remote_md5(final) != expected_md5:
            raise DeployError("installed md5 mismatch for %s" % final)
        log("  installed %s (mode %s)" % (final, mode))

    def cleanup(self):
        for tmp in self.staged:
            try:
                ssh("rm -f %s" % q(tmp), timeout=20)
            except Exception:
                pass


def main():
    ap = argparse.ArgumentParser(
        description="Deploy a built Tsuchi to the H700 (dry-run by default).",
        epilog=(
            "The running tsuchi_guard/tsuchi pair is never killed. The guard cannot "
            "be safely killed because a non-zero tsuchi exit makes it set the SD "
            "stock flag and reboot. Files are replaced on disk only; reboot after "
            "deploy so the guard starts the new binary. --reboot is only honoured "
            "together with --go."
        ),
    )
    ap.add_argument("--go", action="store_true", help="actually upload and install")
    ap.add_argument("--reboot", action="store_true",
                    help="reboot after a successful --go deploy")
    ap.add_argument("--force", action="store_true",
                    help="deploy even if the SD stock flag is present (not recommended)")
    ap.add_argument("--binary", default=DEFAULT_BINARY,
                    help="32-bit ARM launcher to deploy (default: work/build_check/tsuchi)")
    ap.add_argument("--icons", default=DEFAULT_ICONS,
                    help="icon directory (default: assets/appicons)")
    ap.add_argument("--sfx", default=DEFAULT_SFX,
                    help="sound-effect directory (default: assets/sfx)")
    ap.add_argument("--guard", default=DEFAULT_GUARD,
                    help="guard script (default: tools/tsuchi_guard.sh)")
    ap.add_argument("--skip-icons", action="store_true")
    ap.add_argument("--skip-sfx", action="store_true")
    ap.add_argument("--skip-guard", action="store_true")
    args = ap.parse_args()

    mode = "EXECUTE (--go)" if args.go else "DRY RUN (add --go to apply)"
    log("Tsuchi deploy - %s" % mode)
    log("=" * 60)

    if not os.path.isfile(args.binary):
        fail("missing binary %s; run: python tools/build_tsuchi.py" % args.binary)
    info = elf_info(args.binary)
    if info is None or info[0] != 1 or info[1] != 40:
        fail("%s is not a 32-bit ARM ELF (class=%s machine=%s); refusing to deploy"
             % (args.binary, info[0] if info else "?", info[1] if info else "?"))
    log("local binary: %s" % os.path.relpath(args.binary, ROOT))
    log("  ELF 32-bit ARM (EM_ARM), %s" % fmt_size(os.path.getsize(args.binary)))

    log("")
    state = print_device_state()
    stock, patched = state["stock"], state["patched"]
    log("")

    if stock:
        log("WARNING: stock flag is present (%s or %s)." % (REMOTE_SD_STOCK, REMOTE_DATA_STOCK))
        log("         The guard will boot the stock launcher, not the new tsuchi.")
        log("         This script does not touch the flag.")
    if not patched:
        log("WARNING: dmenu_ln does not reference tsuchi_guard; run tools/install_tsuchi.sh")
        log("         (deploy would only copy files, the launcher would not be started).")

    items = []
    log("Plan:")
    items.append(plan("launcher", args.binary, REMOTE_TSUCHI, "755",
                      backup=REMOTE_TSUCHI_PREV))

    icons = []
    if not args.skip_icons:
        if os.path.isdir(args.icons):
            icons = sorted(
                os.path.join(args.icons, n) for n in os.listdir(args.icons)
                if n.lower().endswith(".png")
            )
            total = sum(os.path.getsize(p) for p in icons)
            log("  icons           %d PNG -> %s (%s)"
                % (len(icons), REMOTE_ICONS, fmt_size(total)))
            for icon in icons:
                log("    %-24s md5 %s" % (os.path.basename(icon), md5_file(icon)))
        else:
            log("  icons           (skipped: %s not found)" % os.path.relpath(args.icons, ROOT))

    if not args.skip_guard and os.path.isfile(args.guard):
        # guard is replaced before tsuchi so a failed deploy never leaves a new
        # launcher paired with a missing/old guard.
        items.append(plan("guard", args.guard, REMOTE_GUARD, "755",
                          backup=REMOTE_GUARD + ".prev"))

    sfx = []
    if not args.skip_sfx:
        if os.path.isdir(args.sfx):
            sfx = sorted(os.path.join(args.sfx, n) for n in os.listdir(args.sfx)
                         if n.lower().endswith(".wav"))
            total = sum(os.path.getsize(p) for p in sfx)
            log("  sfx             %d WAV -> %s (%s)"
                % (len(sfx), REMOTE_SFX, fmt_size(total)))
        else:
            log("  sfx             (skipped: %s not found)" % os.path.relpath(args.sfx, ROOT))

    if not args.go:
        log("")
        log("DRY RUN: nothing uploaded, nothing changed.")
        log("Risks:")
        log("  * the running guard/tsuchi pair is not touched; files take effect on reboot")
        log("  * a broken new tsuchi makes the guard set %s and reboot to stock" % REMOTE_SD_STOCK)
        log("  * recovery: restore %s -> tsuchi and remove the SD stock flag, then reboot"
            % REMOTE_TSUCHI_PREV)
        log("Run again with --go to deploy, optionally --go --reboot.")
        return

    if stock and not args.force:
        fail("stock flag present; refusing --go (pass --force to override)")

    log("")
    log("Deploying (live processes stay untouched):")
    deployer = Deployer()
    try:
        rc, _, _ = ssh("mkdir -p /mnt/data/tsuchi %s %s" % (q(REMOTE_ICONS), q(REMOTE_SFX)), timeout=30)
        if rc != 0:
            raise DeployError("cannot create remote directories")

        # Stage everything first; the live tsuchi is renamed last.
        staged = {}
        for item in items:
            staged[item["remote"]] = deployer.stage(
                item["local"], item["remote"], item["mode"])

        staged_icons = []
        for icon in icons:
            final = REMOTE_ICONS + "/" + os.path.basename(icon)
            tmp, digest = deployer.stage(icon, final, "644")
            staged_icons.append((tmp, final, digest))

        staged_sfx = []
        for s in sfx:
            final = REMOTE_SFX + "/" + os.path.basename(s)
            tmp, digest = deployer.stage(s, final, "644")
            staged_sfx.append((tmp, final, digest))

        # Commit the guard before the launcher.
        for item in items:
            if item["remote"] == REMOTE_TSUCHI:
                continue
            tmp, digest = staged[item["remote"]]
            deployer.commit(tmp, item["remote"], item["mode"], item["backup"], digest)

        for tmp, final, digest in staged_icons:
            deployer.commit(tmp, final, "644", None, digest)
        if staged_icons:
            log("  installed %d icons to %s" % (len(staged_icons), REMOTE_ICONS))

        for tmp, final, digest in staged_sfx:
            deployer.commit(tmp, final, "644", None, digest)
        if staged_sfx:
            log("  installed %d sound effects to %s" % (len(staged_sfx), REMOTE_SFX))

        # Launcher last: backup old binary and atomically replace it.
        for item in items:
            if item["remote"] == REMOTE_TSUCHI:
                tmp, digest = staged[item["remote"]]
                deployer.commit(tmp, REMOTE_TSUCHI, item["mode"],
                                item["backup"], digest)

        ssh("sync", timeout=60)
        log("")
        log("Deploy complete. Files on disk are new; the running tsuchi is still the")
        log("old process because the guard must not be killed.")
        log("Reboot required so tsuchi_guard.sh starts the new binary. Do not kill")
        log("tsuchi or the guard manually.")
        log("If the new binary fails to draw, the guard will set %s and reboot to"
            % REMOTE_SD_STOCK)
        log("stock. Recover over SSH: restore %s and remove the stock flag."
            % REMOTE_TSUCHI_PREV)
    except Exception as exc:
        deployer.cleanup()
        fail("deploy aborted: %s" % exc)

    if args.reboot:
        log("")
        log("Rebooting now (--reboot)...")
        try:
            ssh("sync; reboot", timeout=15)
        except Exception as exc:
            log("reboot command sent (connection closed: %s)" % exc)
        log("SSH will drop; wait for the device to boot, then check the tsuchi log.")
    else:
        log("No reboot performed. Run 'python tools/deploy_tsuchi.py --go --reboot'")
        log("or reboot manually when ready.")


if __name__ == "__main__":
    main()
