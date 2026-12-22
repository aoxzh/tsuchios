# Web status

A small page for a person on the same network. It is not a second launcher, and
it is not save sharing (that stays on port 8787).

!!! warning
    There is no password. Start it on a network you trust, and turn it off
    when you are done.

## Start and stop

On the device: **Apps → 应用 → 网页状态**. Pressing it again stops the server.

```sh
osctl web on          # port 8765
osctl web on 8765
osctl web status
osctl web off
```

Then open `http://tsuchi.local:8765/` from a browser on the LAN.

## What the page can do

- Show whether the scan cache, settings, and play history exist, plus the
  battery percent when the kernel exports it, and the OS name from
  `/etc/os-release`.
- Show the launcher's last state line (the same JSON as `osctl ui state`),
  the last eight history lines, collection names, favourite ROM paths, hidden ROM paths, and up to six `played`
  rows from `playtime.txt` (seconds, launches, ROM), longest first.
- Run four maintenance tasks: check config, clear the scan cache, clear the
  theme catalog, and report free space. These are the same tasks as
  [维护](apps.md). They do not delete ROMs, saves, or history.

`backup`, `rescan` (which restarts the launcher), reboot, power off, and a
shell are not on this page. Use `osctl` for those. The backup task writes
settings onto the games card.

`GET /api/status` is the same information as JSON, plus `hour12`, `clock`, `low_bat`, `battery_low`, `ui_sound`, `show_file`, `confirm_launch`, and `boot_last`. `clock` follows the launcher setting: 24-hour, or 12-hour with AM/PM. `low_bat` is the launcher battery tint percent. `battery_low` is true when the reading is at or below that percent. `ui_sound` is the launcher click switch. `show_file` is 1 when the list shows the file stem. `confirm_launch` is 1 when the UI asks before a game starts. `boot_last` is 1 when the first launcher start after a reboot opens the last played ROM. None of these draw over a game. `POST /api/task/check`,
`POST /api/task/clear-scan`, `POST /api/task/clear-catalog`, and
`POST /api/task/space` run a task. Anything else, including `backup`, `rescan`, and `clear-history`, is refused.

`GET /api/saves?stem=Zelda` lists save slots for that name under the saves directory. Slot 0 is `.state`, slot 10 is the auto save. A stem that contains `..` or a slash is rejected. The response does not include the save bytes.

`GET /api/dupes` lists ROM files under the ROM roots whose folded titles match. The fold ignores case and tags such as `(USA)`, and uses pinyin for Chinese. It does not delete files. A single copy of a name is omitted.

`GET /api/missing` lists `.m3u`, `.cue`, and `.gdi` entries whose file is not in the same folder. A name containing `..` is ignored. It does not delete files.

`GET /api/geometry?w=1280&h=720` returns the centred square the UI would draw on that framebuffer (`draw_w`, `draw_h`, `ox`, `oy`). It does not switch HDMI. Width or height outside 1..8192 is rejected.

`GET /api/iscale?rom=` reads the per-game integer-scale override (`mode` 0, 1, or null). It does not change the setting and does not draw over the game. A missing `rom` is rejected.

`GET /api/amute?rom=` reads the per-game mute (`mode` 0 sound on, 1 muted, or null). It does not change the setting and does not draw over the game. A missing `rom` is rejected.

`GET /api/vsmooth?rom=` reads the per-game bilinear filter (`mode` 0 sharp, 1 smooth, or null). It does not change the setting and does not draw over the game. A missing `rom` is rejected.

`GET /api/rewind?rom=` reads the per-game rewind switch (`mode` 0 off, 1 on, or null). It does not change the setting and does not draw over the game. A missing `rom` is rejected.

`GET /api/ffwd?rom=` reads the per-game fast-forward cap (`mode` 0 unlimited, 2–5 times, or null). It does not change the setting, does not start the game already sped up, and does not draw over the game. A missing `rom` is rejected.

`GET /api/gvol?rom=` reads the per-game volume offset (`db` from -12 to 12, or null). 0 is a stored offset, not a missing row. It does not change the launcher volume and does not draw over the game. A missing `rom` is rejected.

`GET /api/aspect?rom=` reads the per-game aspect ratio (`mode` 0, 1, 5, 22, or null). 0 is 4:3, 1 is 16:9, 5 is 1:1, and 22 is the core's own ratio. It does not change integer scaling and does not draw over the game. A missing `rom` is rejected.

`GET /api/rotate?rom=` reads the per-game rotation (`mode` 0, 1, 2, 3, or null). 0 is none, 1 is 90 degrees clockwise, 2 is 180, and 3 is 270. It does not change aspect ratio and does not draw over the game. A missing `rom` is rejected.

`GET /api/ahead?rom=` reads the per-game run-ahead (`mode` 0–4, or null). 0 is off, and 1–4 is that many frames. It does not enable a second core instance and does not draw over the game. A missing `rom` is rejected.

`GET /api/fdelay?rom=` reads the per-game frame delay (`mode` 0–8 milliseconds, or null). 0 is a stored delay, not a missing row. It does not change run-ahead and does not draw over the game. A missing `rom` is rejected.

`GET /api/asave?rom=` reads the per-game auto-save override (`mode` 0, 1, 2, 3, or null). 0 is both off, 1 is save only, 2 is load only, and 3 is both. null leaves the global toggles. It does not delete saves. A missing `rom` is rejected.

`GET /api/crop?rom=` reads the per-game overscan crop (`mode` 0 full frame, 1 crop edges, or null). It does not change aspect ratio and does not draw over the game. A missing `rom` is rejected.

`GET /api/latency?rom=` reads the per-game audio latency (`mode` 32, 64, 96, 128 milliseconds, or null). It does not change volume or mute and does not draw over the game. A missing `rom` is rejected.

`GET /api/vsync?rom=` reads the per-game vertical sync (`mode` 0 off, 1 on, or null). It does not change overscan or audio latency and does not draw over the game. A missing `rom` is rejected.

`GET /api/audsync?rom=` reads the per-game audio sync (`mode` 0 off, 1 on, or null). It does not change audio latency or vertical sync and does not draw over the game. A missing `rom` is rejected.

`GET /api/bfi?rom=` reads the per-game black frame insertion (`mode` 0 off, 1 on, or null). It does not change vertical sync or audio sync and does not draw over the game. A missing `rom` is rejected.

`GET /api/rstep?rom=` reads the per-game rewind step (`mode` 1, 2, 4, 6, 8 frames, or null). It does not turn rewind on or off and does not draw over the game. A missing `rom` is rejected.

`GET /api/ffskip?rom=` reads the per-game fast-forward frame skip (`mode` 0 keep every frame, 1 skip, or null). It does not change the fast-forward cap and does not draw over the game. A missing `rom` is rejected.

`GET /api/hsync?rom=` reads the per-game hard sync (`mode` 0 off, 1–3 frames, or null). It does not change vertical sync and does not draw over the game. A missing `rom` is rejected.

`GET /api/arate?rom=` reads the per-game output sample rate (`mode` 44100, 48000, or null). It does not change latency, volume, mute, or audio sync and does not draw over the game. A missing `rom` is rejected.

`GET /api/chain?rom=` reads the per-game swapchain image count (`mode` 2, 3, or null). 2 is lower latency, 3 is smoother. It does not change vertical sync or hard sync and does not draw over the game. A missing `rom` is rejected.

`GET /api/sindex?rom=` reads the per-game save-slot advance (`mode` 0 stay, 1 next slot, or null). It does not change auto save or auto load and does not delete saves. A missing `rom` is rejected.

`GET /api/skew?rom=` reads the per-game timing skew (`mode` 0, 2, 5, 10, or null). 5 means 0.05. It does not change latency, sample rate, or audio sync and does not draw over the game. A missing `rom` is rejected.

`GET /api/sram?rom=` reads the per-game SRAM autosave interval in seconds (`mode` 0, 10, 30, 60, 300, or null). 0 disables the timer. It does not change save states and does not delete saves. A missing `rom` is rejected.

`GET /api/vswap?rom=` reads the per-game swap interval (`mode` 1, 2, 3, 4, or null). 1 swaps every refresh. It does not change vertical sync, hard sync, or the swapchain image count and does not draw over the game. A missing `rom` is rejected.

`GET /api/ipoll?rom=` reads the per-game input poll (`mode` 0 early, 1 normal, 2 late, or null). It does not change frame delay, run-ahead, or hard sync and does not draw over the game. A missing `rom` is rejected.

`GET /api/rbuf?rom=` reads the per-game rewind buffer in megabytes (`mode` 10, 20, 50, 100, or null). It does not turn rewind on or off and does not change the rewind step. A missing `rom` is rejected.

`GET /api/resamp?rom=` reads the per-game audio resampler (`mode` 0 sinc, 1 nearest, or null). It does not change latency, sample rate, audio sync, volume, or mute and does not draw over the game. A missing `rom` is rejected.

`GET /api/mlat?rom=` reads the per-game max frame latency (`mode` 1, 2, 3, or null). 1 is the shortest queue. It does not change vertical sync, hard sync, swap interval, swapchain image count, or frame delay and does not draw over the game. A missing `rom` is rejected.

`GET /api/tper?rom=` reads the per-game turbo period in frames (`mode` 2, 4, 6, 8, 10, or null). It does not change turbo mode and does not bind a turbo button. A missing `rom` is rejected.

`GET /api/rctl?rom=` reads the per-game dynamic rate control (`mode` 0 off, 1 on, or null). It does not change audio sync, latency, sample rate, resampler, timing skew, volume, or mute and does not draw over the game. A missing `rom` is rejected.

`GET /api/fdauto?rom=` reads the per-game automatic frame delay (`mode` 0 off, 1 on, or null). It does not change the manual frame delay, max frame latency, run-ahead, or hard sync and does not draw over the game. A missing `rom` is rejected.

`GET /api/tmode?rom=` reads the per-game turbo mode (`mode` 0 classic, 1 single button, 2 toggle, or null). It does not change the turbo period and does not bind a turbo button. A missing `rom` is rejected.

`GET /api/zones` lists the 22 time zones in settings order. `current` is the index of `TSUCHI_TZ` or `/data/timezone`, or -1 when neither names a listed zone. It does not change the zone.

`GET /api/bios` lists the systems that need a BIOS. Each row has `id` and `status` (`ok` or `missing`). NDS also names the missing `file`. It does not download a BIOS and it does not start a game.

`GET /api/sidecar` lists ROM paths that have no `Imgs/<stem>.png` beside them. It does not open `covers.pack` and it does not download art.

`GET /api/added` lists ROM files by modification time, newest first. Each row has `mtime` (seconds) and `path`. This is file time, not play history. It does not delete a file.

`GET /api/overrides` lists per-game cores from `game-cores.txt`. Each row has `core` and `rom`. A core must be a plain name. A path containing `..` is left out. It does not start a game.

`GET /api/patches` lists ROMs that have a same-name `.ips` or `.bps` beside them. Each row has `kind` (`ips` or `bps`) and `path`. The patch file is not read and not applied.

`GET /api/cheats` lists ROM paths that have a same-name `.cht` beside them. The cheat file is not read and cheats are not enabled.

`GET /api/tracks?path=GBA/set.m3u` lists every name in that playlist. Each row has `name` and `present`. `present` is true when a non-empty file with that name is in the same folder. A path containing `..` is rejected. It does not delete a file.

`GET /api/shots` lists png, jpg, and bmp files in the launcher screenshot folder, newest first. Each row has `mtime` and `name`. It does not return the image bytes.

`GET /api/counts` lists one row per system folder, with `system` and `count`. The same folder name on two cards is added together. It does not start a game.

## Library

`/library` lists folders under the ROM roots (`/mnt/sdcard/Roms` and
`/mnt/mmc/Roms`, or `TSUCHI_ROMS`). Open a system, then a subfolder. A box at
the top filters the current folder by name (not case-sensitive). Game files
are marked **game**. Anything else is marked **not a game**. Neither is a
link: the page does not download ROMs and does not start games.

`GET /api/library` and `GET /api/library?path=GBA` return the same list as
JSON. Add `q=zelda` to keep only names that contain that text. Each file is
`{"name","rom"}`. A path that contains `..` is rejected. `q` is only a name
filter; it is not a path.
