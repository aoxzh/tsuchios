#!/bin/sh
# PC <-> handheld save transfer:
#   1. PC receiver (receive) + PC send/list/pull against it
#   2. PC tool against the actual aarch64 handheld server (--saveserve)
set -eu
R=$(cd "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
PY=${PYTHON:-python3}
TOOL="$R/tools/save-transfer.py"
BIN=${TSUCHI_BIN:-$R/work/cross/tsuchi}
QEMU=${QEMU:-qemu-aarch64}

mkdir -p "$T/src" "$T/pc" "$T/pulled"
printf 'PC-RECEIVE-DATA' > "$T/src/game.state2"

# ---- 1. PC receiver: handheld/PC -> PC
"$PY" "$TOOL" receive --port 18989 --dir "$T/pc" > "$T/pc.log" 2>&1 &
RPID=$!
i=0
while [ "$i" -lt 30 ] && ! grep -q listening "$T/pc.log"; do sleep 0.1; i=$((i + 1)); done
grep -q listening "$T/pc.log" || { echo "FAIL receiver start"; cat "$T/pc.log"; exit 1; }
"$PY" "$TOOL" send --host 127.0.0.1:18989 --file "$T/src/game.state2" >/dev/null
cmp -s "$T/src/game.state2" "$T/pc/game.state2" || { echo "FAIL PC receive"; exit 1; }
"$PY" "$TOOL" list --host 127.0.0.1:18989 --json | grep -q 'game.state2' ||
	{ echo "FAIL PC list"; exit 1; }
"$PY" "$TOOL" pull --host 127.0.0.1:18989 --name game.state2 --dir "$T/pulled" >/dev/null
cmp -s "$T/src/game.state2" "$T/pulled/game.state2" || { echo "FAIL PC pull"; exit 1; }
kill "$RPID" 2>/dev/null || :
wait "$RPID" 2>/dev/null || :
echo "ok: PC receiver + send/list/pull"

# ---- 2. actual handheld server: PC tool -> handheld, then list/pull back
[ -x "$BIN" ] || { echo "SKIP handheld: no $BIN"; echo "PASS test-save-transfer"; exit 0; }
command -v "$QEMU" >/dev/null || { echo "SKIP handheld: no $QEMU"; echo "PASS test-save-transfer"; exit 0; }
mkdir -p "$T/hh/saves" "$T/hh/incoming" "$T/hh-pulled"
printf 'FROM-PC' > "$T/src/pc.state1"
rm -f /tmp/tsuchi.saveshare.pid
TSUCHI_NO_HW=1 "$QEMU" "$BIN" --saveserve "$T/hh/saves" "$T/hh/incoming" 18990 20 \
	> "$T/hh.log" 2>&1 &
HPID=$!
i=0
while [ ! -s /tmp/tsuchi.saveshare.pid ] && [ "$i" -lt 50 ]; do sleep 0.1; i=$((i + 1)); done
[ -s /tmp/tsuchi.saveshare.pid ] || { echo "FAIL handheld server"; cat "$T/hh.log"; exit 1; }
"$PY" "$TOOL" send --host 127.0.0.1:18990 --file "$T/src/pc.state1" ||
	{ echo "FAIL PC -> handheld"; exit 1; }
cmp -s "$T/src/pc.state1" "$T/hh/incoming/pc.state1" || { echo "FAIL handheld upload"; exit 1; }
"$PY" "$TOOL" list --host 127.0.0.1:18990 --json | grep -q 'pc.state1' ||
	{ echo "FAIL handheld list"; exit 1; }
"$PY" "$TOOL" pull --host 127.0.0.1:18990 --name pc.state1 --dir "$T/hh-pulled" ||
	{ echo "FAIL handheld pull"; exit 1; }
cmp -s "$T/src/pc.state1" "$T/hh-pulled/pc.state1" || { echo "FAIL handheld pull content"; exit 1; }
kill "$HPID" 2>/dev/null || :
wait "$HPID" 2>/dev/null || :
rm -f /tmp/tsuchi.saveshare.pid
echo "ok: PC tool <-> handheld --saveserve (send/list/pull)"
echo "PASS test-save-transfer"