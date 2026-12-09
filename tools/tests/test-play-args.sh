#!/bin/sh
# play.sh must hand the stock RetroArch only options it accepts.
# Regression: it passed `--shader <relative preset>` (and `--overlay`), which
# RetroArch 1.22 does not know; it printed "unrecognized option" and exited,
# so no game with a default shader (every console in shaders.conf) started.
# Accepted per `retroarch --help` on the device: -L, --config, --set-shader=,
# --appendconfig= (several files joined with '|').
#
#   sh tools/tests/test-play-args.sh        (any POSIX sh, no device needed)
set -eu
R=$(cd "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
CARD=$T/card
mkdir -p "$CARD/System" "$CARD/stock/deep/retro/cores" "$CARD/stock/deep/retro/shaders/crt" \
	"$CARD/stock/deep/retro/overlays/ov" "$T/cfg" "$T/Roms/FC"
cp "$R/tools/baseos/System/play.sh" "$CARD/System/"
printf '#!/bin/sh\n' > "$CARD/stock/deep/retro/retroarch"; chmod +x "$CARD/stock/deep/retro/retroarch"
: > "$CARD/stock/deep/retro/cores/fceumm_libretro.so"
: > "$CARD/stock/deep/retro/shaders/crt/crt-aperture.glslp"
: > "$CARD/stock/deep/retro/overlays/ov/frame.cfg"
# fake run.sh: record the arguments exactly as RetroArch would get them
printf '#!/bin/sh\nfor a in "$@"; do printf "%%s\\n" "$a"; done > %s/args\n' "$T" > "$CARD/stock/run.sh"
: > "$T/cfg/retroarch-override.cfg"
ROM="$T/Roms/FC/000 C 测试 game.nes"; : > "$ROM"

check() {   # $1 = shaders.conf line for FC, $2.. = expected argument list
	printf 'FC = %s\n' "$1" > "$CARD/System/shaders.conf"; shift
	rm -f "$T/args"
	TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
	[ -f "$T/args" ] || { echo "FAIL: run.sh was not called"; cat "$CARD"/tsuchi-play.log 2>/dev/null; exit 1; }
	want=$(for a in "$@"; do printf '%s\n' "$a"; done)
	[ "$(cat "$T/args")" = "$want" ] || { echo "FAIL: args"; echo "got:"; cat "$T/args"; echo "want:"; echo "$want"; exit 1; }
	grep -Eq -- '^--(shader|overlay)( |$)' "$T/args" && { echo "FAIL: option RetroArch rejects"; exit 1; }
	return 0
}
S=$CARD/stock/deep/retro
check "crt/crt-aperture.glslp" \
	--core fceumm "--set-shader=$S/shaders/crt/crt-aperture.glslp" "--appendconfig=$T/cfg/retroarch-override.cfg" "$ROM"
echo "ok: shader -> --set-shader=<absolute path>, ROM with spaces intact"
check "crt/crt-aperture.glslp | ov/frame.cfg" \
	--core fceumm "--set-shader=$S/shaders/crt/crt-aperture.glslp" "--appendconfig=$T/cfg/retroarch-override.cfg|/tmp/tsuchi-overlay.cfg" "$ROM"
echo "ok: overlay -> one --appendconfig list"
check "crt/missing.glslp" \
	--core fceumm "--appendconfig=$T/cfg/retroarch-override.cfg" "$ROM"
echo "ok: a missing preset is skipped, the game still starts"

# --list: the launcher's 游戏选项 page asks play.sh which cores exist, so the
# per-system table is not duplicated in C.
[ "$(sh "$CARD/System/play.sh" --list FC)" = fceumm ] || { echo "FAIL: --list FC"; sh "$CARD/System/play.sh" --list FC; exit 1; }
echo "ok: --list prints installed cores for the system"

# A per-game override from the launcher must be tried before the defaults.
: > "$CARD/stock/deep/retro/cores/gambatte_libretro.so"
printf 'FC = crt/crt-aperture.glslp\n' > "$CARD/System/shaders.conf"
printf 'gambatte\t%s\n' "$ROM" > "$T/cfg/game-cores.txt"
rm -f "$T/args"
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
[ "$(sed -n '2p' "$T/args" 2>/dev/null)" = gambatte ] || { echo "FAIL: per-game core override not used"; cat "$T/args" 2>/dev/null; exit 1; }
echo "ok: per-game override wins over the system default"

# A save-state slot chosen in the launcher is one-shot: RetroArch gets
# --entryslot=N, the file is consumed, and the next launch starts normally.
printf '2\n' > "$T/cfg/entry-slot"
rm -f "$T/args"
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -qx -- '--entryslot=2' "$T/args" || { echo "FAIL: entry slot not passed"; cat "$T/args"; exit 1; }
[ ! -e "$T/cfg/entry-slot" ] || { echo "FAIL: entry-slot not consumed"; exit 1; }
rm -f "$T/args"
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q -- '--entryslot' "$T/args" && { echo "FAIL: entry slot reused"; cat "$T/args"; exit 1; }
echo "ok: --entryslot is one-shot"

# "continue from auto save" appends a one-shot config that turns auto-load on;
# the file is consumed so the next normal launch starts fresh.
printf '1\n' > "$T/cfg/entry-auto"
rm -f "$T/args" /tmp/tsuchi-autoload.cfg
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q -- '--appendconfig=/tmp/tsuchi-autoload.cfg' "$T/args" || { echo "FAIL: auto resume not passed"; cat "$T/args"; exit 1; }
grep -q 'savestate_auto_load = "true"' /tmp/tsuchi-autoload.cfg || { echo "FAIL: autoload config"; cat /tmp/tsuchi-autoload.cfg; exit 1; }
[ ! -e "$T/cfg/entry-auto" ] || { echo "FAIL: entry-auto not consumed"; exit 1; }
rm -f "$T/args"
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q -- 'tsuchi-autoload.cfg' "$T/args" && { echo "FAIL: auto resume reused"; cat "$T/args"; exit 1; }
echo "ok: auto resume is one-shot"

# Per-game CPU mode is logged and does not change RetroArch's argument list.
rm -f "$CARD/tsuchi-play.log" "$T/args"
printf '2\t%s\n' "$ROM" > "$T/cfg/game-gov.txt"
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'play: governor 2' "$CARD/tsuchi-play.log" || { echo "FAIL: governor not logged"; cat "$CARD/tsuchi-play.log"; exit 1; }
grep -q -- '--entryslot' "$T/args" && { echo "FAIL: governor changed args"; cat "$T/args"; exit 1; }
printf '9\t%s\n' "$ROM" > "$T/cfg/game-gov.txt"
rm -f "$CARD/tsuchi-play.log"
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'play: governor' "$CARD/tsuchi-play.log" && { echo "FAIL: bad governor applied"; cat "$CARD/tsuchi-play.log"; exit 1; }
echo "ok: per-game governor is logged and ignored when it is not 0, 1, or 2"

# Per-game video_threaded is an extra RetroArch config, not an overlay.
printf 'FC = crt/crt-aperture.glslp\n' > "$CARD/System/shaders.conf"
printf '1\t%s\n' "$ROM" > "$T/cfg/game-thread.txt"
rm -f "$T/args" "$CARD/tsuchi-play.log" /tmp/tsuchi-vthread.cfg
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'play: video_threaded 1' "$CARD/tsuchi-play.log" || { echo "FAIL: video thread not logged"; cat "$CARD/tsuchi-play.log"; exit 1; }
grep -q 'video_threaded = "true"' /tmp/tsuchi-vthread.cfg || { echo "FAIL: vthread cfg"; cat /tmp/tsuchi-vthread.cfg; exit 1; }
grep -q -- '--appendconfig=.*tsuchi-vthread.cfg' "$T/args" || { echo "FAIL: vthread not passed"; cat "$T/args"; exit 1; }
printf '9\t%s\n' "$ROM" > "$T/cfg/game-thread.txt"
rm -f "$T/args" "$CARD/tsuchi-play.log"
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'video_threaded' "$T/args" && { echo "FAIL: bad video thread applied"; cat "$T/args"; exit 1; }
echo "ok: per-game video_threaded is passed only for 0 or 1"

# Per-game integer scaling is an extra RetroArch config, not an overlay.
printf '1\t%s\n' "$ROM" > "$T/cfg/game-scale.txt"
rm -f "$T/args" "$CARD/tsuchi-play.log" /tmp/tsuchi-iscale.cfg
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'play: video_scale_integer 1' "$CARD/tsuchi-play.log" || { echo "FAIL: integer scale not logged"; cat "$CARD/tsuchi-play.log"; exit 1; }
grep -q 'video_scale_integer = "true"' /tmp/tsuchi-iscale.cfg || { echo "FAIL: iscale cfg"; cat /tmp/tsuchi-iscale.cfg; exit 1; }
grep -q -- '--appendconfig=.*tsuchi-iscale.cfg' "$T/args" || { echo "FAIL: iscale not passed"; cat "$T/args"; exit 1; }
printf '9\t%s\n' "$ROM" > "$T/cfg/game-scale.txt"
rm -f "$T/args" "$CARD/tsuchi-play.log"
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'video_scale_integer' "$T/args" && { echo "FAIL: bad integer scale applied"; cat "$T/args"; exit 1; }
echo "ok: per-game integer scale is passed only for 0 or 1"

# Per-game audio_mute is an extra RetroArch config, not an overlay.
printf '1\t%s\n' "$ROM" > "$T/cfg/game-mute.txt"
rm -f "$T/args" "$CARD/tsuchi-play.log" /tmp/tsuchi-amute.cfg
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'play: audio_mute 1' "$CARD/tsuchi-play.log" || { echo "FAIL: audio mute not logged"; cat "$CARD/tsuchi-play.log"; exit 1; }
grep -q 'audio_mute = "true"' /tmp/tsuchi-amute.cfg || { echo "FAIL: amute cfg"; cat /tmp/tsuchi-amute.cfg; exit 1; }
grep -q -- '--appendconfig=.*tsuchi-amute.cfg' "$T/args" || { echo "FAIL: amute not passed"; cat "$T/args"; exit 1; }
printf '9\t%s\n' "$ROM" > "$T/cfg/game-mute.txt"
rm -f "$T/args" "$CARD/tsuchi-play.log"
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'audio_mute' "$T/args" && { echo "FAIL: bad audio mute applied"; cat "$T/args"; exit 1; }
echo "ok: per-game audio_mute is passed only for 0 or 1"

# Per-game video_smooth is an extra RetroArch config, not an overlay.
printf '1\t%s\n' "$ROM" > "$T/cfg/game-smooth.txt"
rm -f "$T/args" "$CARD/tsuchi-play.log" /tmp/tsuchi-vsmooth.cfg
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'play: video_smooth 1' "$CARD/tsuchi-play.log" || { echo "FAIL: video smooth not logged"; cat "$CARD/tsuchi-play.log"; exit 1; }
grep -q 'video_smooth = "true"' /tmp/tsuchi-vsmooth.cfg || { echo "FAIL: vsmooth cfg"; cat /tmp/tsuchi-vsmooth.cfg; exit 1; }
grep -q -- '--appendconfig=.*tsuchi-vsmooth.cfg' "$T/args" || { echo "FAIL: vsmooth not passed"; cat "$T/args"; exit 1; }
printf '9\t%s\n' "$ROM" > "$T/cfg/game-smooth.txt"
rm -f "$T/args" "$CARD/tsuchi-play.log"
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'video_smooth' "$T/args" && { echo "FAIL: bad video smooth applied"; cat "$T/args"; exit 1; }
echo "ok: per-game video_smooth is passed only for 0 or 1"

# Per-game rewind is an extra RetroArch config, not an overlay.
printf '1\t%s\n' "$ROM" > "$T/cfg/game-rewind.txt"
rm -f "$T/args" "$CARD/tsuchi-play.log" /tmp/tsuchi-rewind.cfg
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'play: rewind_enable 1' "$CARD/tsuchi-play.log" || { echo "FAIL: rewind not logged"; cat "$CARD/tsuchi-play.log"; exit 1; }
grep -q 'rewind_enable = "true"' /tmp/tsuchi-rewind.cfg || { echo "FAIL: rewind cfg"; cat /tmp/tsuchi-rewind.cfg; exit 1; }
grep -q -- '--appendconfig=.*tsuchi-rewind.cfg' "$T/args" || { echo "FAIL: rewind not passed"; cat "$T/args"; exit 1; }
printf '9\t%s\n' "$ROM" > "$T/cfg/game-rewind.txt"
rm -f "$T/args" "$CARD/tsuchi-play.log"
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'rewind_enable' "$T/args" && { echo "FAIL: bad rewind applied"; cat "$T/args"; exit 1; }
echo "ok: per-game rewind_enable is passed only for 0 or 1"

# Per-game fast-forward cap. 0 is unlimited. 1 is not a valid cap.
printf '3\t%s\n' "$ROM" > "$T/cfg/game-ffwd.txt"
rm -f "$T/args" "$CARD/tsuchi-play.log" /tmp/tsuchi-ffwd.cfg
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'play: fastforward_ratio 3' "$CARD/tsuchi-play.log" || { echo "FAIL: ffwd not logged"; cat "$CARD/tsuchi-play.log"; exit 1; }
grep -q 'fastforward_ratio = "3.0"' /tmp/tsuchi-ffwd.cfg || { echo "FAIL: ffwd cfg"; cat /tmp/tsuchi-ffwd.cfg; exit 1; }
grep -q -- '--appendconfig=.*tsuchi-ffwd.cfg' "$T/args" || { echo "FAIL: ffwd not passed"; cat "$T/args"; exit 1; }
printf '0\t%s\n' "$ROM" > "$T/cfg/game-ffwd.txt"
rm -f /tmp/tsuchi-ffwd.cfg
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'fastforward_ratio = "0.0"' /tmp/tsuchi-ffwd.cfg || { echo "FAIL: unlimited ffwd"; cat /tmp/tsuchi-ffwd.cfg; exit 1; }
printf '1\t%s\n' "$ROM" > "$T/cfg/game-ffwd.txt"
rm -f "$T/args" "$CARD/tsuchi-play.log"
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'fastforward_ratio' "$T/args" && { echo "FAIL: bad ffwd applied"; cat "$T/args"; exit 1; }
echo "ok: per-game fastforward_ratio is 0 or 2-5"

# Per-game volume offset. 0 is stored. 13 and -0 are ignored.
printf '%s\t%s\n' -6 "$ROM" > "$T/cfg/game-vol.txt"
rm -f "$T/args" "$CARD/tsuchi-play.log" /tmp/tsuchi-gvol.cfg
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'play: audio_volume -6' "$CARD/tsuchi-play.log" || { echo "FAIL: gvol not logged"; cat "$CARD/tsuchi-play.log"; exit 1; }
grep -q 'audio_volume = "-6.0"' /tmp/tsuchi-gvol.cfg || { echo "FAIL: gvol cfg"; cat /tmp/tsuchi-gvol.cfg; exit 1; }
grep -q -- '--appendconfig=.*tsuchi-gvol.cfg' "$T/args" || { echo "FAIL: gvol not passed"; cat "$T/args"; exit 1; }
printf '%s\t%s\n' 0 "$ROM" > "$T/cfg/game-vol.txt"
rm -f /tmp/tsuchi-gvol.cfg
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'audio_volume = "0.0"' /tmp/tsuchi-gvol.cfg || { echo "FAIL: zero gvol"; cat /tmp/tsuchi-gvol.cfg; exit 1; }
printf '%s\t%s\n' 13 "$ROM" > "$T/cfg/game-vol.txt"
rm -f "$T/args" "$CARD/tsuchi-play.log"
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'audio_volume' "$T/args" && { echo "FAIL: bad gvol applied"; cat "$T/args"; exit 1; }
echo "ok: per-game audio_volume is -12..12"

# Per-game aspect. 0, 1, 5, and 22 are RetroArch indexes. 4 is not.
printf '%s\t%s\n' 1 "$ROM" > "$T/cfg/game-aspect.txt"
rm -f "$T/args" "$CARD/tsuchi-play.log" /tmp/tsuchi-aspect.cfg
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'play: aspect_ratio_index 1' "$CARD/tsuchi-play.log" || { echo "FAIL: aspect not logged"; cat "$CARD/tsuchi-play.log"; exit 1; }
grep -q 'aspect_ratio_index = "1"' /tmp/tsuchi-aspect.cfg || { echo "FAIL: aspect cfg"; cat /tmp/tsuchi-aspect.cfg; exit 1; }
grep -q -- '--appendconfig=.*tsuchi-aspect.cfg' "$T/args" || { echo "FAIL: aspect not passed"; cat "$T/args"; exit 1; }
printf '%s\t%s\n' 22 "$ROM" > "$T/cfg/game-aspect.txt"
rm -f /tmp/tsuchi-aspect.cfg
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'aspect_ratio_index = "22"' /tmp/tsuchi-aspect.cfg || { echo "FAIL: core aspect"; cat /tmp/tsuchi-aspect.cfg; exit 1; }
printf '%s\t%s\n' 4 "$ROM" > "$T/cfg/game-aspect.txt"
rm -f "$T/args" "$CARD/tsuchi-play.log"
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'aspect_ratio_index' "$T/args" && { echo "FAIL: bad aspect applied"; cat "$T/args"; exit 1; }
echo "ok: per-game aspect_ratio_index is 0, 1, 5, or 22"

# Per-game rotation. 0–3 are quarter turns. 4 is not.
printf '%s\t%s\n' 1 "$ROM" > "$T/cfg/game-rotate.txt"
rm -f "$T/args" "$CARD/tsuchi-play.log" /tmp/tsuchi-rotate.cfg
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'play: video_rotation 1' "$CARD/tsuchi-play.log" || { echo "FAIL: rotate not logged"; cat "$CARD/tsuchi-play.log"; exit 1; }
grep -q 'video_rotation = "1"' /tmp/tsuchi-rotate.cfg || { echo "FAIL: rotate cfg"; cat /tmp/tsuchi-rotate.cfg; exit 1; }
grep -q -- '--appendconfig=.*tsuchi-rotate.cfg' "$T/args" || { echo "FAIL: rotate not passed"; cat "$T/args"; exit 1; }
printf '%s\t%s\n' 3 "$ROM" > "$T/cfg/game-rotate.txt"
rm -f /tmp/tsuchi-rotate.cfg
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'video_rotation = "3"' /tmp/tsuchi-rotate.cfg || { echo "FAIL: 270 rotate"; cat /tmp/tsuchi-rotate.cfg; exit 1; }
printf '%s\t%s\n' 4 "$ROM" > "$T/cfg/game-rotate.txt"
rm -f "$T/args" "$CARD/tsuchi-play.log"
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'video_rotation' "$T/args" && { echo "FAIL: bad rotate applied"; cat "$T/args"; exit 1; }
echo "ok: per-game video_rotation is 0, 1, 2, or 3"

# Per-game run-ahead. 0 is off. 1–4 sets the frame count. 5 is not.
# A second core instance is never written.
printf '%s\t%s\n' 2 "$ROM" > "$T/cfg/game-ahead.txt"
rm -f "$T/args" "$CARD/tsuchi-play.log" /tmp/tsuchi-ahead.cfg
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'play: run_ahead 2' "$CARD/tsuchi-play.log" || { echo "FAIL: ahead not logged"; cat "$CARD/tsuchi-play.log"; exit 1; }
grep -q 'run_ahead_enabled = "true"' /tmp/tsuchi-ahead.cfg || { echo "FAIL: ahead enabled"; cat /tmp/tsuchi-ahead.cfg; exit 1; }
grep -q 'run_ahead_frames = "2"' /tmp/tsuchi-ahead.cfg || { echo "FAIL: ahead frames"; cat /tmp/tsuchi-ahead.cfg; exit 1; }
grep -q 'run_ahead_secondary_instance' /tmp/tsuchi-ahead.cfg && { echo "FAIL: second instance"; cat /tmp/tsuchi-ahead.cfg; exit 1; }
grep -q -- '--appendconfig=.*tsuchi-ahead.cfg' "$T/args" || { echo "FAIL: ahead not passed"; cat "$T/args"; exit 1; }
printf '%s\t%s\n' 0 "$ROM" > "$T/cfg/game-ahead.txt"
rm -f /tmp/tsuchi-ahead.cfg
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'run_ahead_enabled = "false"' /tmp/tsuchi-ahead.cfg || { echo "FAIL: ahead off"; cat /tmp/tsuchi-ahead.cfg; exit 1; }
grep -q 'run_ahead_frames' /tmp/tsuchi-ahead.cfg && { echo "FAIL: frames while off"; cat /tmp/tsuchi-ahead.cfg; exit 1; }
printf '%s\t%s\n' 5 "$ROM" > "$T/cfg/game-ahead.txt"
rm -f "$T/args" "$CARD/tsuchi-play.log"
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'run_ahead' "$T/args" && { echo "FAIL: bad ahead applied"; cat "$T/args"; exit 1; }
echo "ok: per-game run_ahead is 0 or 1-4, with no second instance"

# Per-game frame delay in ms. 0 is stored. 9 is not. Run-ahead is left alone.
printf '%s\t%s\n' 6 "$ROM" > "$T/cfg/game-delay.txt"
rm -f "$T/args" "$CARD/tsuchi-play.log" /tmp/tsuchi-fdelay.cfg
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'play: video_frame_delay 6' "$CARD/tsuchi-play.log" || { echo "FAIL: fdelay not logged"; cat "$CARD/tsuchi-play.log"; exit 1; }
grep -q 'video_frame_delay = "6"' /tmp/tsuchi-fdelay.cfg || { echo "FAIL: fdelay cfg"; cat /tmp/tsuchi-fdelay.cfg; exit 1; }
grep -q 'run_ahead' /tmp/tsuchi-fdelay.cfg && { echo "FAIL: fdelay touched run-ahead"; cat /tmp/tsuchi-fdelay.cfg; exit 1; }
grep -q -- '--appendconfig=.*tsuchi-fdelay.cfg' "$T/args" || { echo "FAIL: fdelay not passed"; cat "$T/args"; exit 1; }
printf '%s\t%s\n' 0 "$ROM" > "$T/cfg/game-delay.txt"
rm -f /tmp/tsuchi-fdelay.cfg
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'video_frame_delay = "0"' /tmp/tsuchi-fdelay.cfg || { echo "FAIL: zero fdelay"; cat /tmp/tsuchi-fdelay.cfg; exit 1; }
printf '%s\t%s\n' 9 "$ROM" > "$T/cfg/game-delay.txt"
rm -f "$T/args" "$CARD/tsuchi-play.log"
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'video_frame_delay' "$T/args" && { echo "FAIL: bad fdelay applied"; cat "$T/args"; exit 1; }
echo "ok: per-game video_frame_delay is 0 through 8"

# Per-game auto save/load. 2 is load only. 3 is both. 4 is not. Does not delete saves.
printf '%s\t%s\n' 2 "$ROM" > "$T/cfg/game-asave.txt"
rm -f "$T/args" "$CARD/tsuchi-play.log" /tmp/tsuchi-asave.cfg
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'play: savestate_auto 2' "$CARD/tsuchi-play.log" || { echo "FAIL: asave not logged"; cat "$CARD/tsuchi-play.log"; exit 1; }
grep -q 'savestate_auto_save = "false"' /tmp/tsuchi-asave.cfg || { echo "FAIL: asave save off"; cat /tmp/tsuchi-asave.cfg; exit 1; }
grep -q 'savestate_auto_load = "true"' /tmp/tsuchi-asave.cfg || { echo "FAIL: asave load on"; cat /tmp/tsuchi-asave.cfg; exit 1; }
grep -q 'entryslot' /tmp/tsuchi-asave.cfg && { echo "FAIL: asave picked a slot"; cat /tmp/tsuchi-asave.cfg; exit 1; }
grep -q -- '--appendconfig=.*tsuchi-asave.cfg' "$T/args" || { echo "FAIL: asave not passed"; cat "$T/args"; exit 1; }
printf '%s\t%s\n' 3 "$ROM" > "$T/cfg/game-asave.txt"
rm -f /tmp/tsuchi-asave.cfg
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'savestate_auto_save = "true"' /tmp/tsuchi-asave.cfg || { echo "FAIL: asave both save"; cat /tmp/tsuchi-asave.cfg; exit 1; }
grep -q 'savestate_auto_load = "true"' /tmp/tsuchi-asave.cfg || { echo "FAIL: asave both load"; cat /tmp/tsuchi-asave.cfg; exit 1; }
printf '%s\t%s\n' 4 "$ROM" > "$T/cfg/game-asave.txt"
rm -f "$T/args" "$CARD/tsuchi-play.log"
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'savestate_auto' "$T/args" && { echo "FAIL: bad asave applied"; cat "$T/args"; exit 1; }
echo "ok: per-game savestate auto is 0, 1, 2, or 3"

# Per-game overscan. 1 crops. 0 keeps the frame. 2 is not. Aspect is left alone.
printf '%s\t%s\n' 1 "$ROM" > "$T/cfg/game-crop.txt"
rm -f "$T/args" "$CARD/tsuchi-play.log" /tmp/tsuchi-crop.cfg
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'play: video_crop_overscan 1' "$CARD/tsuchi-play.log" || { echo "FAIL: crop not logged"; cat "$CARD/tsuchi-play.log"; exit 1; }
grep -q 'video_crop_overscan = "true"' /tmp/tsuchi-crop.cfg || { echo "FAIL: crop on"; cat /tmp/tsuchi-crop.cfg; exit 1; }
grep -q 'aspect_ratio' /tmp/tsuchi-crop.cfg && { echo "FAIL: crop changed aspect"; cat /tmp/tsuchi-crop.cfg; exit 1; }
grep -q -- '--appendconfig=.*tsuchi-crop.cfg' "$T/args" || { echo "FAIL: crop not passed"; cat "$T/args"; exit 1; }
printf '%s\t%s\n' 0 "$ROM" > "$T/cfg/game-crop.txt"
rm -f /tmp/tsuchi-crop.cfg
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'video_crop_overscan = "false"' /tmp/tsuchi-crop.cfg || { echo "FAIL: crop off"; cat /tmp/tsuchi-crop.cfg; exit 1; }
printf '%s\t%s\n' 2 "$ROM" > "$T/cfg/game-crop.txt"
rm -f "$T/args" "$CARD/tsuchi-play.log"
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'video_crop_overscan' "$T/args" && { echo "FAIL: bad crop applied"; cat "$T/args"; exit 1; }
echo "ok: per-game video_crop_overscan is 0 or 1"

# Per-game audio latency. 64 and 128 are passed. 48 is not. Volume is left alone.
printf '%s\t%s\n' 64 "$ROM" > "$T/cfg/game-latency.txt"
rm -f "$T/args" "$CARD/tsuchi-play.log" /tmp/tsuchi-latency.cfg
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'play: audio_latency 64' "$CARD/tsuchi-play.log" || { echo "FAIL: latency not logged"; cat "$CARD/tsuchi-play.log"; exit 1; }
grep -q 'audio_latency = "64"' /tmp/tsuchi-latency.cfg || { echo "FAIL: latency cfg"; cat /tmp/tsuchi-latency.cfg; exit 1; }
grep -q 'audio_volume\|audio_mute' /tmp/tsuchi-latency.cfg && { echo "FAIL: latency changed volume"; cat /tmp/tsuchi-latency.cfg; exit 1; }
grep -q -- '--appendconfig=.*tsuchi-latency.cfg' "$T/args" || { echo "FAIL: latency not passed"; cat "$T/args"; exit 1; }
printf '%s\t%s\n' 128 "$ROM" > "$T/cfg/game-latency.txt"
rm -f /tmp/tsuchi-latency.cfg
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'audio_latency = "128"' /tmp/tsuchi-latency.cfg || { echo "FAIL: 128 latency"; cat /tmp/tsuchi-latency.cfg; exit 1; }
printf '%s\t%s\n' 48 "$ROM" > "$T/cfg/game-latency.txt"
rm -f "$T/args" "$CARD/tsuchi-play.log"
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'audio_latency' "$T/args" && { echo "FAIL: bad latency applied"; cat "$T/args"; exit 1; }
echo "ok: per-game audio_latency is 32, 64, 96, or 128"

# Per-game vertical sync. 0 is off. 1 is on. 2 is not. Latency is left alone.
printf '%s\t%s\n' 0 "$ROM" > "$T/cfg/game-vsync.txt"
rm -f "$T/args" "$CARD/tsuchi-play.log" /tmp/tsuchi-vsync.cfg
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'play: video_vsync 0' "$CARD/tsuchi-play.log" || { echo "FAIL: vsync not logged"; cat "$CARD/tsuchi-play.log"; exit 1; }
grep -q 'video_vsync = "false"' /tmp/tsuchi-vsync.cfg || { echo "FAIL: vsync off"; cat /tmp/tsuchi-vsync.cfg; exit 1; }
grep -q 'audio_latency\|video_crop' /tmp/tsuchi-vsync.cfg && { echo "FAIL: vsync changed other settings"; cat /tmp/tsuchi-vsync.cfg; exit 1; }
grep -q -- '--appendconfig=.*tsuchi-vsync.cfg' "$T/args" || { echo "FAIL: vsync not passed"; cat "$T/args"; exit 1; }
printf '%s\t%s\n' 1 "$ROM" > "$T/cfg/game-vsync.txt"
rm -f /tmp/tsuchi-vsync.cfg
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'video_vsync = "true"' /tmp/tsuchi-vsync.cfg || { echo "FAIL: vsync on"; cat /tmp/tsuchi-vsync.cfg; exit 1; }
printf '%s\t%s\n' 2 "$ROM" > "$T/cfg/game-vsync.txt"
rm -f "$T/args" "$CARD/tsuchi-play.log"
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'video_vsync' "$T/args" && { echo "FAIL: bad vsync applied"; cat "$T/args"; exit 1; }
echo "ok: per-game video_vsync is 0 or 1"

# Per-game audio sync. 0 is off. 1 is on. 2 is not. Vsync and latency are left alone.
printf '%s\t%s\n' 0 "$ROM" > "$T/cfg/game-audsync.txt"
rm -f "$T/args" "$CARD/tsuchi-play.log" /tmp/tsuchi-audsync.cfg
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'play: audio_sync 0' "$CARD/tsuchi-play.log" || { echo "FAIL: audsync not logged"; cat "$CARD/tsuchi-play.log"; exit 1; }
grep -q 'audio_sync = "false"' /tmp/tsuchi-audsync.cfg || { echo "FAIL: audsync off"; cat /tmp/tsuchi-audsync.cfg; exit 1; }
grep -q 'audio_latency\|video_vsync' /tmp/tsuchi-audsync.cfg && { echo "FAIL: audsync changed other settings"; cat /tmp/tsuchi-audsync.cfg; exit 1; }
grep -q -- '--appendconfig=.*tsuchi-audsync.cfg' "$T/args" || { echo "FAIL: audsync not passed"; cat "$T/args"; exit 1; }
printf '%s\t%s\n' 1 "$ROM" > "$T/cfg/game-audsync.txt"
rm -f /tmp/tsuchi-audsync.cfg
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'audio_sync = "true"' /tmp/tsuchi-audsync.cfg || { echo "FAIL: audsync on"; cat /tmp/tsuchi-audsync.cfg; exit 1; }
printf '%s\t%s\n' 2 "$ROM" > "$T/cfg/game-audsync.txt"
rm -f "$T/args" "$CARD/tsuchi-play.log"
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'audio_sync' "$T/args" && { echo "FAIL: bad audsync applied"; cat "$T/args"; exit 1; }
echo "ok: per-game audio_sync is 0 or 1"

# Per-game black frames. 1 inserts them. 0 does not. 2 is not. Sync settings are left alone.
printf '%s\t%s\n' 1 "$ROM" > "$T/cfg/game-bfi.txt"
rm -f "$T/args" "$CARD/tsuchi-play.log" /tmp/tsuchi-bfi.cfg
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'play: video_black_frame_insertion 1' "$CARD/tsuchi-play.log" || { echo "FAIL: bfi not logged"; cat "$CARD/tsuchi-play.log"; exit 1; }
grep -q 'video_black_frame_insertion = "true"' /tmp/tsuchi-bfi.cfg || { echo "FAIL: bfi on"; cat /tmp/tsuchi-bfi.cfg; exit 1; }
grep -q 'audio_sync\|video_vsync' /tmp/tsuchi-bfi.cfg && { echo "FAIL: bfi changed sync"; cat /tmp/tsuchi-bfi.cfg; exit 1; }
grep -q -- '--appendconfig=.*tsuchi-bfi.cfg' "$T/args" || { echo "FAIL: bfi not passed"; cat "$T/args"; exit 1; }
printf '%s\t%s\n' 0 "$ROM" > "$T/cfg/game-bfi.txt"
rm -f /tmp/tsuchi-bfi.cfg
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'video_black_frame_insertion = "false"' /tmp/tsuchi-bfi.cfg || { echo "FAIL: bfi off"; cat /tmp/tsuchi-bfi.cfg; exit 1; }
printf '%s\t%s\n' 2 "$ROM" > "$T/cfg/game-bfi.txt"
rm -f "$T/args" "$CARD/tsuchi-play.log"
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'video_black_frame_insertion' "$T/args" && { echo "FAIL: bad bfi applied"; cat "$T/args"; exit 1; }
echo "ok: per-game black frame insertion is 0 or 1"

# Per-game rewind step. 2 and 8 are passed. 3 is not. Rewind enable is left alone.
printf '%s\t%s\n' 2 "$ROM" > "$T/cfg/game-rstep.txt"
rm -f "$T/args" "$CARD/tsuchi-play.log" /tmp/tsuchi-rstep.cfg
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'play: rewind_granularity 2' "$CARD/tsuchi-play.log" || { echo "FAIL: rstep not logged"; cat "$CARD/tsuchi-play.log"; exit 1; }
grep -q 'rewind_granularity = "2"' /tmp/tsuchi-rstep.cfg || { echo "FAIL: rstep cfg"; cat /tmp/tsuchi-rstep.cfg; exit 1; }
grep -q 'rewind_enable' /tmp/tsuchi-rstep.cfg && { echo "FAIL: rstep changed rewind"; cat /tmp/tsuchi-rstep.cfg; exit 1; }
grep -q -- '--appendconfig=.*tsuchi-rstep.cfg' "$T/args" || { echo "FAIL: rstep not passed"; cat "$T/args"; exit 1; }
printf '%s\t%s\n' 8 "$ROM" > "$T/cfg/game-rstep.txt"
rm -f /tmp/tsuchi-rstep.cfg
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'rewind_granularity = "8"' /tmp/tsuchi-rstep.cfg || { echo "FAIL: 8 rstep"; cat /tmp/tsuchi-rstep.cfg; exit 1; }
printf '%s\t%s\n' 3 "$ROM" > "$T/cfg/game-rstep.txt"
rm -f "$T/args" "$CARD/tsuchi-play.log"
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'rewind_granularity' "$T/args" && { echo "FAIL: bad rstep applied"; cat "$T/args"; exit 1; }
echo "ok: per-game rewind_granularity is 1, 2, 4, 6, or 8"

# Per-game fast-forward frame skip. 1 skips. 0 does not. 2 is not. The cap is left alone.
printf '%s\t%s\n' 1 "$ROM" > "$T/cfg/game-ffskip.txt"
rm -f "$T/args" "$CARD/tsuchi-play.log" /tmp/tsuchi-ffskip.cfg
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'play: fastforward_frameskip 1' "$CARD/tsuchi-play.log" || { echo "FAIL: ffskip not logged"; cat "$CARD/tsuchi-play.log"; exit 1; }
grep -q 'fastforward_frameskip = "true"' /tmp/tsuchi-ffskip.cfg || { echo "FAIL: ffskip on"; cat /tmp/tsuchi-ffskip.cfg; exit 1; }
grep -q 'fastforward_ratio' /tmp/tsuchi-ffskip.cfg && { echo "FAIL: ffskip changed the cap"; cat /tmp/tsuchi-ffskip.cfg; exit 1; }
grep -q -- '--appendconfig=.*tsuchi-ffskip.cfg' "$T/args" || { echo "FAIL: ffskip not passed"; cat "$T/args"; exit 1; }
printf '%s\t%s\n' 0 "$ROM" > "$T/cfg/game-ffskip.txt"
rm -f /tmp/tsuchi-ffskip.cfg
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'fastforward_frameskip = "false"' /tmp/tsuchi-ffskip.cfg || { echo "FAIL: ffskip off"; cat /tmp/tsuchi-ffskip.cfg; exit 1; }
printf '%s\t%s\n' 2 "$ROM" > "$T/cfg/game-ffskip.txt"
rm -f "$T/args" "$CARD/tsuchi-play.log"
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'fastforward_frameskip' "$T/args" && { echo "FAIL: bad ffskip applied"; cat "$T/args"; exit 1; }
echo "ok: per-game fastforward_frameskip is 0 or 1"

# Per-game hard sync. 2 is on with 2 frames. 0 is off with no frame count. 4 is not.
printf '%s\t%s\n' 2 "$ROM" > "$T/cfg/game-hsync.txt"
rm -f "$T/args" "$CARD/tsuchi-play.log" /tmp/tsuchi-hsync.cfg
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'play: video_hard_sync 2' "$CARD/tsuchi-play.log" || { echo "FAIL: hsync not logged"; cat "$CARD/tsuchi-play.log"; exit 1; }
grep -q 'video_hard_sync = "true"' /tmp/tsuchi-hsync.cfg || { echo "FAIL: hsync on"; cat /tmp/tsuchi-hsync.cfg; exit 1; }
grep -q 'video_hard_sync_frames = "2"' /tmp/tsuchi-hsync.cfg || { echo "FAIL: hsync frames"; cat /tmp/tsuchi-hsync.cfg; exit 1; }
grep -q 'video_vsync' /tmp/tsuchi-hsync.cfg && { echo "FAIL: hsync changed vsync"; cat /tmp/tsuchi-hsync.cfg; exit 1; }
grep -q -- '--appendconfig=.*tsuchi-hsync.cfg' "$T/args" || { echo "FAIL: hsync not passed"; cat "$T/args"; exit 1; }
printf '%s\t%s\n' 0 "$ROM" > "$T/cfg/game-hsync.txt"
rm -f /tmp/tsuchi-hsync.cfg
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'video_hard_sync = "false"' /tmp/tsuchi-hsync.cfg || { echo "FAIL: hsync off"; cat /tmp/tsuchi-hsync.cfg; exit 1; }
grep -q 'video_hard_sync_frames' /tmp/tsuchi-hsync.cfg && { echo "FAIL: frames while off"; cat /tmp/tsuchi-hsync.cfg; exit 1; }
printf '%s\t%s\n' 4 "$ROM" > "$T/cfg/game-hsync.txt"
rm -f "$T/args" "$CARD/tsuchi-play.log"
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'video_hard_sync' "$T/args" && { echo "FAIL: bad hsync applied"; cat "$T/args"; exit 1; }
echo "ok: per-game video_hard_sync is 0 or 1-3"

# Per-game output rate. 44100 and 48000 are passed. 22050 is not.
printf '%s\t%s\n' 44100 "$ROM" > "$T/cfg/game-arate.txt"
rm -f "$T/args" "$CARD/tsuchi-play.log" /tmp/tsuchi-arate.cfg
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'play: audio_out_rate 44100' "$CARD/tsuchi-play.log" || { echo "FAIL: arate not logged"; cat "$CARD/tsuchi-play.log"; exit 1; }
grep -q 'audio_out_rate = "44100"' /tmp/tsuchi-arate.cfg || { echo "FAIL: arate cfg"; cat /tmp/tsuchi-arate.cfg; exit 1; }
grep -q 'audio_latency\|audio_sync' /tmp/tsuchi-arate.cfg && { echo "FAIL: arate changed other audio"; cat /tmp/tsuchi-arate.cfg; exit 1; }
grep -q -- '--appendconfig=.*tsuchi-arate.cfg' "$T/args" || { echo "FAIL: arate not passed"; cat "$T/args"; exit 1; }
printf '%s\t%s\n' 48000 "$ROM" > "$T/cfg/game-arate.txt"
rm -f /tmp/tsuchi-arate.cfg
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'audio_out_rate = "48000"' /tmp/tsuchi-arate.cfg || { echo "FAIL: 48000"; cat /tmp/tsuchi-arate.cfg; exit 1; }
printf '%s\t%s\n' 22050 "$ROM" > "$T/cfg/game-arate.txt"
rm -f "$T/args" "$CARD/tsuchi-play.log"
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'audio_out_rate' "$T/args" && { echo "FAIL: bad arate applied"; cat "$T/args"; exit 1; }
echo "ok: per-game audio_out_rate is 44100 or 48000"

# Per-game swapchain count. 2 and 3 are passed. 1 is not. Vsync and hard sync are left alone.
printf '%s\t%s\n' 2 "$ROM" > "$T/cfg/game-chain.txt"
rm -f "$T/args" "$CARD/tsuchi-play.log" /tmp/tsuchi-chain.cfg
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'play: video_max_swapchain_images 2' "$CARD/tsuchi-play.log" || { echo "FAIL: chain not logged"; cat "$CARD/tsuchi-play.log"; exit 1; }
grep -q 'video_max_swapchain_images = "2"' /tmp/tsuchi-chain.cfg || { echo "FAIL: chain cfg"; cat /tmp/tsuchi-chain.cfg; exit 1; }
grep -q 'video_vsync\|video_hard_sync' /tmp/tsuchi-chain.cfg && { echo "FAIL: chain changed sync"; cat /tmp/tsuchi-chain.cfg; exit 1; }
grep -q -- '--appendconfig=.*tsuchi-chain.cfg' "$T/args" || { echo "FAIL: chain not passed"; cat "$T/args"; exit 1; }
printf '%s\t%s\n' 3 "$ROM" > "$T/cfg/game-chain.txt"
rm -f /tmp/tsuchi-chain.cfg
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'video_max_swapchain_images = "3"' /tmp/tsuchi-chain.cfg || { echo "FAIL: 3 images"; cat /tmp/tsuchi-chain.cfg; exit 1; }
printf '%s\t%s\n' 1 "$ROM" > "$T/cfg/game-chain.txt"
rm -f "$T/args" "$CARD/tsuchi-play.log"
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'video_max_swapchain_images' "$T/args" && { echo "FAIL: bad chain applied"; cat "$T/args"; exit 1; }
echo "ok: per-game swapchain images are 2 or 3"

# Per-game slot advance. 1 moves on. 0 stays. 2 is not. Auto save and load are left alone.
printf '%s\t%s\n' 1 "$ROM" > "$T/cfg/game-sindex.txt"
rm -f "$T/args" "$CARD/tsuchi-play.log" /tmp/tsuchi-sindex.cfg
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'play: savestate_auto_index 1' "$CARD/tsuchi-play.log" || { echo "FAIL: sindex not logged"; cat "$CARD/tsuchi-play.log"; exit 1; }
grep -q 'savestate_auto_index = "true"' /tmp/tsuchi-sindex.cfg || { echo "FAIL: sindex on"; cat /tmp/tsuchi-sindex.cfg; exit 1; }
grep -q 'savestate_auto_save\|savestate_auto_load' /tmp/tsuchi-sindex.cfg && { echo "FAIL: sindex changed auto save"; cat /tmp/tsuchi-sindex.cfg; exit 1; }
grep -q -- '--appendconfig=.*tsuchi-sindex.cfg' "$T/args" || { echo "FAIL: sindex not passed"; cat "$T/args"; exit 1; }
printf '%s\t%s\n' 0 "$ROM" > "$T/cfg/game-sindex.txt"
rm -f /tmp/tsuchi-sindex.cfg
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'savestate_auto_index = "false"' /tmp/tsuchi-sindex.cfg || { echo "FAIL: sindex off"; cat /tmp/tsuchi-sindex.cfg; exit 1; }
printf '%s\t%s\n' 2 "$ROM" > "$T/cfg/game-sindex.txt"
rm -f "$T/args" "$CARD/tsuchi-play.log"
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'savestate_auto_index' "$T/args" && { echo "FAIL: bad sindex applied"; cat "$T/args"; exit 1; }
echo "ok: per-game savestate_auto_index is 0 or 1"

# Per-game timing skew. 5 is 0.05. 10 is 0.10. 1 is not. Latency and rate are left alone.
printf '%s\t%s\n' 5 "$ROM" > "$T/cfg/game-skew.txt"
rm -f "$T/args" "$CARD/tsuchi-play.log" /tmp/tsuchi-skew.cfg
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'play: audio_max_timing_skew 5' "$CARD/tsuchi-play.log" || { echo "FAIL: skew not logged"; cat "$CARD/tsuchi-play.log"; exit 1; }
grep -q 'audio_max_timing_skew = "0.05"' /tmp/tsuchi-skew.cfg || { echo "FAIL: skew cfg"; cat /tmp/tsuchi-skew.cfg; exit 1; }
grep -q 'audio_latency\|audio_out_rate\|audio_sync' /tmp/tsuchi-skew.cfg && { echo "FAIL: skew changed other audio"; cat /tmp/tsuchi-skew.cfg; exit 1; }
grep -q -- '--appendconfig=.*tsuchi-skew.cfg' "$T/args" || { echo "FAIL: skew not passed"; cat "$T/args"; exit 1; }
printf '%s\t%s\n' 10 "$ROM" > "$T/cfg/game-skew.txt"
rm -f /tmp/tsuchi-skew.cfg
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'audio_max_timing_skew = "0.10"' /tmp/tsuchi-skew.cfg || { echo "FAIL: 0.10 skew"; cat /tmp/tsuchi-skew.cfg; exit 1; }
printf '%s\t%s\n' 1 "$ROM" > "$T/cfg/game-skew.txt"
rm -f "$T/args" "$CARD/tsuchi-play.log"
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'audio_max_timing_skew' "$T/args" && { echo "FAIL: bad skew applied"; cat "$T/args"; exit 1; }
echo "ok: per-game audio_max_timing_skew is 0, 2, 5, or 10"

# Per-game SRAM interval. 0 is stored. 60 and 300 pass. 15 does not.
# Save-state auto save, load, and slot advance stay out of this cfg.
printf '%s\t%s\n' 60 "$ROM" > "$T/cfg/game-sram.txt"
rm -f "$T/args" "$CARD/tsuchi-play.log" /tmp/tsuchi-sram.cfg
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'play: autosave_interval 60' "$CARD/tsuchi-play.log" || { echo "FAIL: sram not logged"; cat "$CARD/tsuchi-play.log"; exit 1; }
grep -q 'autosave_interval = "60"' /tmp/tsuchi-sram.cfg || { echo "FAIL: sram cfg"; cat /tmp/tsuchi-sram.cfg; exit 1; }
grep -q 'savestate_auto_save\|savestate_auto_load\|savestate_auto_index' /tmp/tsuchi-sram.cfg && { echo "FAIL: sram changed save states"; cat /tmp/tsuchi-sram.cfg; exit 1; }
grep -q -- '--appendconfig=.*tsuchi-sram.cfg' "$T/args" || { echo "FAIL: sram not passed"; cat "$T/args"; exit 1; }
printf '%s\t%s\n' 0 "$ROM" > "$T/cfg/game-sram.txt"
rm -f /tmp/tsuchi-sram.cfg
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'autosave_interval = "0"' /tmp/tsuchi-sram.cfg || { echo "FAIL: zero sram"; cat /tmp/tsuchi-sram.cfg; exit 1; }
printf '%s\t%s\n' 300 "$ROM" > "$T/cfg/game-sram.txt"
rm -f /tmp/tsuchi-sram.cfg
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'autosave_interval = "300"' /tmp/tsuchi-sram.cfg || { echo "FAIL: 300 sram"; cat /tmp/tsuchi-sram.cfg; exit 1; }
printf '%s\t%s\n' 15 "$ROM" > "$T/cfg/game-sram.txt"
rm -f "$T/args" "$CARD/tsuchi-play.log"
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'autosave_interval' "$T/args" && { echo "FAIL: bad sram applied"; cat "$T/args"; exit 1; }
echo "ok: per-game autosave_interval is 0, 10, 30, 60, or 300"

# Per-game swap interval. 1, 2, 3, and 4 pass. 0 does not.
# Vertical sync, hard sync, and swapchain count stay out of this cfg.
printf '%s\t%s\n' 2 "$ROM" > "$T/cfg/game-vswap.txt"
rm -f "$T/args" "$CARD/tsuchi-play.log" /tmp/tsuchi-vswap.cfg
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'play: video_swap_interval 2' "$CARD/tsuchi-play.log" || { echo "FAIL: vswap not logged"; cat "$CARD/tsuchi-play.log"; exit 1; }
grep -q 'video_swap_interval = "2"' /tmp/tsuchi-vswap.cfg || { echo "FAIL: vswap cfg"; cat /tmp/tsuchi-vswap.cfg; exit 1; }
grep -q 'video_vsync\|video_hard_sync\|video_max_swapchain_images' /tmp/tsuchi-vswap.cfg && { echo "FAIL: vswap changed other video"; cat /tmp/tsuchi-vswap.cfg; exit 1; }
grep -q -- '--appendconfig=.*tsuchi-vswap.cfg' "$T/args" || { echo "FAIL: vswap not passed"; cat "$T/args"; exit 1; }
printf '%s\t%s\n' 4 "$ROM" > "$T/cfg/game-vswap.txt"
rm -f /tmp/tsuchi-vswap.cfg
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'video_swap_interval = "4"' /tmp/tsuchi-vswap.cfg || { echo "FAIL: interval 4"; cat /tmp/tsuchi-vswap.cfg; exit 1; }
printf '%s\t%s\n' 0 "$ROM" > "$T/cfg/game-vswap.txt"
rm -f "$T/args" "$CARD/tsuchi-play.log"
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'video_swap_interval' "$T/args" && { echo "FAIL: bad vswap applied"; cat "$T/args"; exit 1; }
echo "ok: per-game video_swap_interval is 1, 2, 3, or 4"

# Per-game input poll. 0 is early and is stored. 2 is late. 3 is not.
# Frame delay, run-ahead, and hard sync stay out of this cfg.
printf '%s\t%s\n' 0 "$ROM" > "$T/cfg/game-ipoll.txt"
rm -f "$T/args" "$CARD/tsuchi-play.log" /tmp/tsuchi-ipoll.cfg
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'play: input_poll_type_behavior 0' "$CARD/tsuchi-play.log" || { echo "FAIL: ipoll not logged"; cat "$CARD/tsuchi-play.log"; exit 1; }
grep -q 'input_poll_type_behavior = "0"' /tmp/tsuchi-ipoll.cfg || { echo "FAIL: ipoll cfg"; cat /tmp/tsuchi-ipoll.cfg; exit 1; }
grep -q 'video_frame_delay\|run_ahead_\|video_hard_sync' /tmp/tsuchi-ipoll.cfg && { echo "FAIL: ipoll changed latency"; cat /tmp/tsuchi-ipoll.cfg; exit 1; }
grep -q -- '--appendconfig=.*tsuchi-ipoll.cfg' "$T/args" || { echo "FAIL: ipoll not passed"; cat "$T/args"; exit 1; }
printf '%s\t%s\n' 2 "$ROM" > "$T/cfg/game-ipoll.txt"
rm -f /tmp/tsuchi-ipoll.cfg
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'input_poll_type_behavior = "2"' /tmp/tsuchi-ipoll.cfg || { echo "FAIL: late poll"; cat /tmp/tsuchi-ipoll.cfg; exit 1; }
printf '%s\t%s\n' 3 "$ROM" > "$T/cfg/game-ipoll.txt"
rm -f "$T/args" "$CARD/tsuchi-play.log"
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'input_poll_type_behavior' "$T/args" && { echo "FAIL: bad ipoll applied"; cat "$T/args"; exit 1; }
echo "ok: per-game input_poll_type_behavior is 0, 1, or 2"

# Per-game rewind buffer. 50 and 100 pass. 15 does not.
# Rewind enable and rewind step stay out of this cfg.
printf '%s\t%s\n' 50 "$ROM" > "$T/cfg/game-rbuf.txt"
rm -f "$T/args" "$CARD/tsuchi-play.log" /tmp/tsuchi-rbuf.cfg
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'play: rewind_buffer_size 50' "$CARD/tsuchi-play.log" || { echo "FAIL: rbuf not logged"; cat "$CARD/tsuchi-play.log"; exit 1; }
grep -q 'rewind_buffer_size = "50"' /tmp/tsuchi-rbuf.cfg || { echo "FAIL: rbuf cfg"; cat /tmp/tsuchi-rbuf.cfg; exit 1; }
grep -q 'rewind_enable\|rewind_granularity' /tmp/tsuchi-rbuf.cfg && { echo "FAIL: rbuf changed rewind"; cat /tmp/tsuchi-rbuf.cfg; exit 1; }
grep -q -- '--appendconfig=.*tsuchi-rbuf.cfg' "$T/args" || { echo "FAIL: rbuf not passed"; cat "$T/args"; exit 1; }
printf '%s\t%s\n' 100 "$ROM" > "$T/cfg/game-rbuf.txt"
rm -f /tmp/tsuchi-rbuf.cfg
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'rewind_buffer_size = "100"' /tmp/tsuchi-rbuf.cfg || { echo "FAIL: 100 MB buffer"; cat /tmp/tsuchi-rbuf.cfg; exit 1; }
printf '%s\t%s\n' 15 "$ROM" > "$T/cfg/game-rbuf.txt"
rm -f "$T/args" "$CARD/tsuchi-play.log"
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'rewind_buffer_size' "$T/args" && { echo "FAIL: bad rbuf applied"; cat "$T/args"; exit 1; }
echo "ok: per-game rewind_buffer_size is 10, 20, 50, or 100"

# Per-game resampler. 1 is nearest. 0 is sinc. 2 is not.
# Latency, rate, sync, volume, and mute stay out of this cfg.
printf '%s\t%s\n' 1 "$ROM" > "$T/cfg/game-resamp.txt"
rm -f "$T/args" "$CARD/tsuchi-play.log" /tmp/tsuchi-resamp.cfg
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'play: audio_resampler 1' "$CARD/tsuchi-play.log" || { echo "FAIL: resamp not logged"; cat "$CARD/tsuchi-play.log"; exit 1; }
grep -q 'audio_resampler = "nearest"' /tmp/tsuchi-resamp.cfg || { echo "FAIL: resamp cfg"; cat /tmp/tsuchi-resamp.cfg; exit 1; }
grep -q 'audio_latency\|audio_out_rate\|audio_sync\|audio_volume\|audio_mute\|audio_max_timing_skew' /tmp/tsuchi-resamp.cfg && { echo "FAIL: resamp changed other audio"; cat /tmp/tsuchi-resamp.cfg; exit 1; }
grep -q -- '--appendconfig=.*tsuchi-resamp.cfg' "$T/args" || { echo "FAIL: resamp not passed"; cat "$T/args"; exit 1; }
printf '%s\t%s\n' 0 "$ROM" > "$T/cfg/game-resamp.txt"
rm -f /tmp/tsuchi-resamp.cfg
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'audio_resampler = "sinc"' /tmp/tsuchi-resamp.cfg || { echo "FAIL: sinc resampler"; cat /tmp/tsuchi-resamp.cfg; exit 1; }
printf '%s\t%s\n' 2 "$ROM" > "$T/cfg/game-resamp.txt"
rm -f "$T/args" "$CARD/tsuchi-play.log"
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'audio_resampler' "$T/args" && { echo "FAIL: bad resamp applied"; cat "$T/args"; exit 1; }
echo "ok: per-game audio_resampler is sinc or nearest"

# Per-game max frame latency. 1 and 3 pass. 0 does not.
# Vsync, hard sync, swap interval, swapchain, and frame delay stay out of this cfg.
printf '%s\t%s\n' 1 "$ROM" > "$T/cfg/game-mlat.txt"
rm -f "$T/args" "$CARD/tsuchi-play.log" /tmp/tsuchi-mlat.cfg
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'play: video_max_frame_latency 1' "$CARD/tsuchi-play.log" || { echo "FAIL: mlat not logged"; cat "$CARD/tsuchi-play.log"; exit 1; }
grep -q 'video_max_frame_latency = "1"' /tmp/tsuchi-mlat.cfg || { echo "FAIL: mlat cfg"; cat /tmp/tsuchi-mlat.cfg; exit 1; }
grep -q 'video_vsync\|video_hard_sync\|video_swap_interval\|video_max_swapchain_images\|video_frame_delay' /tmp/tsuchi-mlat.cfg && { echo "FAIL: mlat changed other video"; cat /tmp/tsuchi-mlat.cfg; exit 1; }
grep -q -- '--appendconfig=.*tsuchi-mlat.cfg' "$T/args" || { echo "FAIL: mlat not passed"; cat "$T/args"; exit 1; }
printf '%s\t%s\n' 3 "$ROM" > "$T/cfg/game-mlat.txt"
rm -f /tmp/tsuchi-mlat.cfg
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'video_max_frame_latency = "3"' /tmp/tsuchi-mlat.cfg || { echo "FAIL: latency 3"; cat /tmp/tsuchi-mlat.cfg; exit 1; }
printf '%s\t%s\n' 0 "$ROM" > "$T/cfg/game-mlat.txt"
rm -f "$T/args" "$CARD/tsuchi-play.log"
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'video_max_frame_latency' "$T/args" && { echo "FAIL: bad mlat applied"; cat "$T/args"; exit 1; }
echo "ok: per-game video_max_frame_latency is 1, 2, or 3"

# Per-game turbo period. 6 and 10 pass. 3 does not.
# Turbo mode and the turbo button stay out of this cfg.
printf '%s\t%s\n' 6 "$ROM" > "$T/cfg/game-tper.txt"
rm -f "$T/args" "$CARD/tsuchi-play.log" /tmp/tsuchi-tper.cfg
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'play: input_turbo_period 6' "$CARD/tsuchi-play.log" || { echo "FAIL: tper not logged"; cat "$CARD/tsuchi-play.log"; exit 1; }
grep -q 'input_turbo_period = "6"' /tmp/tsuchi-tper.cfg || { echo "FAIL: tper cfg"; cat /tmp/tsuchi-tper.cfg; exit 1; }
grep -q 'input_turbo_mode\|input_turbo_default_button' /tmp/tsuchi-tper.cfg && { echo "FAIL: tper changed turbo mode"; cat /tmp/tsuchi-tper.cfg; exit 1; }
grep -q -- '--appendconfig=.*tsuchi-tper.cfg' "$T/args" || { echo "FAIL: tper not passed"; cat "$T/args"; exit 1; }
printf '%s\t%s\n' 10 "$ROM" > "$T/cfg/game-tper.txt"
rm -f /tmp/tsuchi-tper.cfg
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'input_turbo_period = "10"' /tmp/tsuchi-tper.cfg || { echo "FAIL: period 10"; cat /tmp/tsuchi-tper.cfg; exit 1; }
printf '%s\t%s\n' 3 "$ROM" > "$T/cfg/game-tper.txt"
rm -f "$T/args" "$CARD/tsuchi-play.log"
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'input_turbo_period' "$T/args" && { echo "FAIL: bad tper applied"; cat "$T/args"; exit 1; }
echo "ok: per-game input_turbo_period is 2, 4, 6, 8, or 10"

# Per-game rate control. 1 is on. 0 is off and is stored. 2 is not.
# Sync, latency, rate, resampler, skew, volume, and mute stay out of this cfg.
printf '%s\t%s\n' 1 "$ROM" > "$T/cfg/game-rctl.txt"
rm -f "$T/args" "$CARD/tsuchi-play.log" /tmp/tsuchi-rctl.cfg
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'play: audio_rate_control 1' "$CARD/tsuchi-play.log" || { echo "FAIL: rctl not logged"; cat "$CARD/tsuchi-play.log"; exit 1; }
grep -q 'audio_rate_control = "true"' /tmp/tsuchi-rctl.cfg || { echo "FAIL: rctl cfg"; cat /tmp/tsuchi-rctl.cfg; exit 1; }
grep -q 'audio_sync\|audio_latency\|audio_out_rate\|audio_resampler\|audio_max_timing_skew\|audio_volume\|audio_mute' /tmp/tsuchi-rctl.cfg && { echo "FAIL: rctl changed other audio"; cat /tmp/tsuchi-rctl.cfg; exit 1; }
grep -q -- '--appendconfig=.*tsuchi-rctl.cfg' "$T/args" || { echo "FAIL: rctl not passed"; cat "$T/args"; exit 1; }
printf '%s\t%s\n' 0 "$ROM" > "$T/cfg/game-rctl.txt"
rm -f /tmp/tsuchi-rctl.cfg
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'audio_rate_control = "false"' /tmp/tsuchi-rctl.cfg || { echo "FAIL: rate control off"; cat /tmp/tsuchi-rctl.cfg; exit 1; }
printf '%s\t%s\n' 2 "$ROM" > "$T/cfg/game-rctl.txt"
rm -f "$T/args" "$CARD/tsuchi-play.log"
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'audio_rate_control' "$T/args" && { echo "FAIL: bad rctl applied"; cat "$T/args"; exit 1; }
echo "ok: per-game audio_rate_control is 0 or 1"

# Per-game automatic frame delay. 1 is on. 0 is off and is stored. 2 is not.
# The manual delay, max frame latency, run-ahead, and hard sync stay out of this cfg.
printf '%s\t%s\n' 1 "$ROM" > "$T/cfg/game-fdauto.txt"
rm -f "$T/args" "$CARD/tsuchi-play.log" /tmp/tsuchi-fdauto.cfg
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'play: video_frame_delay_auto 1' "$CARD/tsuchi-play.log" || { echo "FAIL: fdauto not logged"; cat "$CARD/tsuchi-play.log"; exit 1; }
grep -q 'video_frame_delay_auto = "true"' /tmp/tsuchi-fdauto.cfg || { echo "FAIL: fdauto cfg"; cat /tmp/tsuchi-fdauto.cfg; exit 1; }
grep -q 'video_frame_delay = \|video_max_frame_latency\|run_ahead_\|video_hard_sync' /tmp/tsuchi-fdauto.cfg && { echo "FAIL: fdauto changed other latency"; cat /tmp/tsuchi-fdauto.cfg; exit 1; }
grep -q -- '--appendconfig=.*tsuchi-fdauto.cfg' "$T/args" || { echo "FAIL: fdauto not passed"; cat "$T/args"; exit 1; }
printf '%s\t%s\n' 0 "$ROM" > "$T/cfg/game-fdauto.txt"
rm -f /tmp/tsuchi-fdauto.cfg
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'video_frame_delay_auto = "false"' /tmp/tsuchi-fdauto.cfg || { echo "FAIL: auto delay off"; cat /tmp/tsuchi-fdauto.cfg; exit 1; }
printf '%s\t%s\n' 2 "$ROM" > "$T/cfg/game-fdauto.txt"
rm -f "$T/args" "$CARD/tsuchi-play.log"
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'video_frame_delay_auto' "$T/args" && { echo "FAIL: bad fdauto applied"; cat "$T/args"; exit 1; }
echo "ok: per-game video_frame_delay_auto is 0 or 1"

# Per-game turbo mode. 2 is toggle. 0 is classic and is stored. 3 is not.
# The turbo period and turbo button stay out of this cfg.
printf '%s\t%s\n' 2 "$ROM" > "$T/cfg/game-tmode.txt"
rm -f "$T/args" "$CARD/tsuchi-play.log" /tmp/tsuchi-tmode.cfg
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'play: input_turbo_mode 2' "$CARD/tsuchi-play.log" || { echo "FAIL: tmode not logged"; cat "$CARD/tsuchi-play.log"; exit 1; }
grep -q 'input_turbo_mode = "2"' /tmp/tsuchi-tmode.cfg || { echo "FAIL: tmode cfg"; cat /tmp/tsuchi-tmode.cfg; exit 1; }
grep -q 'input_turbo_period\|input_turbo_default_button' /tmp/tsuchi-tmode.cfg && { echo "FAIL: tmode changed period"; cat /tmp/tsuchi-tmode.cfg; exit 1; }
grep -q -- '--appendconfig=.*tsuchi-tmode.cfg' "$T/args" || { echo "FAIL: tmode not passed"; cat "$T/args"; exit 1; }
printf '%s\t%s\n' 0 "$ROM" > "$T/cfg/game-tmode.txt"
rm -f /tmp/tsuchi-tmode.cfg
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'input_turbo_mode = "0"' /tmp/tsuchi-tmode.cfg || { echo "FAIL: classic turbo"; cat /tmp/tsuchi-tmode.cfg; exit 1; }
printf '%s\t%s\n' 3 "$ROM" > "$T/cfg/game-tmode.txt"
rm -f "$T/args" "$CARD/tsuchi-play.log"
TSUCHI_CONFIG=$T/cfg sh "$CARD/System/play.sh" FC fceumm_libretro.so "$ROM" >/dev/null 2>&1 || true
grep -q 'input_turbo_mode' "$T/args" && { echo "FAIL: bad tmode applied"; cat "$T/args"; exit 1; }
echo "ok: per-game input_turbo_mode is 0, 1, or 2"
echo "PASS test-play-args"
