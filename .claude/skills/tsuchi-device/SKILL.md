---
name: tsuchi-device
description: Operate a TsuchiOS handheld (Anbernic H700) over SSH or ADB - check its health, read logs, take screenshots, drive the launcher UI, start games, copy ROMs, join Wi-Fi, update the launcher. Use whenever the task involves the physical handheld, tsuchi.local, osctl, or "the device".
---

# Tsuchi device

## Connecting from this computer

Try these in order and stop at the first that answers:

1. **SSH by name:** `ssh root@tsuchi.local osctl info` (mDNS; a second device on
   the same network is `tsuchi-2.local`).
2. **SSH by address:** if the owner gave an IP, `ssh root@<ip> osctl info`.
3. **USB:** `adb devices`, then `adb shell osctl info` (the cable must be in
   before the handheld powers on).

The default password is `root`. For key login without prompts, once:
`ssh root@tsuchi.local "osctl ssh add-key '$(cat ~/.ssh/id_ed25519.pub)'"`
(or put the key in `System/authorized_keys` on the system card).

Run every device command through `ssh root@<host> '<command>'` (or
`adb shell '<command>'`); copy files with `scp` / `adb push` / `adb pull`.
On Windows, `ssh` and `scp` are the built-in OpenSSH client.

If the MCP server `tsuchi` is configured (tools/tsuchi-mcp), its tools wrap the
same `osctl` commands and return screenshots as images.

## On the device

The rest of this file is the manual the device itself prints with
`osctl agents` (source: `os/overlay/usr/share/os/AGENTS.md`).

## Operating a TsuchiOS handheld

You are controlling an Anbernic H700 handheld (720x720 screen, 4x Cortex-A53,
1 GB RAM) running TsuchiOS: a BusyBox system on the vendor kernel, with the
Tsuchi launcher as its frontend and the vendor's 32-bit RetroArch for games.
Everything here goes through one command, `osctl`, which is part of the OS.

### Start here

1. `osctl doctor` - health check. `ok:false` means something is broken; read
   `problems` and `this_boot` before doing anything else.
2. `osctl info` - what is running, which cards, Wi-Fi, battery.
3. `osctl help` - every command. `osctl help --json` for a machine-readable table.

Query commands print JSON. Exit codes: 0 ok, 1 failed, 2 usage error,
3 the launcher is not running (UI commands need it). UI commands
(`ui key`, `ui screen`, `ui launch`, `ui open`) print `{"ok":true,"ack":N}`
once the launcher has handled them; a timeout exits 1.

### The layout you are working in

| Path | What | Writable |
|---|---|---|
| `/mnt/system` | system card (TF1): launcher, assets, stock RetroArch (`stock/`), `baseos.conf` | no - `osctl syscard rw` first, `ro` after |
| `/mnt/sdcard` | games card (TF2): `Roms/<SYSTEM>/`, `Saves/`, screenshots | yes |
| `/data` | persistent state: settings, logs (`/data/os/`), SSH keys, Wi-Fi | yes |
| `/` | the OS itself (A/B updated) | avoid; changes are lost on update |

With only one card inserted, TF1 is both: `/mnt/sdcard` (rw) and `/mnt/system` (ro).

### Common tasks

| Task | Commands |
|---|---|
| See the screen | `osctl shot` -> JSON with a path; copy it off with scp/sftp/adb pull |
| Jump to a launcher page | `osctl ui screen apps`, `osctl ui key down down a`, `osctl ui state` |
| Resume a recent game | `osctl ui screen switcher` → A continues the auto save, X starts fresh |
| See game details | `osctl ui screen gameinfo` (selected game), or Y on the game options page |
| Manage themes | `osctl themes` lists index, id, names, and accent in launcher order (does not apply one). `osctl settings set theme N` uses that index. `osctl ui screen themes` is the theme manager: import a zip, pick a `store.txt` entry, or set `catalog=` in `theme-store.conf` and press Y to refresh the JSON catalog |
| Scrape metadata | `osctl ui screen scrape` (Settings → Online scraper); configure `/data/tsuchi/scraper.conf`, then A on the current game |
| Play a game video | Game details (`Y` on the game options page) then **L**; plays the `<video>` URL or `media/videos/<game>.mp4` through mpv/ffplay |
| In-game quick menu | In a game press **MENU + SELECT** (save + screenshot + quit, then the launcher pause menu). Over SSH: `osctl game status|save|load|shot|pause|menu|exit`; `osctl ui screen quickmenu` opens the menu when the launcher is up |
| Share saves on the LAN | Settings → **Save sharing** (or `osctl ui screen saveshare`): A starts an HTTP server on 8787. A computer needs **no software**: open `http://<ip>:8787/`, download in section ① or upload in section ②; uploads import directly by default (uncheck to park them in Saves/incoming). "Send to handheld" pushes one game to save-peer.txt. CLI: `osctl save on/off/status/peer <host[:port]>/send ...`; optional PC CLI: `tools/save-transfer.py` |
| Jump by letter | On the game list, **L2 / R2** (or `osctl ui key l2` / `r2`) move to the previous or next letter. `osctl ui letter M` (or `#`) jumps straight to that group and opens the game list if another page is showing. Name sort groups A–Z; Chinese titles use pinyin. `osctl ui state` includes `"letter"`. L1/R1 still change the system rail |
| Start a game | `osctl games mario` to find it, `osctl ui launch "<title>"` to start it; `osctl ui key mode` or `esc` to leave. `osctl games` lists ROM files two folders under each system (same depth as 扫描子目录), and skips `APPS`, `Imgs`, `media`, and `saves`. Lines are `system<TAB>path` |
| Play time | `osctl activity` reads `playtime.txt`. Each line is `seconds<TAB>launches<TAB>rom`, longest first. It does not change the file |
| Favourites | `osctl fav` lists ROM paths from `fav.txt`, one per line. The launcher rewrites that file when a star changes. It does not add or remove a favourite |
| Per-game CPU | `osctl gov get "<rom>"`, `osctl gov set "<rom>" 0|1|2` (power-save, balanced, performance), `osctl gov clear "<rom>"`. Stored in `game-gov.txt`. The next `play.sh` launch applies it when the kernel has a governor file. No line keeps the global CPU mode |
| Per-game video thread | `osctl vthread get "<rom>"`, `osctl vthread set "<rom>" 0|1`, `osctl vthread clear "<rom>"`. Stored in `game-thread.txt` as RetroArch `video_threaded`. The next launch passes it. This is not an on-screen battery or clock |
| Per-game integer scale | `osctl iscale get "<rom>"`, `osctl iscale set "<rom>" 0|1`, `osctl iscale clear "<rom>"`. Stored in `game-scale.txt` as RetroArch `video_scale_integer`. The next launch passes it. This is not an on-screen battery or clock |
| Per-game mute | `osctl amute get "<rom>"`, `osctl amute set "<rom>" 0|1`, `osctl amute clear "<rom>"`. 0 leaves sound on, 1 sets RetroArch `audio_mute`. Stored in `game-mute.txt`. This is not an on-screen overlay |
| Per-game smooth | `osctl vsmooth get "<rom>"`, `osctl vsmooth set "<rom>" 0|1`, `osctl vsmooth clear "<rom>"`. 0 is sharp pixels, 1 sets RetroArch `video_smooth`. Stored in `game-smooth.txt`. This is not an on-screen overlay |
| Per-game rewind | `osctl rewind get "<rom>"`, `osctl rewind set "<rom>" 0|1`, `osctl rewind clear "<rom>"`. 0 is off, 1 sets RetroArch `rewind_enable`. Stored in `game-rewind.txt`. This is not an on-screen overlay |
| Per-game fast-forward | `osctl ffwd get "<rom>"`, `osctl ffwd set "<rom>" 0|2|3|4|5`, `osctl ffwd clear "<rom>"`. 0 is unlimited, 2–5 is that many times (`fastforward_ratio`). 1 is rejected. Stored in `game-ffwd.txt`. The cap applies when fast-forward is held. The game does not start already sped up. This is not an on-screen overlay |
| Per-game volume | `osctl gvol get "<rom>"`, `osctl gvol set "<rom>" <-12..12>`, `osctl gvol clear "<rom>"`. Integer dB for RetroArch `audio_volume`. 0 is stored and is different from no row. Stored in `game-vol.txt`. This does not change the launcher volume and is not an on-screen overlay |
| Per-game aspect | `osctl aspect get "<rom>"`, `osctl aspect set "<rom>" 0|1|5|22`, `osctl aspect clear "<rom>"`. 0 is 4:3, 1 is 16:9, 5 is 1:1, 22 is the core's own ratio (`aspect_ratio_index`). Stored in `game-aspect.txt`. This does not change integer scaling and is not an on-screen overlay |
| Per-game rotation | `osctl rotate get "<rom>"`, `osctl rotate set "<rom>" 0|1|2|3`, `osctl rotate clear "<rom>"`. 0 is none, 1 is 90 degrees clockwise, 2 is 180, 3 is 270 (`video_rotation`). Stored in `game-rotate.txt`. This does not change aspect ratio and is not an on-screen overlay |
| Per-game run-ahead | `osctl ahead get "<rom>"`, `osctl ahead set "<rom>" 0|1|2|3|4`, `osctl ahead clear "<rom>"`. 0 turns `run_ahead_enabled` off. 1–4 turns it on and sets `run_ahead_frames`. Stored in `game-ahead.txt`. This does not enable a second core instance and is not an on-screen overlay |
| Per-game frame delay | `osctl fdelay get "<rom>"`, `osctl fdelay set "<rom>" 0..8`, `osctl fdelay clear "<rom>"`. Milliseconds for RetroArch `video_frame_delay`. 0 is stored and is different from no row. Stored in `game-delay.txt`. This does not change run-ahead and is not an on-screen overlay |
| Per-game auto save | `osctl asave get "<rom>"`, `osctl asave set "<rom>" 0|1|2|3`, `osctl asave clear "<rom>"`. 0 is both off, 1 is save on exit, 2 is load on start, 3 is both. Stored in `game-asave.txt` and overrides the global toggles for that ROM. No row leaves the global settings. This does not delete saves |
| Per-game overscan | `osctl crop get "<rom>"`, `osctl crop set "<rom>" 0|1`, `osctl crop clear "<rom>"`. 0 keeps the full frame, 1 sets RetroArch `video_crop_overscan`. Stored in `game-crop.txt`. This does not change aspect ratio and is not an on-screen overlay |
| Per-game audio latency | `osctl latency get "<rom>"`, `osctl latency set "<rom>" 32|64|96|128`, `osctl latency clear "<rom>"`. Milliseconds for RetroArch `audio_latency`. Stored in `game-latency.txt`. This does not change volume or mute and is not an on-screen overlay |
| Per-game vertical sync | `osctl vsync get "<rom>"`, `osctl vsync set "<rom>" 0|1`, `osctl vsync clear "<rom>"`. 0 turns RetroArch `video_vsync` off, 1 turns it on. Stored in `game-vsync.txt`. This does not change overscan or audio latency and is not an on-screen overlay |
| Per-game audio sync | `osctl audsync get "<rom>"`, `osctl audsync set "<rom>" 0|1`, `osctl audsync clear "<rom>"`. 0 turns RetroArch `audio_sync` off, 1 turns it on. Stored in `game-audsync.txt`. This does not change audio latency or vertical sync and is not an on-screen overlay |
| Per-game black frames | `osctl bfi get "<rom>"`, `osctl bfi set "<rom>" 0|1`, `osctl bfi clear "<rom>"`. 0 turns RetroArch `video_black_frame_insertion` off, 1 inserts a black frame between pictures. Stored in `game-bfi.txt`. This does not change vertical sync or audio sync and is not an on-screen overlay |
| Per-game rewind step | `osctl rstep get "<rom>"`, `osctl rstep set "<rom>" 1|2|4|6|8`, `osctl rstep clear "<rom>"`. Frames for RetroArch `rewind_granularity`. Stored in `game-rstep.txt`. This does not turn rewind on or off and is not an on-screen overlay |
| Per-game fast-forward skip | `osctl ffskip get "<rom>"`, `osctl ffskip set "<rom>" 0|1`, `osctl ffskip clear "<rom>"`. 0 keeps every frame, 1 sets RetroArch `fastforward_frameskip`. Stored in `game-ffskip.txt`. This does not change the fast-forward cap and is not an on-screen overlay |
| Per-game hard sync | `osctl hsync get "<rom>"`, `osctl hsync set "<rom>" 0|1|2|3`, `osctl hsync clear "<rom>"`. 0 turns `video_hard_sync` off. 1–3 turns it on and sets `video_hard_sync_frames`. Stored in `game-hsync.txt`. This does not change vertical sync and is not an on-screen overlay |
| Per-game sample rate | `osctl arate get "<rom>"`, `osctl arate set "<rom>" 44100|48000`, `osctl arate clear "<rom>"`. Hz for RetroArch `audio_out_rate`. Stored in `game-arate.txt`. This does not change latency, volume, mute, or audio sync and is not an on-screen overlay |
| Per-game swapchain | `osctl chain get "<rom>"`, `osctl chain set "<rom>" 2|3`, `osctl chain clear "<rom>"`. Image count for RetroArch `video_max_swapchain_images`. 2 is lower latency, 3 is smoother. Stored in `game-chain.txt`. This does not change vertical sync or hard sync and is not an on-screen overlay |
| Per-game save-slot advance | `osctl sindex get "<rom>"`, `osctl sindex set "<rom>" 0|1`, `osctl sindex clear "<rom>"`. 0 stays on the current slot, 1 sets RetroArch `savestate_auto_index`. Stored in `game-sindex.txt`. This does not change auto save or auto load and does not delete saves |
| Per-game timing skew | `osctl skew get "<rom>"`, `osctl skew set "<rom>" 0|2|5|10`, `osctl skew clear "<rom>"`. Hundredths of RetroArch `audio_max_timing_skew`: 0 is 0.00, 2 is 0.02, 5 is 0.05, 10 is 0.10. Stored in `game-skew.txt`. This does not change latency, sample rate, or audio sync |
| Per-game SRAM interval | `osctl sram get "<rom>"`, `osctl sram set "<rom>" 0|10|30|60|300`, `osctl sram clear "<rom>"`. Seconds for RetroArch `autosave_interval`. 0 is stored and disables the timer. Stored in `game-sram.txt`. This does not change savestate auto save, auto load, or slot advance, and does not delete saves |
| Per-game swap interval | `osctl vswap get "<rom>"`, `osctl vswap set "<rom>" 1|2|3|4`, `osctl vswap clear "<rom>"`. RetroArch `video_swap_interval`. 1 swaps every refresh. Stored in `game-vswap.txt`. This does not change vertical sync, hard sync, or the swapchain image count |
| Per-game input poll | `osctl ipoll get "<rom>"`, `osctl ipoll set "<rom>" 0|1|2`, `osctl ipoll clear "<rom>"`. RetroArch `input_poll_type_behavior`. 0 is early, 1 is normal, 2 is late. Stored in `game-ipoll.txt`. This does not change frame delay, run-ahead, or hard sync |
| Per-game rewind buffer | `osctl rbuf get "<rom>"`, `osctl rbuf set "<rom>" 10|20|50|100`, `osctl rbuf clear "<rom>"`. Megabytes for RetroArch `rewind_buffer_size`. Stored in `game-rbuf.txt`. This does not turn rewind on or off and does not change the rewind step |
| Per-game resampler | `osctl resamp get "<rom>"`, `osctl resamp set "<rom>" 0|1`, `osctl resamp clear "<rom>"`. RetroArch `audio_resampler`. 0 is sinc, 1 is nearest. Stored in `game-resamp.txt`. This does not change latency, sample rate, audio sync, volume, or mute |
| Per-game max frame latency | `osctl mlat get "<rom>"`, `osctl mlat set "<rom>" 1|2|3`, `osctl mlat clear "<rom>"`. RetroArch `video_max_frame_latency`. 1 is the shortest queue. Stored in `game-mlat.txt`. This does not change vertical sync, hard sync, swap interval, swapchain image count, or frame delay |
| Per-game turbo period | `osctl tper get "<rom>"`, `osctl tper set "<rom>" 2|4|6|8|10`, `osctl tper clear "<rom>"`. Frames for RetroArch `input_turbo_period`. Stored in `game-tper.txt`. This does not change turbo mode and does not bind a turbo button |
| Per-game rate control | `osctl rctl get "<rom>"`, `osctl rctl set "<rom>" 0|1`, `osctl rctl clear "<rom>"`. RetroArch `audio_rate_control`. 0 is off, 1 is on. Stored in `game-rctl.txt`. This does not change audio sync, latency, sample rate, resampler, timing skew, volume, or mute |
| Per-game automatic frame delay | `osctl fdauto get "<rom>"`, `osctl fdauto set "<rom>" 0|1`, `osctl fdauto clear "<rom>"`. RetroArch `video_frame_delay_auto`. 0 is off, 1 is on. Stored in `game-fdauto.txt`. This does not change the manual frame delay, max frame latency, run-ahead, or hard sync |
| Per-game turbo mode | `osctl tmode get "<rom>"`, `osctl tmode set "<rom>" 0|1|2`, `osctl tmode clear "<rom>"`. RetroArch `input_turbo_mode`. 0 is classic hold, 1 is single button, 2 is toggle. Stored in `game-tmode.txt`. This does not change the turbo period and does not bind a turbo button |
| Time zones | `osctl zones` lists the 22 zones in settings order: index, id, Chinese label, and 1 if that zone is current. It does not change the zone |
| 12-hour clock | `osctl settings set hour12 0|1`. 0 is 24-hour. 1 shows AM/PM on the launcher status bar and in `GET /api/status`. This does not draw a clock over a game |
| Low battery tint | `osctl settings set low_bat N`. 0 turns the launcher battery tint off. The default is 15. Values above 50 act as 50. `GET /api/status` reports `low_bat` and `battery_low`. This does not draw over a game |
| UI sounds | `osctl settings set ui_sound 0|1`. 1 plays launcher clicks. 0 is quiet. Game audio is unchanged |
| File name | `osctl settings set show_file 0|1`. 0 keeps the cleaned title. 1 shows the file stem in the list. Search still uses the cleaned title |
| Confirm launch | `osctl settings set confirm_launch 0|1`. 1 asks before a game starts from the list, search, folder browser, or game options. The highlighted button is Cancel. `osctl launch` still starts immediately |
| Screenshot list | `osctl shots` lists png, jpg, and bmp files in `/mnt/sdcard/tsuchi/screenshots`, newest first. Each line is `seconds<TAB>name`. It does not return the image bytes. `osctl shot` still captures one picture. Apps → 截图 (`osctl ui screen shots`) opens the same names and can show one; **X** captures the current frame. The apps-grid tile still saves immediately |
| ROM counts | `osctl counts` lists one line per system folder: `name<TAB>count`. The same name on two cards is added together. It does not start a game |
| BIOS report | `osctl bios`, `osctl ui screen bios`, or Apps → 固件检查 (Y on the About page). A line is `id<TAB>ok` or `id<TAB>missing` and, for NDS, the missing file name. It does not download a BIOS and it does not block launch |
| Newly added ROMs | `osctl added`, `osctl ui screen added`, or Apps → 最近加入. Files by mtime, newest first. Not play history. It does not delete a file |
| Sidecar art | `osctl sidecar` lists ROMs that have no `Imgs/<stem>.png` beside them. It does not open `covers.pack`, so a packed cover can still exist |
| Recently added | `osctl added` lists ROM files by mtime, newest first. Each line is `seconds<TAB>path`. This is file time, not play history. It does not delete a file |
| Per-game cores | `osctl overrides` lists `game-cores.txt`. Each line is `core<TAB>rom`. A core must be a plain name. A path containing `..` is dropped. It does not start a game |
| Soft patches | `osctl patches` lists ROMs that have a same-name `.ips` or `.bps` beside them. Each line is `ips` or `bps`, then the ROM path. The patch is not read and not applied |
| Cheat files | `osctl cheats` lists ROMs that have a same-name `.cht` beside them. The file is not read and cheats are not enabled |
| Playlist tracks | `osctl tracks <file>` lists every name inside one `.m3u`, `.cue`, or `.gdi`. Each line is `1` or `0`, then the name. `1` means a non-empty file is in the same folder. A path containing `..` is rejected. It does not delete a file |
| Hide a game | Game options → 隐藏, or `osctl hide add "<rom>"`, drops it from the home list, Recent, collections, and search. Apps → 已隐藏, or `osctl ui screen hidden`, puts one back with A. `osctl hide remove` puts it back. `osctl hide list` prints `hidden.txt`. The folder browser can still open the file. Nothing is deleted |
| Favourites file | `fav.txt` is the path list. A favourite whose ROM is gone stays in that file across a launcher restart. `osctl stale` and Apps → 游戏库检查 → 失效记录 show it. Dropping the row removes the path. Putting the ROM back restores the star |
| Boot into the last game | `osctl settings set boot_last 1`. Off by default. The first launcher start after a reboot opens the last played ROM. A hidden ROM, or one missing from the card, is skipped. Leaving the game returns to the launcher until the next reboot |
| Save slots | `osctl saves "<rom>"` lists RetroArch states for that game: slot, bytes, and whether a thumbnail exists. Slot 0 is `.state`, slot 10 is `.state.auto`. `osctl saves delete "<rom>" <slot>` deletes that slot and its thumbnail. `osctl saves copy "<rom>" <from> <to>` copies one slot onto another. Neither command touches SRAM. Apps → 存档管理, or `osctl ui screen savemgr`, is the same list with preview |
| Multi-disc playlists | `osctl playlist` lists disc sets that have no `.m3u` yet: folder, stem, disc count. `osctl playlist make "<folder>" "<stem>"` writes that playlist. It does not delete disc files. Apps → 多碟列表, or `osctl ui screen playlist` |
| Random picker | Apps → 随机挑选, or `osctl ui screen pick`. L/R switches all / never played / least played. A launches, X rerolls |
| Same folded title | `osctl dupes` lists ROM files whose folded titles match (case, tags in parentheses, pinyin). Each line is `key<TAB>path`. It does not delete a file. The LAN page `GET /api/dupes` is the same list. Apps → 游戏库检查, or `osctl ui screen library`, shows the same list on the panel |
| Missing playlist files | `osctl missing` lists `.m3u`, `.cue`, and `.gdi` entries whose file is not in the same folder. Each line is `playlist<TAB>name`. `..` in a name is ignored. It does not delete a file. The library check page shows the same list |
| Stale list rows | `osctl stale` lists history, favourite, hidden, and collection paths whose ROM is gone. Each line is `kind<TAB>path`. On the library check page, A drops one stale row. It does not delete a ROM |
| HDMI letterbox | `osctl geometry 1280 720` prints the centred square the UI would draw (`draw_w`, `draw_h`, `ox`, `oy`). It does not switch the HDMI output. The cable path is still unproven on a panel |
| Change settings | `osctl settings` (all), `osctl settings get volume`, `osctl settings set volume 60`, `osctl settings set brightness 70`, `osctl settings set cpu 2` |
| Collections | `osctl collections list`, `osctl collections add "通勤"`, `osctl collections toggle "通勤" "<rom path>"`, `osctl collections remove ...` |
| Power | `osctl power status`, `osctl power sleep`, `osctl power wake` (standby keeps Wi-Fi/SSH up) |
| Discover what you can do | `osctl ai` (JSON manifest), `osctl help --json`, `osctl guide` |
| See version / author | `osctl ui screen about` (alias of `info`) |
| Re-run first setup | `osctl ui screen setup` (or Apps → Setup guide) |
| List apps / cores | `osctl apps`, `osctl cores` |
| Maintenance | `osctl task list`, `osctl task run check`, `osctl task run clear-scan`, `osctl task run clear-catalog`, `osctl task run space`, `osctl task run clear-history`, `osctl task run backup`, `osctl task run rescan`. Same screen as Apps → 维护. These never delete ROMs or saves. `space` only reports free space. `clear-history` deletes the recent list, play time, and the open session file, and asks first on the device. `backup` writes settings to the games card `Backup/` and does not include saves. `rescan` only drops the scan cache; `osctl frontend restart` rebuilds the library. On the device, 重新扫描 restarts the launcher itself. The LAN page cannot run `backup`, `clear-history`, or `rescan` |
| LAN status page | `osctl web on` (port 8765, no password). A browser on the LAN can read status, recent history and collection names, browse `Roms/` at `/library`, and run check / clear-scan / clear-catalog. `osctl web off` stops it. Apps → 网页状态 toggles the same server. Turn it off when you are done |
| Browse folders | `osctl ui screen browse` or Apps → 目录. Stays under the ROM roots. A starts a ROM, including one in a subfolder, using that system folder's core. Non-game files are refused. Settings → Scan subfolders (`scan_nested`, default off) also puts those files in the game list on the next launch |
| PortMaster check | `osctl ui screen pmcheck` or Apps → PortMaster. Reports whether bash, python3, and SDL2 are on the image. It does not install or launch a port |
| Launcher stuck or frozen | `osctl frontend restart` |
| Why did the launcher die | `osctl logs frontend 80`, `osctl logs boot 80` |
| Join Wi-Fi | `osctl wifi connect "<ssid>" "<password>"` |
| Add a game | `scp game.gba root@tsuchi.local:/mnt/sdcard/Roms/GBA/` then `osctl frontend restart` |
| Push a file from the computer | `python tools/tsuchi-push.py game.gba /mnt/sdcard/Roms/GBA/` (or MCP `tsuchi_push`) |
| Install a system update | `osctl update <url|file> [--reboot]` |
| Pair Bluetooth with a code | Bluetooth page → `SELECT` to type a PIN / confirmation code → `A` |
| Update the launcher | `osctl syscard rw`, copy to `/mnt/system/System/`, `osctl syscard ro`, `osctl frontend restart` |
| What did earlier agents do | `osctl logs agent` |
| Back up before risky work | `osctl backup` (to the games card) or Apps → 维护 → 备份设置, or `ssh root@tsuchi.local osctl backup - > tsuchi.tgz`. The archive is every regular file under `/data/tsuchi` (including `system.conf`, Wi-Fi, collections, and the button map), SSH keys, and OS switches. Logs, scratch files, and the scan/theme caches are left out. Add `--saves` to include `/mnt/sdcard/Saves`. Undo with `osctl restore <file>`, or Apps → 维护 → 恢复备份, which writes back the newest `.tar.gz` in `Backup/` after a confirm step and does not delete games or saves. The LAN page cannot run either |

### What is open

The owner has deliberately opened the whole handheld to agents:

- **Launcher**: any page, any button, launch games, open apps, screenshots.
- **Settings**: every `system.conf` key plus theme, volume, brightness, language,
  sort, high contrast and reduce motion.
- **Content**: collections, favourites, save states (through the launcher and
  `Saves/`), ROM library (read), backups.
- **System**: Wi-Fi, Bluetooth, SSH, power/standby/wake, logs, cards, updates,
  and a root shell. Files under `/mnt/sdcard` and `/data` are yours to arrange.
- The only limits are the storage rules below and the owner's explicit
  instructions. When in doubt, read `osctl ai` / `osctl help --json`, then ask.

### Rules

- **Collect evidence before changing anything.** Run `osctl doctor` and read
  the logs first. Do not reboot to "see if it helps": the logs of the failing
  boot are your only evidence, and a reboot that fails may take the network
  (and you) with it.
- **Leave the system card read-only.** `osctl syscard rw` only for the copy you
  need, then `osctl syscard ro`. Run `sync` after writing to any card.
- **Do not edit files under `/etc`, `/usr` or `/sbin`.** They belong to the OS
  image and are replaced on update. Ask the owner first if you think you must.
- **Never run `fsck`, `mkfs`, `dd` to a card, or `rm -rf` on `/mnt/*`.** The
  games card holds the owner's ROMs and saves.
- **Reboot and power off only when the owner asked for it.**
- Do not turn SSH or Wi-Fi off from a remote session: you will lose the device.
- Every state-changing `osctl` command is recorded in `/data/os/agent.log`.

### Without the network

With a USB data cable connected before power-on, ADB works with no Wi-Fi:
`adb shell osctl doctor`, `adb pull <path>`.

### About

TsuchiOS is made by [@aoxzh](https://x.com/aoxzh). Follow on X:
<https://x.com/aoxzh>. Built on [BaseOS](https://github.com/pvaibhav/BaseOS)
by pvaibhav.
