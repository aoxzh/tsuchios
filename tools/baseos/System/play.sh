#!/bin/sh
# Run one game. Invoked by tsuchi as:
#
#   play.sh <system-id> <core-file-name> <rom-path>
#
# Two runtimes, in order of preference:
#
#   1. stock 32-bit RetroArch  -- /mnt/system/stock/deep/retro (card 1)
#      The Anbernic stock-mod appfs: RetroArch 1.22 + 91 cores + shaders and
#      overlays + the vendor Mali GL stack. Real GPU, so filters work.
#      See docs/retroarch-arch.md.
#   2. MinUI (minarch.elf)     -- kept as a fallback; it segfaults on BaseOS
#      (its SDL2 mali-fbdev winsys cannot create a window on fb0).
#
# Cores and the runtime live on card 1 (read-only); saves go to the card that
# holds the ROM.

SYS="$1"
CORE="$2"
ROM="$3"
MODE=run
if [ "$SYS" = "--list" ]; then MODE=list; SYS="$2"; CORE=; ROM=; fi

HERE=$(cd "$(dirname "$0")" 2>/dev/null && pwd)
CARD=$(cd "$HERE/.." 2>/dev/null && pwd)

# BaseOS unmounts TF1's FAT partition after reading baseos.conf. The runtime
# and the cores live there (read-only), so bring it back for the launch.
if [ ! -d /mnt/system/Emus ] && [ -b /dev/mmcblk0p7 ]; then
    mkdir -p /mnt/system 2>/dev/null
    mountpoint -q /mnt/system 2>/dev/null || \
        mount -t vfat -o ro,utf8,shortname=mixed /dev/mmcblk0p7 /mnt/system 2>/dev/null || true
fi

# Writable area: the card that carries the ROM wins, else the launcher card.
DATA=""
for d in /mnt/sdcard "$CARD"; do
    # not `test -w`: BusyBox answers yes for root on a read-only mount
    mkdir -p "$d/Saves" 2>/dev/null && ( : >>"$d/Saves/.wtest" ) 2>/dev/null && rm -f "$d/Saves/.wtest" && DATA="$d" && break
done
[ -n "$DATA" ] || DATA="$CARD"
LOG="$DATA/tsuchi-play.log"
echo "play: sys=$SYS core=$CORE rom=$ROM" >> "$LOG" 2>/dev/null

if [ "$MODE" = run ] && [ ! -f "$ROM" ]; then
    echo "play: rom not found: $ROM" >> "$LOG" 2>/dev/null
    exit 2
fi

# Preferred core per system, then whatever the caller asked for.
case "$SYS" in
    FC|FDS)          CANDS="fceumm $CORE" ;;
    NDS)             CANDS="melonds desmume2015 $CORE" ;;
    PSP)             CANDS="ppsspp $CORE" ;;
    N64)             CANDS="mupen64plus_next parallel_n64 $CORE" ;;
    DREAMCAST)       CANDS="flycast flycastvl $CORE" ;;
    SATURN)          CANDS="yabasanshiro yabause mednafen_saturn $CORE" ;;
    NEOCD)           CANDS="neocd $CORE" ;;
    JAVA)            CANDS="freej2me $CORE" ;;
    GW)              CANDS="gw $CORE" ;;
    VECTREX)         CANDS="vecx $CORE" ;;
    INTELLIVISION)   CANDS="freeintv $CORE" ;;
    ODYSSEY2)        CANDS="o2em $CORE" ;;
    CHANNELF)        CANDS="freechaf $CORE" ;;
    SUPERVISION)     CANDS="potator $CORE" ;;
    MEGADUCK)        CANDS="sameduck $CORE" ;;
    VIRCON32)        CANDS="vircon32 $CORE" ;;
    3DO)             CANDS="opera $CORE" ;;
    JAGUAR)          CANDS="virtualjaguar $CORE" ;;
    CDI)             CANDS="same_cdi $CORE" ;;
    PCFX)            CANDS="mednafen_pcfx $CORE" ;;
    SFC)             CANDS="snes9x2005_plus snes9x supafaust $CORE" ;;
    GB|GBC|SGB)      CANDS="gambatte $CORE" ;;
    GBA)             CANDS="mgba gpsp $CORE" ;;
    MD|GEN|32X|SMS|GG|SEGACD) CANDS="genesis_plus_gx picodrive $CORE" ;;
    PS)              CANDS="pcsx_rearmed $CORE" ;;
    NGP|NGPC)        CANDS="race mednafen_ngp $CORE" ;;
    PCE|PCECD)       CANDS="mednafen_pce_fast $CORE" ;;
    WS)              CANDS="mednafen_wswan $CORE" ;;
    VB)              CANDS="mednafen_vb $CORE" ;;
    NEOGEO|CPS1|CPS2|CPS3|FBNEO|MAME|VARCADE|HBMAME) CANDS="fbneo fbalpha2012 $CORE" ;;
    A2600)           CANDS="stella2014 $CORE" ;;
    A5200)           CANDS="a5200 $CORE" ;;
    A7800)           CANDS="prosystem $CORE" ;;
    LYNX)            CANDS="handy $CORE" ;;
    MSX)             CANDS="bluemsx $CORE" ;;
    PICO)            CANDS="fake08 $CORE" ;;
    *)               CANDS="$CORE" ;;
esac

# --list: print the cores play.sh would try for one system, but only the ones
# that exist in the stock runtime. The launcher's 游戏选项 page calls this so
# the per-system core table lives in one place.
if [ "$MODE" = list ]; then
    _stock=
    for d in "$CARD/stock" /mnt/system/stock /mnt/sdcard/stock /mnt/vendor; do
        [ -x "$d/deep/retro/retroarch" ] && { _stock="$d"; break; }
    done
    [ -n "$_stock" ] || exit 0
    for want in $CANDS; do
        case "$want" in
            *_libretro.so) _n=${want%_libretro.so} ;;
            *.so|"")       continue ;;
            *)             _n=$want ;;
        esac
        [ -f "$_stock/deep/retro/cores/${_n}_libretro.so" ] && printf '%s\n' "$_n"
    done
    exit 0
fi

# Per-game core override, written by the launcher's 游戏选项 page: one
# "core<TAB>rom path" line per game. Try it before the system defaults; if
# that core is no longer installed the loop below skips it like any other
# missing candidate.
_cfg="${TSUCHI_CONFIG:-/data/tsuchi}/game-cores.txt"
if [ -f "$_cfg" ]; then
    _tab=$(printf '\t') _ovr=
    while IFS="$_tab" read -r _c _r; do
        [ "$_r" = "$ROM" ] && { _ovr=$_c; break; }
    done < "$_cfg"
    if [ -n "$_ovr" ]; then
        CANDS="$_ovr $CANDS"
        echo "play: core override $_ovr" >> "$LOG" 2>/dev/null
    fi
fi

# Per-game CPU mode, "0|1|2<TAB>rom". 0 power-save, 1 balanced, 2 performance.
# Missing line keeps the global setting. Sysfs is written only when this
# kernel exports a governor; the log line is what tests check.
_govf="${TSUCHI_CONFIG:-/data/tsuchi}/game-gov.txt"
if [ -f "$_govf" ]; then
    _tab=$(printf '\t')
    _g=
    while IFS="$_tab" read -r _m _r; do
        [ "$_r" = "$ROM" ] && { _g=$_m; break; }
    done < "$_govf"
    case "$_g" in
        0|1|2)
            echo "play: governor $_g" >> "$LOG" 2>/dev/null
            _base=/sys/devices/system/cpu/cpufreq/policy0
            [ -d "$_base" ] || _base=/sys/devices/system/cpu/cpu0/cpufreq
            if [ -w "$_base/scaling_governor" ]; then
                _name=ondemand
                case "$_g" in
                    2) _name=performance ;;
                    0) grep -q conservative "$_base/scaling_available_governors" 2>/dev/null && _name=conservative ;;
                esac
                printf '%s' "$_name" > "$_base/scaling_governor" 2>/dev/null || true
            fi
            ;;
    esac
fi

# Per-game RetroArch video_threaded, "0|1<TAB>rom". 0 is one thread, 1 is on.
# No line leaves RetroArch's own default. This is not an on-screen overlay.
VTHREAD_CFG=
_vtf="${TSUCHI_CONFIG:-/data/tsuchi}/game-thread.txt"
if [ -f "$_vtf" ]; then
    _tab=$(printf '\t')
    _vt=
    while IFS="$_tab" read -r _m _r; do
        [ "$_r" = "$ROM" ] && { _vt=$_m; break; }
    done < "$_vtf"
    case "$_vt" in
        0|1)
            echo "play: video_threaded $_vt" >> "$LOG" 2>/dev/null
            VTHREAD_CFG=/tmp/tsuchi-vthread.cfg
            if [ "$_vt" = 1 ]; then _tv=true; else _tv=false; fi
            printf 'video_threaded = "%s"\n' "$_tv" > "$VTHREAD_CFG"
            ;;
    esac
fi

# Per-game integer scaling, "0|1<TAB>rom". 1 sets video_scale_integer.
# No line leaves RetroArch's own default. This is not an on-screen overlay.
ISCALE_CFG=
_scf="${TSUCHI_CONFIG:-/data/tsuchi}/game-scale.txt"
if [ -f "$_scf" ]; then
    _tab=$(printf '\t')
    _sc=
    while IFS="$_tab" read -r _m _r; do
        [ "$_r" = "$ROM" ] && { _sc=$_m; break; }
    done < "$_scf"
    case "$_sc" in
        0|1)
            echo "play: video_scale_integer $_sc" >> "$LOG" 2>/dev/null
            ISCALE_CFG=/tmp/tsuchi-iscale.cfg
            if [ "$_sc" = 1 ]; then _sv=true; else _sv=false; fi
            printf 'video_scale_integer = "%s"\n' "$_sv" > "$ISCALE_CFG"
            ;;
    esac
fi

# Per-game audio mute, "0|1<TAB>rom". 1 sets RetroArch audio_mute.
# No line leaves RetroArch's own default. This is not an on-screen overlay.
AMUTE_CFG=
_amf="${TSUCHI_CONFIG:-/data/tsuchi}/game-mute.txt"
if [ -f "$_amf" ]; then
    _tab=$(printf '\t')
    _am=
    while IFS="$_tab" read -r _m _r; do
        [ "$_r" = "$ROM" ] && { _am=$_m; break; }
    done < "$_amf"
    case "$_am" in
        0|1)
            echo "play: audio_mute $_am" >> "$LOG" 2>/dev/null
            AMUTE_CFG=/tmp/tsuchi-amute.cfg
            if [ "$_am" = 1 ]; then _av=true; else _av=false; fi
            printf 'audio_mute = "%s"\n' "$_av" > "$AMUTE_CFG"
            ;;
    esac
fi

# Per-game bilinear filter, "0|1<TAB>rom". 1 sets RetroArch video_smooth.
# No line leaves RetroArch's own default. This is not an on-screen overlay.
VSMOOTH_CFG=
_smf="${TSUCHI_CONFIG:-/data/tsuchi}/game-smooth.txt"
if [ -f "$_smf" ]; then
    _tab=$(printf '\t')
    _sm=
    while IFS="$_tab" read -r _m _r; do
        [ "$_r" = "$ROM" ] && { _sm=$_m; break; }
    done < "$_smf"
    case "$_sm" in
        0|1)
            echo "play: video_smooth $_sm" >> "$LOG" 2>/dev/null
            VSMOOTH_CFG=/tmp/tsuchi-vsmooth.cfg
            if [ "$_sm" = 1 ]; then _svs=true; else _svs=false; fi
            printf 'video_smooth = "%s"\n' "$_svs" > "$VSMOOTH_CFG"
            ;;
    esac
fi

# Per-game rewind, "0|1<TAB>rom". 1 sets RetroArch rewind_enable.
# No line leaves RetroArch's own default. This is not an on-screen overlay.
REWIND_CFG=
_rwf="${TSUCHI_CONFIG:-/data/tsuchi}/game-rewind.txt"
if [ -f "$_rwf" ]; then
    _tab=$(printf '\t')
    _rw=
    while IFS="$_tab" read -r _m _r; do
        [ "$_r" = "$ROM" ] && { _rw=$_m; break; }
    done < "$_rwf"
    case "$_rw" in
        0|1)
            echo "play: rewind_enable $_rw" >> "$LOG" 2>/dev/null
            REWIND_CFG=/tmp/tsuchi-rewind.cfg
            if [ "$_rw" = 1 ]; then _rv=true; else _rv=false; fi
            printf 'rewind_enable = "%s"\n' "$_rv" > "$REWIND_CFG"
            ;;
    esac
fi

# Per-game fast-forward cap, "0|2|3|4|5<TAB>rom".
# 0 is unlimited. 2–5 is that many times. Held fast-forward uses this cap.
# The game does not start already sped up. This is not an on-screen overlay.
FFWD_CFG=
_fff="${TSUCHI_CONFIG:-/data/tsuchi}/game-ffwd.txt"
if [ -f "$_fff" ]; then
    _tab=$(printf '\t')
    _ff=
    while IFS="$_tab" read -r _m _r; do
        [ "$_r" = "$ROM" ] && { _ff=$_m; break; }
    done < "$_fff"
    case "$_ff" in
        0|2|3|4|5)
            echo "play: fastforward_ratio $_ff" >> "$LOG" 2>/dev/null
            FFWD_CFG=/tmp/tsuchi-ffwd.cfg
            if [ "$_ff" = 0 ]; then _fr=0.0; else _fr=${_ff}.0; fi
            printf 'fastforward_ratio = "%s"\n' "$_fr" > "$FFWD_CFG"
            ;;
    esac
fi

# Per-game volume offset in dB, "-12..12<TAB>rom". 0 is a stored offset.
# Missing line leaves RetroArch's own audio_volume. Not the launcher volume.
GVOL_CFG=
_gvf="${TSUCHI_CONFIG:-/data/tsuchi}/game-vol.txt"
if [ -f "$_gvf" ]; then
    _tab=$(printf '\t')
    _gv=
    while IFS="$_tab" read -r _m _r; do
        [ "$_r" = "$ROM" ] && { _gv=$_m; break; }
    done < "$_gvf"
    case "$_gv" in
        -[1-9]|-1[0-2]|[0-9]|1[0-2])
            echo "play: audio_volume $_gv" >> "$LOG" 2>/dev/null
            GVOL_CFG=/tmp/tsuchi-gvol.cfg
            printf 'audio_volume = "%s.0"\n' "$_gv" > "$GVOL_CFG"
            ;;
    esac
fi

# Per-game aspect, "0|1|5|22<TAB>rom". RetroArch aspect_ratio_index.
# 0 is 4:3, 1 is 16:9, 5 is 1:1, 22 is the core's own ratio.
# A missing line leaves RetroArch's own setting. Not an on-screen overlay.
ASPECT_CFG=
_asf="${TSUCHI_CONFIG:-/data/tsuchi}/game-aspect.txt"
if [ -f "$_asf" ]; then
    _tab=$(printf '\t')
    _as=
    while IFS="$_tab" read -r _m _r; do
        [ "$_r" = "$ROM" ] && { _as=$_m; break; }
    done < "$_asf"
    case "$_as" in
        0|1|5|22)
            echo "play: aspect_ratio_index $_as" >> "$LOG" 2>/dev/null
            ASPECT_CFG=/tmp/tsuchi-aspect.cfg
            printf 'aspect_ratio_index = "%s"\n' "$_as" > "$ASPECT_CFG"
            ;;
    esac
fi

# Per-game rotation, "0|1|2|3<TAB>rom". RetroArch video_rotation.
# 0 is none, 1 is 90 degrees clockwise, 2 is 180, 3 is 270.
# A missing line leaves RetroArch's own setting. Not an on-screen overlay.
ROTATE_CFG=
_rotf="${TSUCHI_CONFIG:-/data/tsuchi}/game-rotate.txt"
if [ -f "$_rotf" ]; then
    _tab=$(printf '\t')
    _rot=
    while IFS="$_tab" read -r _m _r; do
        [ "$_r" = "$ROM" ] && { _rot=$_m; break; }
    done < "$_rotf"
    case "$_rot" in
        0|1|2|3)
            echo "play: video_rotation $_rot" >> "$LOG" 2>/dev/null
            ROTATE_CFG=/tmp/tsuchi-rotate.cfg
            printf 'video_rotation = "%s"\n' "$_rot" > "$ROTATE_CFG"
            ;;
    esac
fi

# Per-game run-ahead, "0|1|2|3|4<TAB>rom".
# 0 sets run_ahead_enabled false. 1–4 also sets run_ahead_frames.
# This does not turn on a second core instance.
# A missing line leaves RetroArch's own setting. Not an on-screen overlay.
AHEAD_CFG=
_ahf="${TSUCHI_CONFIG:-/data/tsuchi}/game-ahead.txt"
if [ -f "$_ahf" ]; then
    _tab=$(printf '\t')
    _ah=
    while IFS="$_tab" read -r _m _r; do
        [ "$_r" = "$ROM" ] && { _ah=$_m; break; }
    done < "$_ahf"
    case "$_ah" in
        0|1|2|3|4)
            echo "play: run_ahead $_ah" >> "$LOG" 2>/dev/null
            AHEAD_CFG=/tmp/tsuchi-ahead.cfg
            if [ "$_ah" = 0 ]; then
                printf 'run_ahead_enabled = "false"\n' > "$AHEAD_CFG"
            else
                printf 'run_ahead_enabled = "true"\nrun_ahead_frames = "%s"\n' "$_ah" > "$AHEAD_CFG"
            fi
            ;;
    esac
fi

# Per-game frame delay, "0..8<TAB>rom", in milliseconds.
# 0 is stored. A missing line leaves RetroArch's own video_frame_delay.
# This does not change run-ahead and is not an on-screen overlay.
FDELAY_CFG=
_dlf="${TSUCHI_CONFIG:-/data/tsuchi}/game-delay.txt"
if [ -f "$_dlf" ]; then
    _tab=$(printf '\t')
    _dl=
    while IFS="$_tab" read -r _m _r; do
        [ "$_r" = "$ROM" ] && { _dl=$_m; break; }
    done < "$_dlf"
    case "$_dl" in
        0|1|2|3|4|5|6|7|8)
            echo "play: video_frame_delay $_dl" >> "$LOG" 2>/dev/null
            FDELAY_CFG=/tmp/tsuchi-fdelay.cfg
            printf 'video_frame_delay = "%s"\n' "$_dl" > "$FDELAY_CFG"
            ;;
    esac
fi

# Per-game auto save and auto load, "0|1|2|3<TAB>rom".
# 0 both off, 1 save only, 2 load only, 3 both on.
# Appended after the global override, so this ROM wins.
# A missing line leaves the global settings. Does not delete saves.
ASAVE_CFG=
_avf="${TSUCHI_CONFIG:-/data/tsuchi}/game-asave.txt"
if [ -f "$_avf" ]; then
    _tab=$(printf '\t')
    _av=
    while IFS="$_tab" read -r _m _r; do
        [ "$_r" = "$ROM" ] && { _av=$_m; break; }
    done < "$_avf"
    _sv=false
    _ld=false
    case "$_av" in
        0) ;;
        1) _sv=true ;;
        2) _ld=true ;;
        3) _sv=true; _ld=true ;;
        *) _av= ;;
    esac
    if [ -n "$_av" ]; then
        echo "play: savestate_auto $_av" >> "$LOG" 2>/dev/null
        ASAVE_CFG=/tmp/tsuchi-asave.cfg
        printf 'savestate_auto_save = "%s"\nsavestate_auto_load = "%s"\n' "$_sv" "$_ld" > "$ASAVE_CFG"
    fi
fi

# Per-game overscan crop, "0|1<TAB>rom".
# 0 keeps the full frame. 1 sets video_crop_overscan.
# A missing line leaves RetroArch's own setting. Not an on-screen overlay.
CROP_CFG=
_crf="${TSUCHI_CONFIG:-/data/tsuchi}/game-crop.txt"
if [ -f "$_crf" ]; then
    _tab=$(printf '\t')
    _cr=
    while IFS="$_tab" read -r _m _r; do
        [ "$_r" = "$ROM" ] && { _cr=$_m; break; }
    done < "$_crf"
    case "$_cr" in
        0|1)
            echo "play: video_crop_overscan $_cr" >> "$LOG" 2>/dev/null
            CROP_CFG=/tmp/tsuchi-crop.cfg
            if [ "$_cr" = 1 ]; then _cv=true; else _cv=false; fi
            printf 'video_crop_overscan = "%s"\n' "$_cv" > "$CROP_CFG"
            ;;
    esac
fi

# Per-game audio latency, "32|64|96|128<TAB>rom", in milliseconds.
# A missing line leaves RetroArch's own audio_latency.
# This does not change volume or mute and is not an on-screen overlay.
LATENCY_CFG=
_lyf="${TSUCHI_CONFIG:-/data/tsuchi}/game-latency.txt"
if [ -f "$_lyf" ]; then
    _tab=$(printf '\t')
    _ly=
    while IFS="$_tab" read -r _m _r; do
        [ "$_r" = "$ROM" ] && { _ly=$_m; break; }
    done < "$_lyf"
    case "$_ly" in
        32|64|96|128)
            echo "play: audio_latency $_ly" >> "$LOG" 2>/dev/null
            LATENCY_CFG=/tmp/tsuchi-latency.cfg
            printf 'audio_latency = "%s"\n' "$_ly" > "$LATENCY_CFG"
            ;;
    esac
fi

# Per-game vertical sync, "0|1<TAB>rom".
# 0 turns video_vsync off. 1 turns it on.
# A missing line leaves RetroArch's own setting. Not an on-screen overlay.
VSYNC_CFG=
_vyf="${TSUCHI_CONFIG:-/data/tsuchi}/game-vsync.txt"
if [ -f "$_vyf" ]; then
    _tab=$(printf '\t')
    _vy=
    while IFS="$_tab" read -r _m _r; do
        [ "$_r" = "$ROM" ] && { _vy=$_m; break; }
    done < "$_vyf"
    case "$_vy" in
        0|1)
            echo "play: video_vsync $_vy" >> "$LOG" 2>/dev/null
            VSYNC_CFG=/tmp/tsuchi-vsync.cfg
            if [ "$_vy" = 1 ]; then _vv=true; else _vv=false; fi
            printf 'video_vsync = "%s"\n' "$_vv" > "$VSYNC_CFG"
            ;;
    esac
fi

# Per-game audio sync, "0|1<TAB>rom".
# 0 turns audio_sync off. 1 turns it on.
# A missing line leaves RetroArch's own setting. Not an on-screen overlay.
AUDSYNC_CFG=
_auf="${TSUCHI_CONFIG:-/data/tsuchi}/game-audsync.txt"
if [ -f "$_auf" ]; then
    _tab=$(printf '\t')
    _au=
    while IFS="$_tab" read -r _m _r; do
        [ "$_r" = "$ROM" ] && { _au=$_m; break; }
    done < "$_auf"
    case "$_au" in
        0|1)
            echo "play: audio_sync $_au" >> "$LOG" 2>/dev/null
            AUDSYNC_CFG=/tmp/tsuchi-audsync.cfg
            if [ "$_au" = 1 ]; then _uv=true; else _uv=false; fi
            printf 'audio_sync = "%s"\n' "$_uv" > "$AUDSYNC_CFG"
            ;;
    esac
fi

# Per-game black frame insertion, "0|1<TAB>rom".
# 0 turns it off. 1 inserts a black frame between pictures.
# A missing line leaves RetroArch's own setting. Not an on-screen overlay.
BFI_CFG=
_bff="${TSUCHI_CONFIG:-/data/tsuchi}/game-bfi.txt"
if [ -f "$_bff" ]; then
    _tab=$(printf '\t')
    _bf=
    while IFS="$_tab" read -r _m _r; do
        [ "$_r" = "$ROM" ] && { _bf=$_m; break; }
    done < "$_bff"
    case "$_bf" in
        0|1)
            echo "play: video_black_frame_insertion $_bf" >> "$LOG" 2>/dev/null
            BFI_CFG=/tmp/tsuchi-bfi.cfg
            if [ "$_bf" = 1 ]; then _bv=true; else _bv=false; fi
            printf 'video_black_frame_insertion = "%s"\n' "$_bv" > "$BFI_CFG"
            ;;
    esac
fi

# Per-game rewind step, "1|2|4|6|8<TAB>rom", in frames.
# This does not turn rewind on or off.
# A missing line leaves RetroArch's own rewind_granularity.
RSTEP_CFG=
_rsf="${TSUCHI_CONFIG:-/data/tsuchi}/game-rstep.txt"
if [ -f "$_rsf" ]; then
    _tab=$(printf '\t')
    _rs=
    while IFS="$_tab" read -r _m _r; do
        [ "$_r" = "$ROM" ] && { _rs=$_m; break; }
    done < "$_rsf"
    case "$_rs" in
        1|2|4|6|8)
            echo "play: rewind_granularity $_rs" >> "$LOG" 2>/dev/null
            RSTEP_CFG=/tmp/tsuchi-rstep.cfg
            printf 'rewind_granularity = "%s"\n' "$_rs" > "$RSTEP_CFG"
            ;;
    esac
fi

# Per-game fast-forward frame skip, "0|1<TAB>rom".
# 0 keeps every frame. 1 skips frames while fast-forward is held.
# This does not change the fast-forward cap. Not an on-screen overlay.
FFSKIP_CFG=
_fkf="${TSUCHI_CONFIG:-/data/tsuchi}/game-ffskip.txt"
if [ -f "$_fkf" ]; then
    _tab=$(printf '\t')
    _fk=
    while IFS="$_tab" read -r _m _r; do
        [ "$_r" = "$ROM" ] && { _fk=$_m; break; }
    done < "$_fkf"
    case "$_fk" in
        0|1)
            echo "play: fastforward_frameskip $_fk" >> "$LOG" 2>/dev/null
            FFSKIP_CFG=/tmp/tsuchi-ffskip.cfg
            if [ "$_fk" = 1 ]; then _fv=true; else _fv=false; fi
            printf 'fastforward_frameskip = "%s"\n' "$_fv" > "$FFSKIP_CFG"
            ;;
    esac
fi

# Per-game hard sync, "0|1|2|3<TAB>rom".
# 0 turns video_hard_sync off. 1–3 also sets video_hard_sync_frames.
# This does not change video_vsync. Not an on-screen overlay.
HSYNC_CFG=
_hsf="${TSUCHI_CONFIG:-/data/tsuchi}/game-hsync.txt"
if [ -f "$_hsf" ]; then
    _tab=$(printf '\t')
    _hs=
    while IFS="$_tab" read -r _m _r; do
        [ "$_r" = "$ROM" ] && { _hs=$_m; break; }
    done < "$_hsf"
    case "$_hs" in
        0|1|2|3)
            echo "play: video_hard_sync $_hs" >> "$LOG" 2>/dev/null
            HSYNC_CFG=/tmp/tsuchi-hsync.cfg
            if [ "$_hs" = 0 ]; then
                printf 'video_hard_sync = "false"\n' > "$HSYNC_CFG"
            else
                printf 'video_hard_sync = "true"\nvideo_hard_sync_frames = "%s"\n' "$_hs" > "$HSYNC_CFG"
            fi
            ;;
    esac
fi

# Per-game audio output rate, "44100|48000<TAB>rom", in Hz.
# A missing line leaves RetroArch's own audio_out_rate.
# This does not change latency, volume, mute, or audio sync.
ARATE_CFG=
_rtf="${TSUCHI_CONFIG:-/data/tsuchi}/game-arate.txt"
if [ -f "$_rtf" ]; then
    _tab=$(printf '\t')
    _rt=
    while IFS="$_tab" read -r _m _r; do
        [ "$_r" = "$ROM" ] && { _rt=$_m; break; }
    done < "$_rtf"
    case "$_rt" in
        44100|48000)
            echo "play: audio_out_rate $_rt" >> "$LOG" 2>/dev/null
            ARATE_CFG=/tmp/tsuchi-arate.cfg
            printf 'audio_out_rate = "%s"\n' "$_rt" > "$ARATE_CFG"
            ;;
    esac
fi

# Per-game swapchain image count, "2|3<TAB>rom".
# 2 is the lower-latency count. 3 is the smoother count.
# This does not change vertical sync or hard sync. Not an on-screen overlay.
CHAIN_CFG=
_cnf="${TSUCHI_CONFIG:-/data/tsuchi}/game-chain.txt"
if [ -f "$_cnf" ]; then
    _tab=$(printf '\t')
    _cn=
    while IFS="$_tab" read -r _m _r; do
        [ "$_r" = "$ROM" ] && { _cn=$_m; break; }
    done < "$_cnf"
    case "$_cn" in
        2|3)
            echo "play: video_max_swapchain_images $_cn" >> "$LOG" 2>/dev/null
            CHAIN_CFG=/tmp/tsuchi-chain.cfg
            printf 'video_max_swapchain_images = "%s"\n' "$_cn" > "$CHAIN_CFG"
            ;;
    esac
fi

# Per-game save-slot advance, "0|1<TAB>rom".
# 0 stays on the current slot. 1 advances after each save.
# This does not change auto save or auto load and does not delete saves.
SINDEX_CFG=
_sif="${TSUCHI_CONFIG:-/data/tsuchi}/game-sindex.txt"
if [ -f "$_sif" ]; then
    _tab=$(printf '\t')
    _si=
    while IFS="$_tab" read -r _m _r; do
        [ "$_r" = "$ROM" ] && { _si=$_m; break; }
    done < "$_sif"
    case "$_si" in
        0|1)
            echo "play: savestate_auto_index $_si" >> "$LOG" 2>/dev/null
            SINDEX_CFG=/tmp/tsuchi-sindex.cfg
            if [ "$_si" = 1 ]; then _iv=true; else _iv=false; fi
            printf 'savestate_auto_index = "%s"\n' "$_iv" > "$SINDEX_CFG"
            ;;
    esac
fi

# Per-game audio timing skew, "0|2|5|10<TAB>rom", in hundredths.
# 0 is 0.00, 2 is 0.02, 5 is 0.05, 10 is 0.10.
# This does not change latency, sample rate, or audio sync.
SKEW_CFG=
_skf="${TSUCHI_CONFIG:-/data/tsuchi}/game-skew.txt"
if [ -f "$_skf" ]; then
    _tab=$(printf '\t')
    _sk=
    while IFS="$_tab" read -r _m _r; do
        [ "$_r" = "$ROM" ] && { _sk=$_m; break; }
    done < "$_skf"
    _sks=
    case "$_sk" in
        0) _sks=0.00 ;;
        2) _sks=0.02 ;;
        5) _sks=0.05 ;;
        10) _sks=0.10 ;;
    esac
    if [ -n "$_sks" ]; then
        echo "play: audio_max_timing_skew $_sk" >> "$LOG" 2>/dev/null
        SKEW_CFG=/tmp/tsuchi-skew.cfg
        printf 'audio_max_timing_skew = "%s"\n' "$_sks" > "$SKEW_CFG"
    fi
fi

# Per-game SRAM autosave interval, "0|10|30|60|300<TAB>rom", in seconds.
# 0 is stored and means do not flush on a timer.
# This does not change savestate auto save, auto load, or slot advance.
SRAM_CFG=
_srf="${TSUCHI_CONFIG:-/data/tsuchi}/game-sram.txt"
if [ -f "$_srf" ]; then
    _tab=$(printf '\t')
    _sr=
    while IFS="$_tab" read -r _m _r; do
        [ "$_r" = "$ROM" ] && { _sr=$_m; break; }
    done < "$_srf"
    case "$_sr" in
        0|10|30|60|300)
            echo "play: autosave_interval $_sr" >> "$LOG" 2>/dev/null
            SRAM_CFG=/tmp/tsuchi-sram.cfg
            printf 'autosave_interval = "%s"\n' "$_sr" > "$SRAM_CFG"
            ;;
    esac
fi

# Per-game swap interval, "1|2|3|4<TAB>rom".
# 1 swaps every refresh. 2, 3, and 4 wait that many refreshes.
# This does not change vertical sync, hard sync, or the swapchain count.
VSWAP_CFG=
_swf="${TSUCHI_CONFIG:-/data/tsuchi}/game-vswap.txt"
if [ -f "$_swf" ]; then
    _tab=$(printf '\t')
    _sw=
    while IFS="$_tab" read -r _m _r; do
        [ "$_r" = "$ROM" ] && { _sw=$_m; break; }
    done < "$_swf"
    case "$_sw" in
        1|2|3|4)
            echo "play: video_swap_interval $_sw" >> "$LOG" 2>/dev/null
            VSWAP_CFG=/tmp/tsuchi-vswap.cfg
            printf 'video_swap_interval = "%s"\n' "$_sw" > "$VSWAP_CFG"
            ;;
    esac
fi

# Per-game input poll timing, "0|1|2<TAB>rom".
# 0 is early, 1 is normal, 2 is late.
# This does not change frame delay, run-ahead, or hard sync.
IPOLL_CFG=
_plf="${TSUCHI_CONFIG:-/data/tsuchi}/game-ipoll.txt"
if [ -f "$_plf" ]; then
    _tab=$(printf '\t')
    _pl=
    while IFS="$_tab" read -r _m _r; do
        [ "$_r" = "$ROM" ] && { _pl=$_m; break; }
    done < "$_plf"
    case "$_pl" in
        0|1|2)
            echo "play: input_poll_type_behavior $_pl" >> "$LOG" 2>/dev/null
            IPOLL_CFG=/tmp/tsuchi-ipoll.cfg
            printf 'input_poll_type_behavior = "%s"\n' "$_pl" > "$IPOLL_CFG"
            ;;
    esac
fi

# Per-game rewind buffer, "10|20|50|100<TAB>rom", in megabytes.
# This does not turn rewind on or off and does not change the rewind step.
RBUF_CFG=
_rbf="${TSUCHI_CONFIG:-/data/tsuchi}/game-rbuf.txt"
if [ -f "$_rbf" ]; then
    _tab=$(printf '\t')
    _rb=
    while IFS="$_tab" read -r _m _r; do
        [ "$_r" = "$ROM" ] && { _rb=$_m; break; }
    done < "$_rbf"
    case "$_rb" in
        10|20|50|100)
            echo "play: rewind_buffer_size $_rb" >> "$LOG" 2>/dev/null
            RBUF_CFG=/tmp/tsuchi-rbuf.cfg
            printf 'rewind_buffer_size = "%s"\n' "$_rb" > "$RBUF_CFG"
            ;;
    esac
fi

# Per-game audio resampler, "0|1<TAB>rom".
# 0 is sinc, 1 is nearest.
# This does not change latency, sample rate, audio sync, volume, or mute.
RESAMP_CFG=
_rmf="${TSUCHI_CONFIG:-/data/tsuchi}/game-resamp.txt"
if [ -f "$_rmf" ]; then
    _tab=$(printf '\t')
    _rm=
    while IFS="$_tab" read -r _m _r; do
        [ "$_r" = "$ROM" ] && { _rm=$_m; break; }
    done < "$_rmf"
    _rms=
    case "$_rm" in
        0) _rms=sinc ;;
        1) _rms=nearest ;;
    esac
    if [ -n "$_rms" ]; then
        echo "play: audio_resampler $_rm" >> "$LOG" 2>/dev/null
        RESAMP_CFG=/tmp/tsuchi-resamp.cfg
        printf 'audio_resampler = "%s"\n' "$_rms" > "$RESAMP_CFG"
    fi
fi

# Per-game max frame latency, "1|2|3<TAB>rom".
# 1 is the shortest queue. 3 waits longer.
# This does not change vertical sync, hard sync, swap interval,
# swapchain image count, or frame delay.
MLAT_CFG=
_mlf="${TSUCHI_CONFIG:-/data/tsuchi}/game-mlat.txt"
if [ -f "$_mlf" ]; then
    _tab=$(printf '\t')
    _ml=
    while IFS="$_tab" read -r _m _r; do
        [ "$_r" = "$ROM" ] && { _ml=$_m; break; }
    done < "$_mlf"
    case "$_ml" in
        1|2|3)
            echo "play: video_max_frame_latency $_ml" >> "$LOG" 2>/dev/null
            MLAT_CFG=/tmp/tsuchi-mlat.cfg
            printf 'video_max_frame_latency = "%s"\n' "$_ml" > "$MLAT_CFG"
            ;;
    esac
fi

# Per-game turbo period, "2|4|6|8|10<TAB>rom", in frames.
# This does not change turbo mode and does not bind a turbo button.
TPER_CFG=
_tpf="${TSUCHI_CONFIG:-/data/tsuchi}/game-tper.txt"
if [ -f "$_tpf" ]; then
    _tab=$(printf '\t')
    _tp=
    while IFS="$_tab" read -r _m _r; do
        [ "$_r" = "$ROM" ] && { _tp=$_m; break; }
    done < "$_tpf"
    case "$_tp" in
        2|4|6|8|10)
            echo "play: input_turbo_period $_tp" >> "$LOG" 2>/dev/null
            TPER_CFG=/tmp/tsuchi-tper.cfg
            printf 'input_turbo_period = "%s"\n' "$_tp" > "$TPER_CFG"
            ;;
    esac
fi

# Per-game dynamic audio rate control, "0|1<TAB>rom".
# 0 is off, 1 is on.
# This does not change audio sync, latency, sample rate, resampler,
# timing skew, volume, or mute.
RCTL_CFG=
_rcf="${TSUCHI_CONFIG:-/data/tsuchi}/game-rctl.txt"
if [ -f "$_rcf" ]; then
    _tab=$(printf '\t')
    _rc=
    while IFS="$_tab" read -r _m _r; do
        [ "$_r" = "$ROM" ] && { _rc=$_m; break; }
    done < "$_rcf"
    _rcv=
    case "$_rc" in
        0) _rcv=false ;;
        1) _rcv=true ;;
    esac
    if [ -n "$_rcv" ]; then
        echo "play: audio_rate_control $_rc" >> "$LOG" 2>/dev/null
        RCTL_CFG=/tmp/tsuchi-rctl.cfg
        printf 'audio_rate_control = "%s"\n' "$_rcv" > "$RCTL_CFG"
    fi
fi

# Per-game automatic frame delay, "0|1<TAB>rom".
# 0 is off, 1 is on.
# This does not change the manual frame delay, max frame latency,
# run-ahead, or hard sync.
FDAUTO_CFG=
_faf="${TSUCHI_CONFIG:-/data/tsuchi}/game-fdauto.txt"
if [ -f "$_faf" ]; then
    _tab=$(printf '\t')
    _fa=
    while IFS="$_tab" read -r _m _r; do
        [ "$_r" = "$ROM" ] && { _fa=$_m; break; }
    done < "$_faf"
    _fav=
    case "$_fa" in
        0) _fav=false ;;
        1) _fav=true ;;
    esac
    if [ -n "$_fav" ]; then
        echo "play: video_frame_delay_auto $_fa" >> "$LOG" 2>/dev/null
        FDAUTO_CFG=/tmp/tsuchi-fdauto.cfg
        printf 'video_frame_delay_auto = "%s"\n' "$_fav" > "$FDAUTO_CFG"
    fi
fi

# Per-game turbo mode, "0|1|2<TAB>rom".
# 0 is classic hold, 1 is single button, 2 is toggle.
# This does not change the turbo period and does not bind a turbo button.
TMODE_CFG=
_tmf="${TSUCHI_CONFIG:-/data/tsuchi}/game-tmode.txt"
if [ -f "$_tmf" ]; then
    _tab=$(printf '\t')
    _tm=
    while IFS="$_tab" read -r _m _r; do
        [ "$_r" = "$ROM" ] && { _tm=$_m; break; }
    done < "$_tmf"
    case "$_tm" in
        0|1|2)
            echo "play: input_turbo_mode $_tm" >> "$LOG" 2>/dev/null
            TMODE_CFG=/tmp/tsuchi-tmode.cfg
            printf 'input_turbo_mode = "%s"\n' "$_tm" > "$TMODE_CFG"
            ;;
    esac
fi

# RetroAchievements (<config>/cheevos.conf, mode 0600).
# Only emitted when enable=1 and username is non-empty; password is never logged.
CHEEVOS_CFG=
_chf="${TSUCHI_CONFIG:-/data/tsuchi}/cheevos.conf"
if [ -f "$_chf" ]; then
    _ch_en=0 _ch_hc=0 _ch_rp=1 _ch_u= _ch_p=
    while IFS='=' read -r _k _v; do
        case "$_k" in
            ''|'#'*) continue ;;
            enable)        _ch_en=$_v ;;
            hardcore)      _ch_hc=$_v ;;
            rich_presence) _ch_rp=$_v ;;
            username)      _ch_u=$_v ;;
            password)      _ch_p=$_v ;;
        esac
    done < "$_chf"
    if [ "$_ch_en" = 1 ] && [ -n "$_ch_u" ]; then
        CHEEVOS_CFG=/tmp/tsuchi-cheevos.cfg
        _ch_hc_b=false; [ "$_ch_hc" = 1 ] && _ch_hc_b=true
        _ch_rp_b=true;  [ "$_ch_rp" = 0 ] && _ch_rp_b=false
        (
            umask 077
            {
                printf 'cheevos_enable = "true"\n'
                printf 'cheevos_username = "%s"\n' "$(printf '%s' "$_ch_u" | tr -d '"\\\r\n')"
                printf 'cheevos_password = "%s"\n' "$(printf '%s' "$_ch_p" | tr -d '"\\\r\n')"
                printf 'cheevos_hardcore_mode_enable = "%s"\n' "$_ch_hc_b"
                printf 'cheevos_richpresence_enable = "%s"\n' "$_ch_rp_b"
                printf 'cheevos_verbose_enable = "true"\n'
            } > "$CHEEVOS_CFG"
        )
        echo "play: cheevos enabled user=$_ch_u hardcore=$_ch_hc" >> "$LOG" 2>/dev/null
    fi
fi

# Per-game RetroArch .cht cheats beside the ROM (<stem>.cht).
# Only activates when at least one cheat*_enable = true entry is toggled on.
CHEATS_CFG=
_rom_dir=$(dirname "$ROM")
_rom_base=$(basename "$ROM")
_rom_stem=${_rom_base%.*}
_rom_cht="$_rom_dir/${_rom_stem}.cht"
if [ -f "$_rom_cht" ] && grep -Eq '^[[:space:]]*cheat[0-9]+_enable[[:space:]]*=[[:space:]]*"?(true|1)"?' "$_rom_cht" 2>/dev/null; then
    mkdir -p /tmp/tsuchi-cheats 2>/dev/null || true
    cp "$_rom_cht" "/tmp/tsuchi-cheats/${_rom_stem}.cht" 2>/dev/null || true
    CHEATS_CFG=/tmp/tsuchi-cheats.cfg
    {
        printf 'cheat_database_path = "/tmp/tsuchi-cheats"\n'
        printf 'apply_cheats_after_load = "true"\n'
    } > "$CHEATS_CFG"
    echo "play: cheats enabled file=$_rom_cht" >> "$LOG" 2>/dev/null
fi

# LAN Netplay (<config>/netplay.conf): mode 1 = Host (-H), mode 2 = Client (-C <ip>).
NETPLAY_CFG=
NETPLAY_MODE=0 NETPLAY_PORT=55435 NETPLAY_HOST= NETPLAY_NICK=TsuchiPlayer
_npf="${TSUCHI_CONFIG:-/data/tsuchi}/netplay.conf"
if [ -f "$_npf" ]; then
    _np_m=0 _np_p=55435 _np_f=1 _np_s=0 _np_h= _np_n=TsuchiPlayer
    while IFS='=' read -r _k _v; do
        case "$_k" in
            ''|'#'*) continue ;;
            mode)      _np_m=$_v ;;
            port)      _np_p=$_v ;;
            frames)    _np_f=$_v ;;
            spectator) _np_s=$_v ;;
            host_ip)   _np_h=$_v ;;
            nickname)  _np_n=$_v ;;
        esac
    done < "$_npf"
    case "$_np_p" in ''|*[!0-9]*) _np_p=55435 ;; esac
    case "$_np_f" in ''|*[!0-9]*) _np_f=1 ;; esac
    _np_h=$(printf '%s' "$_np_h" | tr -d '"\\\r\n'\'';')
    _np_n=$(printf '%s' "$_np_n" | tr -d '"\\\r\n'\'';')
    [ -n "$_np_n" ] || _np_n=TsuchiPlayer
    if [ "$_np_m" = 1 ] || { [ "$_np_m" = 2 ] && [ -n "$_np_h" ]; }; then
        NETPLAY_MODE=$_np_m
        NETPLAY_PORT=$_np_p
        NETPLAY_HOST=$_np_h
        NETPLAY_NICK=$_np_n
        NETPLAY_CFG=/tmp/tsuchi-netplay.cfg
        _np_mb=false; [ "$_np_m" = 2 ] && _np_mb=true
        _np_sb=false; [ "$_np_m" = 2 ] && [ "$_np_s" = 1 ] && _np_sb=true
        {
            printf 'netplay_mode = "%s"\n' "$_np_mb"
            printf 'netplay_ip_port = "%s"\n' "$_np_p"
            printf 'netplay_nickname = "%s"\n' "$_np_n"
            printf 'netplay_delay_frames = "%s"\n' "$_np_f"
            printf 'netplay_start_as_spectator = "%s"\n' "$_np_sb"
            printf 'netplay_use_mitm_server = "false"\n'
            [ "$_np_m" = 2 ] && printf 'netplay_ip_address = "%s"\n' "$_np_h"
        } > "$NETPLAY_CFG"
        echo "play: netplay mode=$_np_m port=$_np_p host=$_np_h" >> "$LOG" 2>/dev/null
    fi
fi

# One-shot save-state slot from the launcher's 游戏选项 page. RetroArch's
# --entryslot=N loads <rom>.stateN (or the matching .entry state) at startup.
# Consume the file here so a later normal launch starts from the beginning.
_entry_cfg="${TSUCHI_CONFIG:-/data/tsuchi}/entry-slot"
_auto_cfg="${TSUCHI_CONFIG:-/data/tsuchi}/entry-auto"
ENTRY= AUTO=
if [ -f "$_entry_cfg" ]; then
    ENTRY=$(sed -n '1p' "$_entry_cfg" 2>/dev/null)
    rm -f "$_entry_cfg" 2>/dev/null
    case "$ENTRY" in ''|*[!0-9]*) ENTRY= ;; esac
fi
# "continue from the auto save" asked for once in the game options page
if [ -f "$_auto_cfg" ]; then
    AUTO=1
    rm -f "$_auto_cfg" 2>/dev/null
fi

# --- per-system shader / overlay defaults ------------------------------------
# System/shaders.conf maps a system id to a RetroArch preset (and optionally an
# overlay).  Exact match first, then "*".  Editing the file needs no restart.
conf_value() {
	_c="" _k=$1
	for f in "$CARD/System/shaders.conf" /mnt/system/System/shaders.conf; do
		[ -f "$f" ] && { _c=$f; break; }
	done
	[ -n "$_c" ] || return 0
	awk -v want="$_k" '
		/^[[:space:]]*(#|$)/ { next }
		{
			eq = index($0, "=")
			if (!eq) next
			key = substr($0, 1, eq - 1)
			val = substr($0, eq + 1)
			gsub(/^[ \t]+|[ \t]+$/, "", key)
			gsub(/^[ \t]+|[ \t]+$/, "", val)
			if (key == want) { print val; found = 1; exit }
		}
		END { exit(found ? 0 : 1) }
	' "$_c"
}

# Sets SHADER_ARG (a --set-shader=... argument or empty) and OVERLAY_CFG (a
# config file to append, or empty) for system $1 from shaders.conf.
# RetroArch 1.22 has --set-shader=PATH and no --shader or --overlay flag: an
# unknown option makes it exit before showing anything, so a game with a
# default shader (every console in shaders.conf) never started. Paths in
# shaders.conf are relative to the stock shader / overlay folders; a missing
# file is logged and skipped, never passed on.
shader_args() {
	SHADER_ARG=; OVERLAY_CFG=
	_v=$(conf_value "$1") || _v=$(conf_value "*") || _v=
	_sh= _ov=
	if [ -n "${_v:-}" ]; then
		_sh=${_v%%|*}
		[ "$_sh" != "$_v" ] && _ov=${_v#*|}
		_sh=$(printf '%s' "$_sh" | sed 's/^[[:space:]]*//; s/[[:space:]]*$//')
		_ov=$(printf '%s' "$_ov" | sed 's/^[[:space:]]*//; s/[[:space:]]*$//')
	fi
	if [ -n "$_sh" ]; then
		case "$_sh" in /*) ;; *) _sh="$STOCK/deep/retro/shaders/$_sh" ;; esac
		if [ -f "$_sh" ]; then SHADER_ARG="--set-shader=$_sh"
		else echo "play: shader not found, starting without: $_sh" >> "$LOG" 2>/dev/null; fi
	fi
	hud=1
	case "$_ov" in off|none) _ov=; hud=0 ;; esac
	if [ -n "$_ov" ]; then
		case "$_ov" in /*) ;; *) _ov="$STOCK/deep/retro/overlays/$_ov" ;; esac
		if [ -f "$_ov" ]; then
			OVERLAY_CFG=/tmp/tsuchi-overlay.cfg
			printf 'input_overlay_enable = "true"\ninput_overlay = "%s"\n' "$_ov" > "$OVERLAY_CFG"
		else echo "play: overlay not found, starting without: $_ov" >> "$LOG" 2>/dev/null; fi
	fi
	# No per-system bezel: show the TsuchiOS HUD (a transparent RetroArch
	# overlay with the wordmark and the two in-game hotkeys). Set TSUCHI_HUD=0
	# in the environment or overlay=off in shaders.conf to disable it.
	if [ -z "$OVERLAY_CFG" ] && [ "$hud" = 1 ] && [ "${TSUCHI_HUD:-1}" != 0 ]; then
		HUD=
		for h in "$CARD/tsuchi/ra/tsuchi-hud.png" /mnt/system/tsuchi/ra/tsuchi-hud.png; do
			[ -f "$h" ] && { HUD=$h; break; }
		done
		if [ -n "$HUD" ]; then
			HUD_CFG=/tmp/tsuchi-hud-overlay.cfg
			{
				printf 'overlays = 1\n'
				printf 'overlay0_overlay = "%s"\n' "$HUD"
				printf 'overlay0_full_screen = true\n'
				printf 'overlay0_descs = 0\n'
			} > "$HUD_CFG"
			OVERLAY_CFG=/tmp/tsuchi-overlay.cfg
			printf 'input_overlay_enable = "true"\ninput_overlay = "%s"\n' "$HUD_CFG" > "$OVERLAY_CFG"
		fi
	fi
	return 0
}

# --- runtime 1: stock 32-bit RetroArch on TF1 or drop-in TF2 ----------------
# run.sh owns the loader/LD_LIBRARY_PATH/HOME setup; play.sh only picks a core.
STOCK=""
for d in "$CARD/stock" /mnt/system/stock /mnt/sdcard/stock /mnt/vendor; do
    [ -x "$d/deep/retro/retroarch" ] && { STOCK="$d"; break; }
done
if [ -n "$STOCK" ]; then
    # Merge stock BIOS with user-supplied BIOS on the writable games card
    # (/mnt/sdcard/Bios or /mnt/sdcard/bios) so users never have to remount TF1
    # read-write just to drop PS1/NDS/SegaCD/Saturn BIOS files.
    BIOS_CFG=
    _ubios=
    for _bd in "${TSUCHI_BIOS:-}" /mnt/sdcard/Bios /mnt/sdcard/bios; do
        [ -n "$_bd" ] && [ -d "$_bd" ] || continue
        for _bf in "$_bd"/*; do
            [ -e "$_bf" ] && { _ubios=$_bd; break 2; }
        done
    done
    if [ -n "$_ubios" ]; then
        rm -rf /tmp/tsuchi-bios 2>/dev/null || true
        mkdir -p /tmp/tsuchi-bios 2>/dev/null || true
        if [ -d "$STOCK/deep/retro/system" ]; then
            for _sf in "$STOCK/deep/retro/system"/*; do
                [ -e "$_sf" ] && ln -sfn "$_sf" "/tmp/tsuchi-bios/${_sf##*/}" 2>/dev/null || true
            done
        fi
        for _uf in "$_ubios"/*; do
            [ -e "$_uf" ] && ln -sfn "$_uf" "/tmp/tsuchi-bios/${_uf##*/}" 2>/dev/null || true
        done
        BIOS_CFG=/tmp/tsuchi-bios.cfg
        printf 'system_directory = "/tmp/tsuchi-bios"\n' > "$BIOS_CFG"
    fi
    for want in $CANDS; do
        case "$want" in
            *_libretro.so) name=${want%_libretro.so} ;;
            *.so)          continue ;;
            *)             name=$want ;;
        esac
        [ -f "$STOCK/deep/retro/cores/${name}_libretro.so" ] || continue
        shader_args "$SYS"
        # Button mapping, hotkeys and the network command port the power
        # daemon pauses games through (设置 > 控制, written by the launcher).
        # RetroArch takes several extra configs as one '|'-separated list.
        _ovr="${TSUCHI_CONFIG:-/data/tsuchi}/retroarch-override.cfg"
        _app=
        [ -f "$_ovr" ] && _app=$_ovr
        [ -n "$BIOS_CFG" ] && _app=${_app:+$_app|}$BIOS_CFG
        [ -n "$OVERLAY_CFG" ] && _app=${_app:+$_app|}$OVERLAY_CFG
        [ -n "$VTHREAD_CFG" ] && _app=${_app:+$_app|}$VTHREAD_CFG
        [ -n "$ISCALE_CFG" ] && _app=${_app:+$_app|}$ISCALE_CFG
        [ -n "$AMUTE_CFG" ] && _app=${_app:+$_app|}$AMUTE_CFG
        [ -n "$VSMOOTH_CFG" ] && _app=${_app:+$_app|}$VSMOOTH_CFG
        [ -n "$REWIND_CFG" ] && _app=${_app:+$_app|}$REWIND_CFG
        [ -n "$FFWD_CFG" ] && _app=${_app:+$_app|}$FFWD_CFG
        [ -n "$GVOL_CFG" ] && _app=${_app:+$_app|}$GVOL_CFG
        [ -n "$ASPECT_CFG" ] && _app=${_app:+$_app|}$ASPECT_CFG
        [ -n "$ROTATE_CFG" ] && _app=${_app:+$_app|}$ROTATE_CFG
        [ -n "$AHEAD_CFG" ] && _app=${_app:+$_app|}$AHEAD_CFG
        [ -n "$FDELAY_CFG" ] && _app=${_app:+$_app|}$FDELAY_CFG
        [ -n "$ASAVE_CFG" ] && _app=${_app:+$_app|}$ASAVE_CFG
        [ -n "$CROP_CFG" ] && _app=${_app:+$_app|}$CROP_CFG
        [ -n "$LATENCY_CFG" ] && _app=${_app:+$_app|}$LATENCY_CFG
        [ -n "$VSYNC_CFG" ] && _app=${_app:+$_app|}$VSYNC_CFG
        [ -n "$AUDSYNC_CFG" ] && _app=${_app:+$_app|}$AUDSYNC_CFG
        [ -n "$BFI_CFG" ] && _app=${_app:+$_app|}$BFI_CFG
        [ -n "$RSTEP_CFG" ] && _app=${_app:+$_app|}$RSTEP_CFG
        [ -n "$FFSKIP_CFG" ] && _app=${_app:+$_app|}$FFSKIP_CFG
        [ -n "$HSYNC_CFG" ] && _app=${_app:+$_app|}$HSYNC_CFG
        [ -n "$ARATE_CFG" ] && _app=${_app:+$_app|}$ARATE_CFG
        [ -n "$CHAIN_CFG" ] && _app=${_app:+$_app|}$CHAIN_CFG
        [ -n "$SINDEX_CFG" ] && _app=${_app:+$_app|}$SINDEX_CFG
        [ -n "$SKEW_CFG" ] && _app=${_app:+$_app|}$SKEW_CFG
        [ -n "$SRAM_CFG" ] && _app=${_app:+$_app|}$SRAM_CFG
        [ -n "$VSWAP_CFG" ] && _app=${_app:+$_app|}$VSWAP_CFG
        [ -n "$IPOLL_CFG" ] && _app=${_app:+$_app|}$IPOLL_CFG
        [ -n "$RBUF_CFG" ] && _app=${_app:+$_app|}$RBUF_CFG
        [ -n "$RESAMP_CFG" ] && _app=${_app:+$_app|}$RESAMP_CFG
        [ -n "$MLAT_CFG" ] && _app=${_app:+$_app|}$MLAT_CFG
        [ -n "$TPER_CFG" ] && _app=${_app:+$_app|}$TPER_CFG
        [ -n "$RCTL_CFG" ] && _app=${_app:+$_app|}$RCTL_CFG
        [ -n "$FDAUTO_CFG" ] && _app=${_app:+$_app|}$FDAUTO_CFG
        [ -n "$TMODE_CFG" ] && _app=${_app:+$_app|}$TMODE_CFG
        [ -n "$CHEEVOS_CFG" ] && _app=${_app:+$_app|}$CHEEVOS_CFG
        [ -n "$CHEATS_CFG" ] && _app=${_app:+$_app|}$CHEATS_CFG
        [ -n "$NETPLAY_CFG" ] && _app=${_app:+$_app|}$NETPLAY_CFG
        set -- --core "$name"
        [ -n "$SHADER_ARG" ] && set -- "$@" "$SHADER_ARG"
        [ -n "$_app" ] && set -- "$@" "--appendconfig=$_app"
        [ -n "$ENTRY" ] && set -- "$@" "--entryslot=$ENTRY"
        if [ "$NETPLAY_MODE" = 1 ]; then
            set -- "$@" -H --port "$NETPLAY_PORT" --nick "$NETPLAY_NICK"
        elif [ "$NETPLAY_MODE" = 2 ] && [ -n "$NETPLAY_HOST" ]; then
            set -- "$@" -C "$NETPLAY_HOST" --port "$NETPLAY_PORT" --nick "$NETPLAY_NICK"
        fi
        if [ -n "$AUTO" ]; then
            printf 'savestate_auto_load = "true"\n' > /tmp/tsuchi-autoload.cfg
            echo "play: continue from auto save" >> "$LOG" 2>/dev/null
            set -- "$@" "--appendconfig=/tmp/tsuchi-autoload.cfg"
        fi
        echo "play: stock retroarch $* rom=$ROM" >> "$LOG" 2>/dev/null
        exec sh "$STOCK/run.sh" "$@" "$ROM"
    done
    echo "play: stock runtime present but no core matched ($CANDS)" >> "$LOG" 2>/dev/null
fi

# --- runtime 2: MinUI (minarch.elf) -----------------------------------------
RTBASE=""
for d in "$CARD" /mnt/system /mnt/sdcard /mnt/mmc; do
    [ -f "$d/tsuchi/minui/h700/bin/minarch.elf" ] || continue
    RTBASE="$d"
    break
done
if [ -z "$RTBASE" ]; then
    echo "play: no emulator runtime (no stock RetroArch, no tsuchi/minui/h700)" >> "$LOG" 2>/dev/null
    exit 1
fi
RT="$RTBASE/tsuchi/minui/h700"

export SYSTEM_PATH="$RT"
export CORES_PATH="$RT/cores"
export USERDATA_PATH="$DATA/.userdata/h700"
export SHARED_USERDATA_PATH="$DATA/.userdata/shared"
export BIOS_PATH="$DATA/Bios"
export SAVES_PATH="$DATA/Saves"
export CHEATS_PATH="$DATA/Cheats"
export LOGS_PATH="$USERDATA_PATH/logs"
export HOME="$USERDATA_PATH"
export PATH="$RT/bin:/usr/bin:/bin:/usr/sbin:/sbin:$PATH"
export LD_LIBRARY_PATH="$RT/lib:/usr/lib:/usr/lib/aarch64-linux-gnu:/lib/aarch64-linux-gnu:${LD_LIBRARY_PATH}"

mkdir -p "$USERDATA_PATH" "$LOGS_PATH" "$SAVES_PATH" "$BIOS_PATH" "$CHEATS_PATH" 2>/dev/null

EMUDIRS="$RTBASE/Emus/h700 $CARD/Emus/h700 /mnt/system/Emus/h700 /mnt/sdcard/Emus/h700"

for want in $CANDS; do
    case "$want" in
        *_libretro.so) file=$want ;;
        *.so)          continue ;;
        *)             file="${want}_libretro.so" ;;
    esac
    for d in $EMUDIRS "$CORES_PATH"; do
        for p in "$d"/*/"$file" "$d/$file"; do
            [ -f "$p" ] || continue
            echo "play: exec $p" >> "$LOG" 2>/dev/null
            exec "$RT/bin/minarch.elf" "$p" "$ROM"
        done
    done
done

# Last resort: any core whose name starts with the requested prefix.
for d in $EMUDIRS "$CORES_PATH"; do
    for p in "$d"/*/"${CORE%%_*}*" "$d/${CORE%%_*}*"; do
        [ -f "$p" ] || continue
        echo "play: fuzzy exec $p" >> "$LOG" 2>/dev/null
        exec "$RT/bin/minarch.elf" "$p" "$ROM"
    done
done

echo "play: no emulator core for sys=$SYS core=$CORE" >> "$LOG" 2>/dev/null
exit 3
