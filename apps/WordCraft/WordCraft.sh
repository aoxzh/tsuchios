#!/bin/bash

progdir="$(cd "$(dirname "$0")" || exit; pwd)"

# The stock front-end exports these before it launches an app.  Export them
# here as well so WordCraft also works when started from a plain shell and so
# the 32-bit volumeCtrl.dge can find its SDL 1.2 libraries.
export LD_LIBRARY_PATH="/usr/lib32:/usr/lib:/mnt/vendor/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export PYSDL2_DLL_PATH="/usr/lib"

program="python3 ${progdir}/main.py"
log_file="${progdir}/log.txt"

[ -f /mnt/mod/ctrl/volumeCtrl.dge ] && /mnt/mod/ctrl/volumeCtrl.dge &

$program > "$log_file" 2>&1

pids="$(pidof volumeCtrl.dge)"
[ -n "$pids" ] && kill -9 $pids
