#!/bin/sh
# osctl <-> launcher receipt, without a device: a fake launcher process writes
# the ack after reading the FIFO, and osctl must not return until it sees it.
set -eu
R=$(cd "$(dirname "$0")/../.." && pwd)
OSCTL="$R/os/overlay/usr/bin/osctl"
[ -f "$OSCTL" ] || { echo "SKIP: no osctl"; exit 0; }
command -v mkfifo >/dev/null || { echo "SKIP: no mkfifo"; exit 0; }
command -v cc >/dev/null || { echo "SKIP: no cc"; exit 0; }

T=$(mktemp -d)
FIFO=/tmp/tsuchi.input
ACK=/tmp/tsuchi.ack
# The process name has to be tsuchi so osctl's pid check accepts it.
# Do not write /tmp/tsuchi: an earlier launcher test can leave that path
# as a directory, and cc cannot replace a directory.
FAKE="$T/tsuchi"
trap 'kill $launcher $reader 2>/dev/null || true; rm -rf "$T"; rm -f "$FIFO" "$ACK"' EXIT
rm -f "$FIFO" "$ACK"
mkfifo "$FIFO"
# A process whose comm is "tsuchi", so osctl's pidof check accepts it.
cat > "$T/fake.c" <<'EOF'
#include <unistd.h>
int main(void) { sleep(20); return 0; }
EOF
cc -O2 -o "$FAKE" "$T/fake.c"
"$FAKE" &
launcher=$!

# The fake launcher: read a line, then acknowledge it.
(
	i=0
	while IFS= read -r line; do
		i=$((i + 1))
		printf '%s %s\n' "$i" "$line" > "$ACK"
	done < "$FIFO"
) &
reader=$!

out=$(sh "$OSCTL" ui key a)
case "$out" in
	*'"ok":true'*) ;;
	*) echo "FAIL: no ack in output: $out"; exit 1 ;;
esac
grep -Eq '^[0-9]+ a$' "$ACK" || { echo "FAIL: bad ack file"; cat "$ACK"; exit 1; }
echo "ok: osctl waited for $out"
echo "PASS test-osctl-ack"
