#!/bin/sh
# Parser and actual boot/update mount blocks, run on files and command stubs.
# Compatible with BusyBox ash; no device, privileges or real hostname changes.
set -eu

HERE="$(cd "$(dirname "$0")/.." && pwd)"
SCRIPT="$HERE/overlay/usr/sbin/baseos-config"
RCS="$HERE/overlay/etc/init.d/rcS"
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT HUP INT TERM
mkdir -p "$TMP/run" "$TMP/bin" "$TMP/sdcard" "$TMP/tf1-data" "$TMP/system"
export BASEOS_SHADOW_DEFAULT="$HERE/overlay/etc/shadow"
export BASEOS_MKPASSWD_BIN="$TMP/bin/mkpasswd"
export BASEOS_RUN_ROOT="$TMP/run"
export BASEOS_RELEASE_FILE="$TMP/release"
export BASEOS_HOSTNAME_BIN="$TMP/bin/hostname"
export BASEOS_TEST_LOG="$TMP/events"
export BASEOS_TEST_TMP="$TMP"
export PATH="$TMP/bin:$PATH"
printf 'BASEOS_TARGET=RG34xxSP\nBASEOS_MODEL_STRING=RG34xxSP\n' > "$TMP/release"

fail() { echo "FAIL: $*" >&2; exit 1; }
cat > "$TMP/bin/hostname" <<'EOF'
#!/bin/sh
[ "$#" -eq 1 ] || exit 1
printf 'hostname %s\n' "$1" >> "$BASEOS_TEST_LOG"
EOF
chmod 755 "$TMP/bin/hostname"

cat > "$TMP/bin/mkpasswd" <<'EOF'
#!/bin/sh
[ "$*" = '-m sha512 -P 0' ] || exit 1
cat > "$BASEOS_TEST_TMP/password-input"
printf '$6$fixture$hash\n'
EOF
chmod 755 "$TMP/bin/mkpasswd"

reset_runtime() { rm -f "$TMP/run"/*; : > "$TMP/events"; }
apply() { reset_runtime; sh "$SCRIPT" "$@"; }
check_runtime() {
	[ "$(cat "$TMP/run/hostname")" = "$1" ] || fail "runtime hostname: $1"
	printf '127.0.0.1 localhost %s\n::1 localhost\n' "$1" > "$TMP/want"
	cmp -s "$TMP/want" "$TMP/run/hosts" || fail "runtime hosts: $1"
	printf 'hostname=%s\nmdns=%s\nheadphone_pop_fix=%s\n' "$1" "$2" "${3:-false}" > "$TMP/want"
	cmp -s "$TMP/want" "$TMP/run/baseos.conf" || fail "effective settings: $1/$2"
	[ "$(grep '^hostname ' "$TMP/events")" = "hostname $1" ] \
		|| fail "hostname must be applied exactly once"
}

# Defaults apply for missing files, missing keys and commented template values.
apply
check_runtime tsuchi true
apply "$TMP/missing"
check_runtime tsuchi true
apply "$HERE/assets/baseos.conf"
check_runtime tsuchi true
printf 'mdns=false\n' > "$TMP/config"
apply "$TMP/config"
check_runtime tsuchi false
printf 'hostname=BaseOS\n' > "$TMP/config"
apply "$TMP/config"
check_runtime BaseOS true

# Headphone retention is strictly opt-in; malformed later duplicates reset it.
printf ' headphone_pop_fix = true # opt in\r\n' > "$TMP/config"
apply "$TMP/config"
check_runtime tsuchi true true
for value in false '' True 1 yes 'true false' '$(touch config-executed)'; do
	printf 'headphone_pop_fix=true\nheadphone_pop_fix=%s\n' "$value" > "$TMP/config"
	(cd "$TMP"; apply "$TMP/config")
	check_runtime tsuchi true false
done
[ ! -e "$TMP/config-executed" ] || fail "headphone setting executed shell code"

# Passwords are literal data, including #, = and shell metacharacters.
printf '%s\r\n' 'ssh_password=  secret#=$(touch nope)  ' > "$TMP/config"
apply "$TMP/config"
check_runtime tsuchi true
[ "$(cat "$TMP/password-input")" = 'secret#=$(touch nope)' ] || fail 'password parsing'
grep -q '^root:\$6\$fixture\$hash:' "$TMP/run/shadow" || fail 'root hash'
[ "$(ls -l "$TMP/run/shadow" | cut -c1-10)" = '-rw-------' ] || fail 'shadow permissions'
grep -v '^root:' "$BASEOS_SHADOW_DEFAULT" > "$TMP/accounts-want"
grep -v '^root:' "$TMP/run/shadow" > "$TMP/accounts-got"
cmp "$TMP/accounts-want" "$TMP/accounts-got" || fail 'other accounts changed'
printf 'ssh_password=first\nssh_password=\n' > "$TMP/config"
apply "$TMP/config"
cmp "$BASEOS_SHADOW_DEFAULT" "$TMP/run/shadow" || fail 'empty restores default'
apply
cmp "$BASEOS_SHADOW_DEFAULT" "$TMP/run/shadow" || fail 'missing restores default'

# Tsuchi OS: the default hostname is tsuchi whatever the model (upstream used
# the lowercased model ID), so an agent can always try tsuchi.local.
for target in $(sed -n 's/      "id": "\([^"]*\)",/\1/p' "$HERE/devices.json"); do
	printf 'BASEOS_TARGET=%s\n' "$(printf '%s' "$target" | tr 'a-z' 'A-Z')" > "$TMP/release"
	apply
	check_runtime tsuchi true
done
printf 'BASEOS_TARGET=bad model\n' > "$TMP/release"
apply
check_runtime tsuchi true
rm "$TMP/release"
apply
check_runtime tsuchi true
printf 'BASEOS_TARGET=RG34xxSP\n' > "$TMP/release"

# Whitespace/comments/CRLF work without accepting internal hostname whitespace.
printf ' # comment\r\n\thostname \t= My-RG34xxSP \t# name\r\n mdns = false\r\nunknown=ignored\r\n' > "$TMP/config"
cp "$TMP/config" "$TMP/original"
apply "$TMP/config"
check_runtime My-RG34xxSP false
cmp -s "$TMP/config" "$TMP/original" || fail "card settings were modified"
printf 'hostname=LastLine' > "$TMP/config"
apply "$TMP/config"
check_runtime LastLine true

name63="$(printf '%063d' 0 | tr 0 a)"
printf 'hostname=%s\n' "$name63" > "$TMP/config"
apply "$TMP/config"
check_runtime "$name63" true
for invalid in '' '-bad' 'bad-' '--help' 'two words' 'two	tabs' 'bad.name' \
	'bad_name' 'bad/name' 'bad=name' 'é' "${name63}a"; do
	printf 'hostname=%s\nmdns=false\n' "$invalid" > "$TMP/config"
	apply "$TMP/config"
	check_runtime tsuchi false
done
for invalid in '' 'False' '0' 'yes' 'false true'; do
	printf 'hostname=9\nmdns=%s\n' "$invalid" > "$TMP/config"
	apply "$TMP/config"
	check_runtime 9 true
done

# Unknown keys and shell-looking values are inert. An invalid later duplicate
# restores that key's default, without changing the other key.
cat > "$TMP/config" <<'EOF'
hostname=First
hostname=$(touch config-executed)
mdns=false
mdns=false; touch config-executed
anything=`touch config-executed`
EOF
(cd "$TMP"; apply "$TMP/config")
check_runtime tsuchi true
[ ! -e "$TMP/config-executed" ] || fail "card contents were executed"
printf 'hostname=First\nhostname=Last\nmdns=false\n' > "$TMP/config"
apply "$TMP/config"
check_runtime Last false

# Execute rcS's real config/update block with only paths and OS commands
# redirected to fixtures. Tsuchi OS: rcS has already mounted the system card
# (TF1) at /mnt/system for the whole session, so this block only reads it and
# must never mount or unmount anything.
awk '/^# Settings always come from the system card/{copy=1} /^# Dev image extras/{copy=0} copy' "$RCS" \
	| sed -e "s|/dev/mmcblk0p7|$TMP/tf1|g" \
		-e "s|/mnt/sdcard|$TMP/sdcard|g" -e "s|/mnt/system|$TMP/system|g" \
		-e "s|/proc/mounts|$TMP/mounts|g" \
		-e "s|/usr/sbin/baseos-config|$SCRIPT|g" \
		-e "s|/usr/sbin/baseos-update|$TMP/bin/baseos-update|g" \
		-e "s|/bin/mount |$TMP/bin/mount |g" \
		-e "s|/bin/umount |$TMP/bin/umount |g" \
		-e "s|/bin/ln |: |g" -e "s|/bin/mkdir |: |g" \
		-e "s|/usr/sbin/os-input-props|$TMP/bin/none|g" \
		-e "s|/usr/sbin/h700-speaker-amp-load|$TMP/bin/none|g" \
		-e "s|/usr/sbin/baseos-startup-sound|$TMP/bin/none|g" > "$TMP/boot-block"
echo wait >> "$TMP/boot-block"
grep -q 'baseos-config' "$TMP/boot-block" || fail "rcS config block not found"
for cmd in mount umount; do
	printf '#!/bin/sh\nprintf "%s %%s\\n" "$*" >> "$BASEOS_TEST_LOG"\n' "$cmd" > "$TMP/bin/$cmd"
done
cat > "$TMP/bin/baseos-update" <<'EOF'
#!/bin/sh
printf 'update %s\n' "$*" >> "$BASEOS_TEST_LOG"
exit "${BASEOS_TEST_UPDATE_EXIT:-0}"
EOF
chmod 755 "$TMP/bin/mount" "$TMP/bin/umount" "$TMP/bin/baseos-update"
boot() { reset_runtime; USB_STORAGE_MODE="$1" sh "$TMP/boot-block"; }

# Two cards: settings come from the system card, never from the games card.
mkdir -p "$TMP/system"
printf '%s/tf2 %s/sdcard vfat rw 0 0\n%s/tf1 %s/system vfat ro 0 0\n' \
	"$TMP" "$TMP" "$TMP" "$TMP" > "$TMP/mounts"
printf 'hostname=TF2\n' > "$TMP/sdcard/baseos.conf"
printf 'hostname=TF1\nmdns=false\n' > "$TMP/system/baseos.conf"
boot 0
check_runtime TF1 false
[ "$(cat "$TMP/events")" = "$(printf 'hostname TF1\nupdate apply')" ] || fail "system card config/update"

# One card: /mnt/system is the read-only bind of the same card; same result.
printf '%s/tf1 %s/sdcard vfat rw 0 0\n%s/sdcard %s/system vfat ro 0 0\n' \
	"$TMP" "$TMP" "$TMP" "$TMP" > "$TMP/mounts"
boot 0
check_runtime TF1 false
[ "$(cat "$TMP/events")" = "$(printf 'hostname TF1\nupdate apply')" ] || fail "one-card config/update"

# No system card mounted: defaults, and the games card's file is ignored.
printf '%s/tf2 %s/sdcard vfat rw 0 0\n' "$TMP" "$TMP" > "$TMP/mounts"
boot 0
check_runtime tsuchi true
# A system card without baseos.conf also means defaults.
printf '%s/tf1 %s/system vfat ro 0 0\n' "$TMP" "$TMP" >> "$TMP/mounts"
rm "$TMP/system/baseos.conf"
boot 0
check_runtime tsuchi true

# USB mode reads no card and runs no update.
boot 1
check_runtime tsuchi true
[ "$(cat "$TMP/events")" = 'hostname tsuchi' ] || fail "USB boot accessed storage"

# Configuration does not depend on the updater being available/successful.
chmod 644 "$TMP/bin/baseos-update"
boot 0
check_runtime tsuchi true
chmod 755 "$TMP/bin/baseos-update"
BASEOS_TEST_UPDATE_EXIT=1 boot 0
check_runtime tsuchi true

# Whatever happened above, this block never mounted or unmounted a card.
! grep -Eq '^(mount|umount) ' "$TMP/events" || fail "config block changed mounts"

# Exercise the actual update scan and cleanup too. Only its block-device check
# is adapted to a regular fixture, allowing a privilege-free fallback mount.
# Keep the shared logger's writes inside the same fixture on the host.
mkdir -p "$TMP/data"
sed -e "s|/data/|$TMP/data/|g" \
	-e "s|/tmp/baseos-boot.log|$TMP/baseos-boot.log|g" \
	-e "s|/mnt/sdcard|$TMP/sdcard|g" \
	-e "s|/run/usb-storage-device|$TMP/usb-storage-device|g" \
	"$HERE/overlay/usr/share/baseos/boot-log.sh" > "$TMP/boot-log.sh"
sed '/^# One-time migration/,$d' "$HERE/overlay/usr/sbin/baseos-update" \
	| sed -e "s|/dev/mmcblk0p7|$TMP/tf1|g" \
		-e "s|/usr/share/baseos/boot-log.sh|$TMP/boot-log.sh|g" \
		-e "s|/mnt/sdcard|$TMP/sdcard|g" -e "s|/tmp/.baseos-own|$TMP/own|g" \
		-e "s|/proc/mounts|$TMP/mounts|g" \
		-e "s|/run/usb-storage-device|$TMP/usb-storage-device|g" \
		-e 's/\[ -b "\$OWN_FAT" \]/[ -f "$OWN_FAT" ]/' > "$TMP/update-scan"
cat >> "$TMP/update-scan" <<'EOF'
scan_dirs
printf '%s\n' "$DIRS" > "$BASEOS_TEST_TMP/dirs"
cleanup
EOF
: > "$TMP/tf1"
printf '%s/tf1 %s/sdcard vfat rw 0 0\n' "$TMP" "$TMP" > "$TMP/mounts"
reset_runtime
sh "$TMP/update-scan"
[ "$(cat "$TMP/dirs")" = "$TMP/sdcard" ] || fail "update repeated TF1 frontend directory"
[ ! -s "$TMP/events" ] || fail "update remounted TF1 frontend"
printf '%s/tf1 %s/system vfat ro 0 0\n' "$TMP" "$TMP" > "$TMP/mounts"
sh "$TMP/update-scan"
[ "$(cat "$TMP/dirs")" = "$TMP/sdcard $TMP/system" ] || fail "update missed config mount"
[ ! -s "$TMP/events" ] || fail "update changed a mount it did not own"
: > "$TMP/mounts"
sh "$TMP/update-scan"
[ "$(cat "$TMP/dirs")" = "$TMP/sdcard $TMP/own" ] || fail "standalone update fallback"
printf 'mount -t vfat -o ro %s/tf1 %s/own\numount %s/own\n' "$TMP" "$TMP" "$TMP" > "$TMP/want"
cmp -s "$TMP/want" "$TMP/events" || fail "standalone update mount cleanup"
: > "$TMP/usb-storage-device"
reset_runtime
sh "$TMP/update-scan"
[ ! -s "$TMP/events" ] || fail "standalone update touched USB-exported storage"
[ -z "$(cat "$TMP/dirs")" ] || fail "standalone update scanned USB-exported storage"

# Keep the charger and USB decisions before settings, and services after them.
line_of() { grep -nF "$1" "$RCS" | head -1 | cut -d: -f1; }
charger="$(line_of '/usr/sbin/baseos-charger')"
storage="$(line_of '/usr/sbin/usb-storage-mode prepare')"
config="$(line_of '/usr/sbin/baseos-config "$BASEOS_CONFIG"')"
audio="$(line_of '/usr/sbin/h700-speaker-amp-load >')"
services="$(line_of '/etc/init.d/dev &')"
[ "$config" -lt "$audio" ] && [ "$audio" -lt "$services" ] || fail "audio configuration order"
[ "$charger" -lt "$storage" ] && [ "$storage" -lt "$config" ] && [ "$config" -lt "$services" ] \
	|| fail "boot ordering"
[ "$(grep -c '/usr/sbin/baseos-config "$BASEOS_CONFIG"' "$RCS")" -eq 1 ] || fail "multiple config applications"
! grep -Eq 'rename-hostname|rename_hostname|RENAMED|/bin/hostname|avahi-daemon' "$RCS" \
	|| fail "obsolete hostname or mDNS boot path"

echo "baseos-config tests passed"
