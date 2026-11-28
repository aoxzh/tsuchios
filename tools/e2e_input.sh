#!/bin/sh
# Tsuchi input E2E -- run this ON the H700, not on the PC.
#
# Injects keys through /tmp/tsuchi.input and saves /dev/fb0 screenshots to
# /tmp/e2e_N.png after every step. Each step also prints date, the tsuchi
# processes, the /tmp/tsuchi.alive heartbeat and the current /tmp/.next.
#
# Repeatable and non-destructive: it never kills, reboots, or writes outside
# /tmp (screenshots overwrite the previous run's /tmp/e2e_*.png files).
#
# Usage:
#   sh /tmp/e2e_input.sh
#   E2E_DELAY=1.5 sh /tmp/e2e_input.sh     # slower, easier to watch
#
# Key order note: A is only pressed on the APPS grid (tile 0 = home), never on
# the HOME screen, so this sequence does not launch a game.

set -u

FIFO=/tmp/tsuchi.input
OUT=/tmp
DELAY=${E2E_DELAY:-1.0}
N=0

say() { echo "[e2e] $*"; }

snapshot() {
    echo "----- $(date '+%Y-%m-%d %H:%M:%S') -----"
    echo "--- ps (tsuchi) ---"
    ps | grep '[e]mber' || echo "(no tsuchi process)"
    echo "--- heartbeat ---"
    if [ -f /tmp/tsuchi.alive ]; then
        stat -c 'path=%n size=%s mtime=%y epoch=%Y' /tmp/tsuchi.alive 2>/dev/null \
            || ls -l /tmp/tsuchi.alive
        now=$(date +%s)
        mt=$(stat -c %Y /tmp/tsuchi.alive 2>/dev/null || echo 0)
        echo "heartbeat_age=$((now - mt))s"
    else
        echo "/tmp/tsuchi.alive MISSING"
    fi
    echo "--- /tmp/.next ---"
    if [ -f /tmp/.next ]; then
        sed -n '1,12p' /tmp/.next
    else
        echo "(absent)"
    fi
    echo "-----------------------------"
}

grab() {
    n="$1"
    python3 - "$OUT/e2e_${n}.png" <<'PY'
import os
import sys
from PIL import Image

out = sys.argv[1]
vs = open("/sys/class/graphics/fb0/virtual_size").read().strip()
stride = int(open("/sys/class/graphics/fb0/stride").read().strip())
bpp = int(open("/sys/class/graphics/fb0/bits_per_pixel").read().strip())
w, h = [int(x) for x in vs.split(",")]
fd = os.open("/dev/fb0", os.O_RDONLY)
try:
    data = os.pread(fd, stride * h, 0)
finally:
    os.close(fd)
if bpp == 16:
    img = Image.frombytes("RGB", (w, h), data, "raw", "BGR;16", stride)
elif bpp == 32:
    try:
        # Newer/older Pillow builds differ here; try BGRX first, then BGRA.
        img = Image.frombytes("RGB", (w, h), data, "raw", "BGRX", stride)
    except ValueError:
        img = Image.frombytes("RGBA", (w, h), data, "raw", "BGRA", stride).convert("RGB")
else:
    raise SystemExit("unsupported fb bpp: %d" % bpp)
img.save(out)
print("saved %s %dx%d stride=%d bpp=%d extrema=%s" %
      (out, w, h, stride, bpp, img.getextrema()))
PY
}

inject() {
    key="$1"
    if [ ! -p "$FIFO" ]; then
        say "ERROR: $FIFO is missing or not a FIFO"
        return 1
    fi
    # Same as: echo right > /tmp/tsuchi.input, but never block without a reader.
    if timeout 2 sh -c 'echo "$1" > "$2"' _ "$key" "$FIFO"; then
        say "injected: $key"
        return 0
    fi
    say "WARN: write to $FIFO timed out (is tsuchi reading it?)"
    return 1
}

step() {
    N=$((N + 1))
    say "step $N: $1"
    inject "$1" || true
    sleep "$DELAY"
    snapshot
    grab "$N"
}

say "start $(date)"
if [ ! -p "$FIFO" ]; then
    say "ERROR: $FIFO missing; start Tsuchi first"
    exit 1
fi
if ! ps | grep -q '[e]mber$'; then
    say "ERROR: no tsuchi process; refusing to inject keys"
    exit 2
fi

snapshot
say "baseline screenshot"
grab 0

# Normalise to HOME: two B presses land on HOME from most screens.
step b
step b
# Home navigation (safe: only moves the card selection).
step right
step right
step left
step down
step up
# APPS grid: A on tile 0 ("home") returns to HOME, it never starts a game.
step b
step a
# START opens settings; B -> APPS, B -> HOME.
step start
step b
step b

say "done $(date)"
ls -l /tmp/e2e_*.png
