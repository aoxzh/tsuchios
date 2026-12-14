#!/bin/sh
# osctl under the image's own BusyBox (static aarch64, run through qemu-user),
# in a private mount namespace with a fake /data and games card. Needs root,
# qemu-aarch64 + binfmt, and work/tools/busybox from build-tools.sh.
#
#   sh os/tests/osctl-busybox-test.sh [path/to/busybox]
set -eu
HERE=$(cd "$(dirname "$0")/.." && pwd)
BB=${1:-${BUSYBOX:-$HERE/work/tools/busybox}}
[ -x "$BB" ] || { echo "SKIP: no busybox at $BB (build-tools.sh)"; exit 0; }
[ "$(id -u)" = 0 ] || { echo "need root (mount namespace)"; exit 1; }
OSCTL=$HERE/overlay/usr/bin/osctl

T=$(mktemp -d)
mkdir -p "$T/bin" "$T/data/tsuchi" "$T/data/ssh" "$T/data/os" "$T/sdcard"
cp "$BB" "$T/bin/busybox"
for a in $("$BB" --list); do ln -sf busybox "$T/bin/$a"; done
printf 'EMBS-settings' > "$T/data/tsuchi/settings.bin"
printf '/mnt/sdcard/Roms/GBA/a.gba\n' > "$T/data/tsuchi/history.txt"
printf '120\t2\t/mnt/sdcard/Roms/GBA/a.gba\n' > "$T/data/tsuchi/playtime.txt"
printf 'ssh-ed25519 AAAA test\n' > "$T/data/ssh/authorized_keys"
: > "$T/data/os/ssh.off"
: > "$T/data/tsuchi/tsuchi.log"            # not part of a backup
printf 'sleep_after=15\n' > "$T/data/tsuchi/system.conf"
printf '动作\t/rom/a.gba\n' > "$T/data/tsuchi/collections.txt"
mkdir -p "$T/data/tsuchi/wifi"
printf 'network={ssid="home"}\n' > "$T/data/tsuchi/wifi/wpa_supplicant.conf"
printf 'input_player1_a = "a"\n' > "$T/data/tsuchi/retroarch-override.cfg"
printf 'log\n' > "$T/data/tsuchi/display.log"
printf 'cache\n' > "$T/data/tsuchi/index.cache"
printf 'boot\n' > "$T/data/os/boot.log"
ln -s /etc/passwd "$T/data/tsuchi/leak"
# fake launcher / tsuchi-ctl: osctl's command wiring only (data logic has its own test)
cat > "$T/bin/fake-tsuchi" <<'EOF'
#!/bin/sh
case "$1" in
--get) echo '{"sleep_after":15,"cpu":1,"ab_swap":0}' ;;
--set) [ "$2" = "sleep_after=30" ] || exit 2 ;;
--collection-list) printf '动作\t2\nRPG\t1\n' ;;
--collection-add) printf '%s\n' "$2" ;;
--collection-toggle) printf 'added\t%s\n' "$2" ;;
--collection-remove) printf 'removed\t%s\n' "$2" ;;
--ra-cmd)
	case "$2" in
	status) echo '{"running":false,"pid":0,"port":false}' ;;
	*) echo "{\"ok\":true,\"action\":\"$2\"}" ;;
	esac ;;
--savesend) echo '{"ok":true,"message":"sent"}' ;;
*) exit 2 ;;
esac
EOF
chmod +x "$T/bin/fake-tsuchi"
cat > "$T/bin/check_ai.py" <<'PY'
import json, sys
d = json.load(open(sys.argv[1]))
assert d["ssh"]["user"] == "root"
assert d["mcp"]["transport"] == "ssh"
assert d["help"]["tool"] == "osctl"
PY
cat > "$T/bin/check_settings.py" <<'PY'
import json, sys
d = json.load(sys.stdin)
assert d["system"]["sleep_after"] == 15
PY
# hostile archives: a path outside the roots, and one that climbs out with ../
python3 -I - "$T" <<'PY'
import io, sys, tarfile
t = sys.argv[1]
for name, member in (("etc", "etc/passwd"), ("dotdot", "data/tsuchi/../../x-escaped")):
    with tarfile.open("%s/evil-%s.tgz" % (t, name), "w:gz") as tf:
        info = tarfile.TarInfo(member); data = b"x\n"; info.size = len(data)
        tf.addfile(info, io.BytesIO(data))
# a link member inside the roots that would redirect the next member outside
with tarfile.open("%s/evil-link.tgz" % t, "w:gz") as tf:
    l = tarfile.TarInfo("data/tsuchi/x"); l.type = tarfile.SYMTYPE; l.linkname = t + "/outside"
    tf.addfile(l)
    info = tarfile.TarInfo("data/tsuchi/x/pwned"); data = b"x\n"; info.size = len(data)
    tf.addfile(info, io.BytesIO(data))
PY

unshare -m --propagation private sh -eu -c '
T=$1 OSCTL=$2
mkdir -p /data /mnt/sdcard
mount --bind "$T/data" /data
mount -t tmpfs tmpfs /mnt/sdcard
export PATH="$T/bin"
export TSUCHI_BIN="$T/bin/fake-tsuchi"
fail() { echo "FAIL: $*"; exit 1; }
osctl() { busybox sh "$OSCTL" "$@"; }

mkdir -p /mnt/sdcard/Saves /mnt/sdcard/apps/Demo /mnt/sdcard/Emus/h700
printf 'state\n' > /mnt/sdcard/Saves/a.state
: > /mnt/sdcard/apps/Demo/launch.sh
: > /mnt/sdcard/Emus/h700/fceumm_libretro.so
out=$(osctl backup) || fail "backup rc=$?"
echo "$out" | grep -q "\"items\":9" || fail "backup items: $out"
f=$(echo "$out" | sed "s/.*\"file\":\"\([^\"]*\)\".*/\1/")
[ -s "$f" ] || fail "no archive $f"
tar -tzf "$f" | grep -q tsuchi.log && fail "log leaked into backup"
tar -tzf "$f" | grep -q display.log && fail "display log leaked into backup"
tar -tzf "$f" | grep -q index.cache && fail "scan cache leaked into backup"
tar -tzf "$f" | grep -q boot.log && fail "boot log leaked into backup"
tar -tzf "$f" | grep -q leak && fail "symlink leaked into backup"
tar -tzf "$f" | grep -q 'system.conf' || fail "system.conf missing"
tar -tzf "$f" | grep -q 'collections.txt' || fail "collections missing"
tar -tzf "$f" | grep -q 'wpa_supplicant.conf' || fail "wifi missing"
tar -tzf "$f" | grep -q 'retroarch-override.cfg' || fail "button map missing"
tar -tzf "$f" | grep -q 'mnt/sdcard/Saves' && fail "saves leaked into ordinary backup"
echo "ok backup -> $f"

out=$(osctl backup --saves) || fail "backup --saves rc=$?"
echo "$out" | grep -q "\"items\":10" || fail "backup --saves items: $out"
fs=$(echo "$out" | sed "s/.*\"file\":\"\([^\"]*\)\".*/\1/")
tar -tzf "$fs" | grep -q 'mnt/sdcard/Saves/a.state' || fail "saves missing from --saves backup"
rm -f /mnt/sdcard/Saves/a.state
osctl restore "$fs" >/dev/null || fail "restore --saves rc"
[ -f /mnt/sdcard/Saves/a.state ] || fail "save state was not restored"
echo "ok backup/restore --saves"

osctl backup - > "$T/stream.tgz" && tar -tzf "$T/stream.tgz" | grep -q data/tsuchi/playtime.txt || fail "backup -"
echo "ok backup to stdout"

rm -f /data/tsuchi/history.txt /data/tsuchi/playtime.txt /data/tsuchi/system.conf /data/os/ssh.off
osctl restore "$f" >/dev/null || fail "restore rc"
grep -q a.gba /data/tsuchi/history.txt && [ -e /data/os/ssh.off ] || fail "restore content"
grep -qx 'sleep_after=15' /data/tsuchi/system.conf || fail "system.conf was not restored"
osctl restore - < "$T/stream.tgz" >/dev/null || fail "restore -"
echo "ok restore (file and stdin)"

mkdir -p "$T/outside"
for e in etc dotdot link; do
	if osctl restore "$T/evil-$e.tgz" 2>"$T/err"; then fail "accepted evil-$e"; fi
	grep -q refusing "$T/err" || fail "evil-$e: $(cat "$T/err")"
done
[ ! -e "$T/x-escaped" ] || fail "../ member was written"
[ ! -e "$T/outside/pwned" ] || fail "write through a link member"
[ ! -L /data/tsuchi/x ] || fail "link member was extracted"
echo "ok restore refuses paths outside the roots"

rc=0; osctl restore 2>/dev/null || rc=$?; [ $rc -eq 2 ] || fail "usage exit code $rc"
osctl help --json | grep -q "\"usage\":\"backup" || fail "help lists backup"
for c in "help --json" info cards doctor; do
	# shellcheck disable=SC2086
	osctl $c > "$T/out.json" 2>"$T/err" || [ $? -eq 1 ] || fail "osctl $c rc"
	/usr/bin/python3 -I -c "import json,sys; json.load(open(sys.argv[1]))" "$T/out.json" ||
		fail "osctl $c is not JSON: $(head -c 300 "$T/out.json")"
done
echo "ok help/info/cards/doctor print valid JSON under BusyBox"
echo "ok help / usage"

osctl ai > "$T/ai.json" || fail "osctl ai"
/usr/bin/python3 -I "$T/bin/check_ai.py" "$T/ai.json" ||
	fail "ai manifest: $(head -c 300 "$T/ai.json")"
[ "$(osctl settings get sleep_after)" = 15 ] || fail "settings get key"
osctl settings | /usr/bin/python3 -I "$T/bin/check_settings.py" || fail "settings get all"
osctl settings set sleep_after 30 >/dev/null || fail "settings set"
osctl settings set bogus 1 >/dev/null 2>&1 && fail "settings accepted unknown key"
got=$(osctl collections list | head -n1)
[ "$got" = "$(printf "动作\t2")" ] || fail "collections list: [$got]"
osctl collections toggle 动作 /rom/a.nes | grep -qx "$(printf "added\t动作")" || fail "collections toggle"
osctl collections remove 动作 /rom/a.nes | grep -qx "$(printf "removed\t动作")" || fail "collections remove"
[ "$(osctl power status)" = awake ] || fail "power status"
osctl game status > "$T/game.json" 2>"$T/err" || fail "game status: $(cat "$T/err")"
grep -q running "$T/game.json" || fail "game status JSON: $(cat "$T/game.json")"
grep -q false "$T/game.json" || fail "game status not idle: $(cat "$T/game.json")"
osctl game save > "$T/game.json" 2>"$T/err" || fail "game save: $(cat "$T/err")"
grep -q ok "$T/game.json" || fail "game save JSON: $(cat "$T/game.json")"
grep -q save "$T/game.json" || fail "game save action: $(cat "$T/game.json")"
osctl save peer 10.0.0.2:8788 >/dev/null || fail "save peer"
[ "$(cat /data/tsuchi/save-peer.txt)" = 10.0.0.2:8788 ] || fail "peer file"
osctl save pc 10.0.0.3:8788 >/dev/null || fail "save pc"
[ "$(cat /data/tsuchi/save-pc.txt)" = 10.0.0.3:8788 ] || fail "pc file"
osctl save status > "$T/save.json" || fail "save status"
grep -q 10.0.0.2:8788 "$T/save.json" || fail "save status peer: $(cat "$T/save.json")"
grep -q 10.0.0.3:8788 "$T/save.json" || fail "save status pc: $(cat "$T/save.json")"
grep -q running "$T/save.json" || fail "save status json: $(cat "$T/save.json")"
osctl save send 10.0.0.2:8788 /mnt/sdcard/Saves/a.state > "$T/send.json" || fail "save send"
grep -q ok "$T/send.json" || fail "save send json: $(cat "$T/send.json")"
[ "$(osctl apps)" = "$(printf "Demo\t/mnt/sdcard/apps/Demo/launch.sh")" ] || fail "apps"
[ "$(osctl cores)" = "fceumm_libretro.so" ] || fail "cores"
echo "ok ai/settings/collections/power/game/apps/cores"
mount | grep -q " /mnt/sdcard " && umount /mnt/sdcard
' sh "$T" "$OSCTL"
rc=$?
rm -rf "$T"
[ $rc -eq 0 ] && echo "PASS osctl-busybox"
exit $rc
