#!/bin/bash
# Runs inside the TsuchiOS rootfs (see test-portmaster.sh). No network.
set -u
fails=0
ok()   { echo "ok   $*"; }
bad()  { echo "FAIL $*"; fails=$((fails + 1)); }
check() { local what=$1; shift; if "$@"; then ok "$what"; else bad "$what"; fi; }

# The OS normally creates these at boot (tsuchi-portmaster setup).
mkdir -p /mnt/sdcard/Roms

## bash ----------------------------------------------------------------------
check "bash is 5.x" test "${BASH_VERSINFO[0]}" -ge 5
arr=(a "b c"); check "bash arrays" test "${#arr[@]}" -eq 2
check "bash [[ ]] regex" bash -c '[[ "port.sh" =~ \.sh$ ]]'
check "/bin/bash resolves" test -x /bin/bash

## PortMaster onto the "games card" ----------------------------------------
/usr/sbin/tsuchi-portmaster setup || bad "tsuchi-portmaster setup exit $?"
PM=/mnt/sdcard/Roms/PORTS/PortMaster
check "/dev/fd for process substitution" test -e /dev/fd
check "process substitution" bash -c 'diff <(echo x) <(echo x) >/dev/null'
check "/roms/ports -> games card" test "$(readlink /roms/ports)" = /mnt/sdcard/Roms/PORTS
check "PortMaster unpacked" test -f "$PM/pugwash" -a -f "$PM/harbourmaster" -a -f "$PM/control.txt"
check "mod_TsuchiOS.txt installed" test -f "$PM/mod_TsuchiOS.txt"
check "tsuchi launch hooks installed" test -f "$PM/tsuchi/launch_hooks.txt"
check "PortMaster.sh in the Ports list" test -f /mnt/sdcard/Roms/PORTS/PortMaster.sh
# second run: nothing to do, still fine
/usr/sbin/tsuchi-portmaster setup >/dev/null || bad "setup is not idempotent"

## python --------------------------------------------------------------------
check "python3 is 3.10" python3 -c 'import sys; assert sys.version_info[:2] == (3, 10)'
check "stdlib native modules" python3 -c 'import ssl, sqlite3, ctypes, json, zipfile, lzma, bz2, zlib, decimal, hashlib, uuid, curses, select, socket, struct, subprocess, tarfile, xml.etree.ElementTree'
check "CA bundle visible to ssl" python3 -c '
import ssl, os
p = ssl.get_default_verify_paths()
assert os.path.isfile(p.cafile or "") or os.path.isdir(p.capath or ""), p
ctx = ssl.create_default_context()
assert ctx.cert_store_stats()["x509_ca"] > 50, ctx.cert_store_stats()'

## SDL -----------------------------------------------------------------------
check "SDL: mali driver built in, dummy draws a frame" env SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy python3 -c '
import ctypes
sdl = ctypes.CDLL("/usr/lib/libSDL2-2.0.so.0")
sdl.SDL_GetVideoDriver.restype = ctypes.c_char_p
drivers = [sdl.SDL_GetVideoDriver(i).decode() for i in range(sdl.SDL_GetNumVideoDrivers())]
print("     video drivers:", " ".join(drivers))
assert "mali" in drivers, drivers
assert sdl.SDL_Init(0x20 | 0x200) == 0          # VIDEO | JOYSTICK
sdl.SDL_CreateWindow.restype = ctypes.c_void_p
w = sdl.SDL_CreateWindow(b"t", 0, 0, 720, 720, 0)
assert w
sdl.SDL_CreateRenderer.restype = ctypes.c_void_p
sdl.SDL_CreateRenderer.argtypes = [ctypes.c_void_p, ctypes.c_int, ctypes.c_uint32]
r = sdl.SDL_CreateRenderer(w, -1, 0)
assert r
for f in ("SDL_SetRenderDrawColor", "SDL_RenderClear", "SDL_RenderPresent"):
    getattr(sdl, f).argtypes = [ctypes.c_void_p] + ([ctypes.c_uint8] * 4 if f == "SDL_SetRenderDrawColor" else [])
sdl.SDL_SetRenderDrawColor(r, 255, 0, 0, 255); sdl.SDL_RenderClear(r); sdl.SDL_RenderPresent(r)
sdl.SDL_Quit()'
check "SDL: mali driver fails cleanly without /dev/fb0" env SDL_VIDEODRIVER=mali python3 -c '
import ctypes
sdl = ctypes.CDLL("/usr/lib/libSDL2-2.0.so.0")
rc = sdl.SDL_Init(0x20)
sdl.SDL_Quit()
print("     SDL_Init(mali) without a panel:", rc)'
check "pad.py: no pad -> exit 1, no output" bash -c 'out=$(python3 /usr/share/tsuchi/portmaster/pad.py 2>/dev/null); [ $? = 1 ] && [ -z "$out" ]'

## harbourmaster + the GUI's imports ---------------------------------------
cd "$PM" || exit 1
out=$(PYSDL2_DLL_PATH=/usr/lib ./harbourmaster --help 2>&1); rc=$?
echo "$out" | tail -n 4 | sed 's/^/     /'
# Upstream returns 1 for --help (cli.py), after loading its config and sources.
check "harbourmaster --help (offline)" bash -c '[ "$1" = 1 ] && grep -q "All available commands" <<<"$2"' _ "$rc" "$out"
out=$(PYSDL2_DLL_PATH=/usr/lib ./harbourmaster --offline --no-log device_info 2>&1); rc=$?
echo "$out" | grep -iE "cfw|device|glibc|arch" | head -n 6 | sed 's/^/     /'
check "harbourmaster --offline device_info" test "$rc" = 0
check "pylibs unpacked by harbourmaster" test -d "$PM/pylibs/harbourmaster" -a -d "$PM/exlibs/sdl2"
check "pugwash dependencies resolve" env PYSDL2_DLL_PATH=/usr/lib SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy python3 -c '
import sys
sys.path[:0] = ["'"$PM"'/pylibs", "'"$PM"'/exlibs"]
import sdl2, sdl2.ext, sdl2.sdlttf, sdl2.sdlimage, sdl2.sdlmixer, sdl2.sdlgfx
for m in (sdl2.dll, sdl2.sdlttf, sdl2.sdlimage, sdl2.sdlmixer, sdl2.sdlgfx):
    print("     ", m.__name__, "->", m.get_dll_file())
import requests, urllib3, certifi, idna, loguru, fastjsonschema, qrcode, png, ansimarkup, colorama
import harbourmaster, harbourmaster.platform, harbourmaster.hardware
import pugwash
assert sdl2.SDL_Init(sdl2.SDL_INIT_VIDEO) == 0
assert sdl2.sdlttf.TTF_Init() == 0
sdl2.SDL_Quit()'

## a port's view: control.txt + mod_TsuchiOS.txt ---------------------------
check "port environment (control.txt + mod)" bash -c '
controlfolder=/roms/ports/PortMaster
source $controlfolder/control.txt >/dev/null 2>&1
[ -f "${controlfolder}/mod_${CFW_NAME}.txt" ] && source "${controlfolder}/mod_${CFW_NAME}.txt"
get_controls
echo "     CFW_NAME=$CFW_NAME DEVICE_ARCH=$DEVICE_ARCH CUR_TTY=$CUR_TTY ANALOGSTICKS=$ANALOGSTICKS controlfolder=$controlfolder"
[ "$CFW_NAME" = TsuchiOS ] && [ "$DEVICE_ARCH" = aarch64 ] && [ "$CUR_TTY" = /dev/null ] \
  && [ "$controlfolder" = /roms/ports/PortMaster ] && [ -n "$GPTOKEYB" ] \
  && [ "$SDL_GAMECONTROLLERCONFIG_FILE" = /tmp/gamecontrollerdb.txt ]'
# Ports from before mod files (the stock firmware's VVVVVV.sh is one) source
# control.txt only. Regression: they got the generic get_controls, the whole
# gamecontrollerdb.txt went into one variable, exec failed with E2BIG.
check "old-style port: control.txt alone, controller env fits" bash -c '
rm -f /tmp/gamecontrollerdb.txt
controlfolder=/roms/ports/PortMaster
source $controlfolder/control.txt >/dev/null 2>&1
get_controls
n=$(printf %s "$sdl_controllerconfig" | wc -c)
echo "     sdl_controllerconfig: $n bytes, control.txt glue: $(grep -c "tsuchi: TsuchiOS mod" $controlfolder/control.txt)"
[ "$n" -lt 131072 ] && SDL_GAMECONTROLLERCONFIG="$sdl_controllerconfig" /bin/true'
check "oga_controls finds its libraries (libevdev)" sh -c '
! LD_TRACE_LOADED_OBJECTS=1 /lib/ld-linux-aarch64.so.1 /roms/ports/PortMaster/oga_controls 2>&1 | grep "not found"'
check "glue is added once" bash -c '
/usr/sbin/tsuchi-portmaster setup >/dev/null; /usr/sbin/tsuchi-portmaster glue >/dev/null
[ "$(grep -c "tsuchi: TsuchiOS mod" /roms/ports/PortMaster/control.txt)" = 1 ]'
check "PortMaster.sh loads the tsuchi hooks" bash -c '
PM_LAUNCH_ENV_ONLY=Y bash /mnt/sdcard/Roms/PORTS/PortMaster.sh >/dev/null 2>&1 || exit 1
PM_LAUNCH_ENV_ONLY=Y; controlfolder=/roms/ports/PortMaster
source $controlfolder/utils/pm_launch.txt tsuchi >/dev/null 2>&1
[ "$PYSDL2_DLL_PATH" = /usr/lib ] && [ "$CFW_NAME" = TsuchiOS ]'

echo
if [ "$fails" = 0 ]; then echo "PASS test-portmaster"; else echo "FAIL test-portmaster ($fails)"; exit 1; fi
