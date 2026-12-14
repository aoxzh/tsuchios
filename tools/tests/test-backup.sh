#!/bin/sh
# osctl backup/restore against a private root. No device, qemu, or root.
# OSCTL_ROOT keeps the test off the real /data.
set -eu
R=$(cd "$(dirname "$0")/../.." && pwd)
OSCTL=$R/os/overlay/usr/bin/osctl
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT

fail() { echo "FAIL: $*"; exit 1; }

mkdir -p "$T/data/tsuchi/wifi" "$T/data/ssh" "$T/data/os" "$T/mnt/sdcard/Saves" "$T/outside"
printf 'sleep_after=15\n' > "$T/data/tsuchi/system.conf"
printf 'EMBS-settings' > "$T/data/tsuchi/settings.bin"
printf '动作\t/rom/a.gba\n' > "$T/data/tsuchi/collections.txt"
printf 'network={ssid="home" psk="secret"}\n' > "$T/data/tsuchi/wifi/wpa_supplicant.conf"
printf 'input_player1_a = "a"\n' > "$T/data/tsuchi/retroarch-override.cfg"
printf '1\t/rom/a.gba\n' > "$T/data/tsuchi/game-gov.txt"
printf '/rom/a.gba\n' > "$T/data/tsuchi/history.txt"
printf 'ssh-ed25519 AAAA test\n' > "$T/data/ssh/authorized_keys"
printf 'off\n' > "$T/data/os/ssh.off"
printf 'note\n' > "$T/data/os/keep.txt"
printf 'launcher log\n' > "$T/data/tsuchi/tsuchi.log"
printf 'display log\n' > "$T/data/tsuchi/display.log"
printf 'cache\n' > "$T/data/tsuchi/index.cache"
printf 'partial\n' > "$T/data/tsuchi/settings.bin.tmp"
printf 'catalog\n' > "$T/data/tsuchi/theme-catalog.json"
printf 'boot\n' > "$T/data/os/boot.log"
printf 'agent\n' > "$T/data/os/agent.log"
ln -s /etc/passwd "$T/data/tsuchi/leak"
ln -s "$T/outside" "$T/data/tsuchi/linked"
printf 'secret\n' > "$T/outside/secret"
printf 'state\n' > "$T/mnt/sdcard/Saves/My Game.state"

if OSCTL_ROOT="/tmp/../tmp" sh "$OSCTL" backup >/dev/null 2>"$T/err"; then
	fail "accepted OSCTL_ROOT with .."
fi
grep -q 'must not contain' "$T/err" || fail "OSCTL_ROOT ..: $(cat "$T/err")"
if OSCTL_ROOT="$T/missing" sh "$OSCTL" backup >/dev/null 2>"$T/err"; then
	fail "accepted missing OSCTL_ROOT"
fi

OSCTL_ROOT="$T" sh "$OSCTL" backup > "$T/out.json" || fail "backup rc"
python3 - "$T/out.json" <<'PY'
import json, sys, tarfile
d = json.load(open(sys.argv[1]))
assert d["items"] == 10, d
names = tarfile.open(d["file"]).getnames()
norm = [n[2:] if n.startswith("./") else n for n in names]
need = [
    "data/tsuchi/system.conf",
    "data/tsuchi/settings.bin",
    "data/tsuchi/collections.txt",
    "data/tsuchi/wifi/wpa_supplicant.conf",
    "data/tsuchi/retroarch-override.cfg",
    "data/tsuchi/game-gov.txt",
    "data/tsuchi/history.txt",
    "data/ssh/authorized_keys",
    "data/os/ssh.off",
    "data/os/keep.txt",
]
for n in need:
    assert n in norm, (n, norm)
banned = ("tsuchi.log", "display.log", "index.cache", "settings.bin.tmp",
          "theme-catalog.json", "boot.log", "agent.log", "leak", "secret",
          "mnt/sdcard/Saves")
blob = "\n".join(norm)
for n in banned:
    assert n not in blob, (n, norm)
open(sys.argv[1] + ".file", "w").write(d["file"])
PY
echo "ok backup contents"

file=$(cat "$T/out.json.file")
rm -f "$T/data/tsuchi/system.conf" "$T/data/tsuchi/collections.txt" "$T/data/os/keep.txt"
OSCTL_ROOT="$T" sh "$OSCTL" restore "$file" >/dev/null || fail "restore rc"
grep -qx 'sleep_after=15' "$T/data/tsuchi/system.conf" || fail "system.conf not restored"
grep -q '动作' "$T/data/tsuchi/collections.txt" || fail "collections not restored"
grep -qx 'note' "$T/data/os/keep.txt" || fail "os note not restored"
echo "ok restore"

OSCTL_ROOT="$T" sh "$OSCTL" backup --saves > "$T/saves.json" || fail "backup --saves"
python3 - "$T/saves.json" <<'PY'
import json, sys, tarfile
d = json.load(open(sys.argv[1]))
assert d["items"] == 11, d
names = [n[2:] if n.startswith("./") else n for n in tarfile.open(d["file"]).getnames()]
assert "mnt/sdcard/Saves/My Game.state" in names, names
PY
rm -f "$T/mnt/sdcard/Saves/My Game.state"
sfile=$(python3 -c 'import json,sys; print(json.load(open(sys.argv[1]))["file"])' "$T/saves.json")
OSCTL_ROOT="$T" sh "$OSCTL" restore "$sfile" >/dev/null || fail "restore saves"
grep -qx 'state' "$T/mnt/sdcard/Saves/My Game.state" || fail "spaced save was not restored"
echo "ok backup/restore --saves"

OSCTL_ROOT="$T" sh "$OSCTL" backup - > "$T/stream.tgz" || fail "backup -"
tar -tzf "$T/stream.tgz" | grep -q 'data/tsuchi/system.conf' || fail "stdout archive"
echo "ok backup to stdout"

python3 - "$T" <<'PY'
import io, sys, tarfile
t = sys.argv[1]
for name, member in (("etc", "etc/passwd"), ("dotdot", "data/tsuchi/../../x-escaped")):
    with tarfile.open("%s/evil-%s.tgz" % (t, name), "w:gz") as tf:
        info = tarfile.TarInfo(member)
        data = b"x\n"
        info.size = len(data)
        tf.addfile(info, io.BytesIO(data))
with tarfile.open("%s/evil-link.tgz" % t, "w:gz") as tf:
    link = tarfile.TarInfo("data/tsuchi/x")
    link.type = tarfile.SYMTYPE
    link.linkname = t + "/outside"
    tf.addfile(link)
PY
for e in etc dotdot link; do
	if OSCTL_ROOT="$T" sh "$OSCTL" restore "$T/evil-$e.tgz" >/dev/null 2>"$T/err"; then
		fail "accepted evil-$e"
	fi
	grep -q refusing "$T/err" || fail "evil-$e: $(cat "$T/err")"
done
[ ! -e "$T/x-escaped" ] || fail "../ member was written"
[ ! -e "$T/outside/pwned" ] || fail "write through a link member"
[ ! -L "$T/data/tsuchi/x" ] || fail "link member was extracted"
echo "ok restore refuses paths outside the roots"

empty=$(mktemp -d)
mkdir -p "$empty/mnt/sdcard"
if OSCTL_ROOT="$empty" sh "$OSCTL" backup >/dev/null 2>"$T/err"; then
	fail "backed up an empty root"
fi
grep -q 'nothing to back up' "$T/err" || fail "empty: $(cat "$T/err")"
rm -rf "$empty"
echo "ok empty root"
echo "PASS test-backup"
