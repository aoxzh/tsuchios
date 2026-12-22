# Home and games

This is the screen after boot. The top rail is the catalogue. The left column
is the list. The right column is the selected game.

```text
┌────────────────────────────────────────────┐
│  clock                              battery│
│  [Recent] [Collection] [FC] [GBA] [PS] ... │
│  ┌──────────────────┐  ┌─────────────────┐ │
│  │  1942            │  │                 │ │
│  │  Apple           │  │     cover       │ │
│  │ > Axe            │  │                 │ │
│  │  Banana          │  │ GBA · A · 3/80  │ │
│  └──────────────────┘  └─────────────────┘ │
│ A Play  Y Search  L/R Section  L2/R2 A-Z   │
└────────────────────────────────────────────┘
```

The letter between the system and the count (`A` in the picture) is the group
the highlighted game belongs to. `osctl ui state` reports it as `"letter"`.
When a game has no picture, the right side stays empty. `osctl sidecar` lists
ROMs that have no `Imgs/<stem>.png` beside them. It does not open `covers.pack`.

## The rail

**L1** and **R1** move between sections. The order is:

1. **最近** (Recent), if you have played anything.
2. Your collections, up to eight.
3. One icon per system that actually has ROMs.

Recent is play history, newest first. It does not follow the name sort. `osctl added` lists ROM files by modification time instead, newest first. That is not play history.

## The list

| Button | Action |
|---|---|
| Up / Down | One game. Hold to repeat. |
| Left / Right | One page (10 rows). |
| **L2 / R2** | Previous / next **letter**. Hold to repeat. |
| A | Start the game. |
| X | [Game options](#game-options): core, save slot, collection, favourite, hide. |
| Y | Search (pinyin, initials, English aliases). |
| B | [Apps](apps.md). |
| SELECT | Jump to a random *other* game in this list. |
| START | [Settings](settings.md). |

L2 used to do the same thing as L1. It is now the letter jump. L1/R1 still
change section. If you had remapped L2 onto L1 in **Settings → 按键映射**, that
remap still wins.

### Letters

Name sort is the default (**Settings → 排序 → 名称**). The list is grouped.
**显示文件名** (`osctl settings set show_file 1`) shows the file stem instead,
and name order follows that stem. Search still uses the cleaned title.

- A–Z, case-insensitive. `(USA)`, `[!]`, and similar tags are ignored, so
  `Zelda (USA)` is under **Z**.
- Chinese titles use pinyin. `马里奥` sits with **M** (`ma`). `超级马里奥`
  sits with **C** (`chao`).
- Digits and symbols share **#**, after Z. `1942` is in that group.

On **最近** and **玩得最久**, L2/R2 still move to the next row whose letter
differs. Those lists are not alphabetical, so the jump is a skip, not a
section.

A toast shows the letter you landed on. If the whole list is one letter, the
toast says there is no other letter.

`osctl ui letter M` jumps straight to that group (A–Z, or `#` for digits and
symbols). If that letter is not in the current list, the selection stays and
the toast says so. The command opens the game list first when another page
is showing. It does not start a game.

```sh
osctl ui key r2
osctl ui letter M
osctl ui state
```

## Game options

**X** opens them for the highlighted game.

| Row | What it does |
|---|---|
| 开始游戏 | A launches. If **启动前确认** is on, A asks first and the highlighted button is Cancel. `osctl launch` still starts immediately. If a save slot is selected, that slot is the one loaded. PS, PCE CD, Sega CD, Saturn, 3DO, PCFX, NeoCD, and NDS mark this row when a BIOS file is missing. The game still starts. `osctl bios` lists the same check. |
| 核心 | Left/right picks a core for this game only. Stored in `game-cores.txt`, which `play.sh` reads. `osctl overrides` lists those lines. A core must be a plain name. A path containing `..` is left out. It does not start the game. `osctl patches` lists a same-name `.ips` or `.bps` beside the ROM. The patch is not read and not applied. `osctl cheats` lists a same-name `.cht`. The cheat file is not read and cheats are not enabled. |
| CPU | Not a row on this page. `osctl gov set "<rom path>" 0|1|2` stores power-save, balanced, or performance in `game-gov.txt`. `play.sh` applies it on the next launch when the kernel exports a governor. `osctl gov clear` removes it. |
| Video thread | Not a row on this page. `osctl vthread set "<rom path>" 0|1` stores RetroArch `video_threaded` off or on in `game-thread.txt`. `play.sh` passes it on the next launch. `osctl vthread clear` removes it. This does not draw a battery or clock over the game. |
| Integer scale | Not a row on this page. `osctl iscale set "<rom path>" 0|1` stores RetroArch `video_scale_integer` off or on in `game-scale.txt`. `play.sh` passes it on the next launch. `osctl iscale clear` removes it. `GET /api/iscale?rom=` reads the same file. This does not draw a battery or clock over the game. |
| Mute | Not a row on this page. `osctl amute set "<rom path>" 0|1` stores RetroArch `audio_mute` in `game-mute.txt`. 0 is sound on, 1 is muted. `play.sh` passes it on the next launch. `GET /api/amute?rom=` reads the same file. This does not draw over the game. |
| Smooth | Not a row on this page. `osctl vsmooth set "<rom path>" 0|1` stores RetroArch `video_smooth` in `game-smooth.txt`. 0 is sharp pixels, 1 is bilinear. `play.sh` passes it on the next launch. `GET /api/vsmooth?rom=` reads the same file. This does not draw over the game. |
| Rewind | Not a row on this page. `osctl rewind set "<rom path>" 0|1` stores RetroArch `rewind_enable` in `game-rewind.txt`. 0 is off, 1 is on. `play.sh` passes it on the next launch. `GET /api/rewind?rom=` reads the same file. This does not draw over the game. |
| Fast-forward | Not a row on this page. `osctl ffwd set "<rom path>" 0|2|3|4|5` stores RetroArch `fastforward_ratio` in `game-ffwd.txt`. 0 is unlimited, 2–5 is that many times, and 1 is rejected. The cap applies when fast-forward is held. The game does not start already sped up. `play.sh` passes it on the next launch. `GET /api/ffwd?rom=` reads the same file. This does not draw over the game. |
| Volume offset | Not a row on this page. `osctl gvol set "<rom path>" <-12..12>` stores RetroArch `audio_volume` in `game-vol.txt`, in dB. 0 is stored. `play.sh` passes it on the next launch. `GET /api/gvol?rom=` reads the same file. This does not change the launcher volume and does not draw over the game. |
| Aspect | Not a row on this page. `osctl aspect set "<rom path>" 0|1|5|22` stores RetroArch `aspect_ratio_index` in `game-aspect.txt`. 0 is 4:3, 1 is 16:9, 5 is 1:1, and 22 is the core's own ratio. `play.sh` passes it on the next launch. `GET /api/aspect?rom=` reads the same file. This does not change integer scaling and does not draw over the game. |
| Rotation | Not a row on this page. `osctl rotate set "<rom path>" 0|1|2|3` stores RetroArch `video_rotation` in `game-rotate.txt`. 0 is none, 1 is 90 degrees clockwise, 2 is 180, and 3 is 270. `play.sh` passes it on the next launch. `GET /api/rotate?rom=` reads the same file. This does not change aspect ratio and does not draw over the game. |
| Run-ahead | Not a row on this page. `osctl ahead set "<rom path>" 0|1|2|3|4` stores RetroArch run-ahead in `game-ahead.txt`. 0 is off, and 1–4 is that many frames. `play.sh` passes it on the next launch and does not enable a second core instance. `GET /api/ahead?rom=` reads the same file. This does not draw over the game. |
| Frame delay | Not a row on this page. `osctl fdelay set "<rom path>" 0..8` stores RetroArch `video_frame_delay` in `game-delay.txt`, in milliseconds. 0 is stored. `play.sh` passes it on the next launch and does not change run-ahead. `GET /api/fdelay?rom=` reads the same file. This does not draw over the game. |
| Auto save | The global toggles stay in Settings. One ROM can override them: `osctl asave set "<rom path>" 0|1|2|3` stores the choice in `game-asave.txt`. 0 is both off, 1 is save on exit, 2 is load on start, and 3 is both. No row leaves the global settings. This does not delete saves. `GET /api/asave?rom=` reads the same file. |
| Overscan | Not a row on this page. `osctl crop set "<rom path>" 0|1` stores RetroArch `video_crop_overscan` in `game-crop.txt`. 0 keeps the full frame, 1 crops the edges. `play.sh` passes it on the next launch and does not change aspect ratio. `GET /api/crop?rom=` reads the same file. This does not draw over the game. |
| Audio latency | Not a row on this page. `osctl latency set "<rom path>" 32|64|96|128` stores RetroArch `audio_latency` in `game-latency.txt`, in milliseconds. `play.sh` passes it on the next launch and does not change volume or mute. `GET /api/latency?rom=` reads the same file. This does not draw over the game. |
| Vertical sync | Not a row on this page. `osctl vsync set "<rom path>" 0|1` stores RetroArch `video_vsync` in `game-vsync.txt`. 0 is off, 1 is on. `play.sh` passes it on the next launch and does not change overscan or audio latency. `GET /api/vsync?rom=` reads the same file. This does not draw over the game. |
| Audio sync | Not a row on this page. `osctl audsync set "<rom path>" 0|1` stores RetroArch `audio_sync` in `game-audsync.txt`. 0 is off, 1 is on. `play.sh` passes it on the next launch and does not change audio latency or vertical sync. `GET /api/audsync?rom=` reads the same file. This does not draw over the game. |
| Black frames | Not a row on this page. `osctl bfi set "<rom path>" 0|1` stores RetroArch `video_black_frame_insertion` in `game-bfi.txt`. 0 is off, 1 inserts a black frame between pictures. `play.sh` passes it on the next launch and does not change vertical sync or audio sync. `GET /api/bfi?rom=` reads the same file. This does not draw over the game. |
| Rewind step | Not a row on this page. `osctl rstep set "<rom path>" 1|2|4|6|8` stores RetroArch `rewind_granularity` in `game-rstep.txt`, in frames. `play.sh` passes it on the next launch and does not turn rewind on or off. `GET /api/rstep?rom=` reads the same file. This does not draw over the game. |
| Fast-forward skip | Not a row on this page. `osctl ffskip set "<rom path>" 0|1` stores RetroArch `fastforward_frameskip` in `game-ffskip.txt`. 0 keeps every frame, 1 skips frames while fast-forward is held. `play.sh` passes it on the next launch and does not change the fast-forward cap. `GET /api/ffskip?rom=` reads the same file. This does not draw over the game. |
| Hard sync | Not a row on this page. `osctl hsync set "<rom path>" 0|1|2|3` stores RetroArch hard sync in `game-hsync.txt`. 0 is off, and 1–3 is that many frames. `play.sh` passes it on the next launch and does not change vertical sync. `GET /api/hsync?rom=` reads the same file. This does not draw over the game. |
| Sample rate | Not a row on this page. `osctl arate set "<rom path>" 44100|48000` stores RetroArch `audio_out_rate` in `game-arate.txt`. `play.sh` passes it on the next launch and does not change latency, volume, mute, or audio sync. `GET /api/arate?rom=` reads the same file. This does not draw over the game. |
| Swapchain | Not a row on this page. `osctl chain set "<rom path>" 2|3` stores RetroArch `video_max_swapchain_images` in `game-chain.txt`. 2 is lower latency, 3 is smoother. `play.sh` passes it on the next launch and does not change vertical sync or hard sync. `GET /api/chain?rom=` reads the same file. This does not draw over the game. |
| Save-slot advance | Not a row on this page. `osctl sindex set "<rom path>" 0|1` stores RetroArch `savestate_auto_index` in `game-sindex.txt`. 0 stays on the current slot, 1 advances after each save. This does not change auto save or auto load and does not delete saves. `GET /api/sindex?rom=` reads the same file. |
| Timing skew | Not a row on this page. `osctl skew set "<rom path>" 0|2|5|10` stores RetroArch `audio_max_timing_skew` in `game-skew.txt`. 0 is 0.00, 2 is 0.02, 5 is 0.05, and 10 is 0.10. This does not change latency, sample rate, or audio sync. `GET /api/skew?rom=` reads the same file. |
| SRAM interval | Not a row on this page. `osctl sram set "<rom path>" 0|10|30|60|300` stores RetroArch `autosave_interval` in `game-sram.txt`, in seconds. 0 is stored and disables the timer. This does not change save states and does not delete saves. `GET /api/sram?rom=` reads the same file. |
| Swap interval | Not a row on this page. `osctl vswap set "<rom path>" 1|2|3|4` stores RetroArch `video_swap_interval` in `game-vswap.txt`. 1 swaps every refresh. This does not change vertical sync, hard sync, or the swapchain image count. `GET /api/vswap?rom=` reads the same file. |
| Input poll | Not a row on this page. `osctl ipoll set "<rom path>" 0|1|2` stores RetroArch `input_poll_type_behavior` in `game-ipoll.txt`. 0 is early, 1 is normal, and 2 is late. This does not change frame delay, run-ahead, or hard sync. `GET /api/ipoll?rom=` reads the same file. |
| Rewind buffer | Not a row on this page. `osctl rbuf set "<rom path>" 10|20|50|100` stores RetroArch `rewind_buffer_size` in `game-rbuf.txt`, in megabytes. This does not turn rewind on or off and does not change the rewind step. `GET /api/rbuf?rom=` reads the same file. |
| Resampler | Not a row on this page. `osctl resamp set "<rom path>" 0|1` stores RetroArch `audio_resampler` in `game-resamp.txt`. 0 is sinc and 1 is nearest. This does not change latency, sample rate, audio sync, volume, or mute. `GET /api/resamp?rom=` reads the same file. |
| Max frame latency | Not a row on this page. `osctl mlat set "<rom path>" 1|2|3` stores RetroArch `video_max_frame_latency` in `game-mlat.txt`. 1 is the shortest queue. This does not change vertical sync, hard sync, swap interval, swapchain image count, or frame delay. `GET /api/mlat?rom=` reads the same file. |
| Turbo period | Not a row on this page. `osctl tper set "<rom path>" 2|4|6|8|10` stores RetroArch `input_turbo_period` in `game-tper.txt`, in frames. This does not change turbo mode and does not bind a turbo button. `GET /api/tper?rom=` reads the same file. |
| Rate control | Not a row on this page. `osctl rctl set "<rom path>" 0|1` stores RetroArch `audio_rate_control` in `game-rctl.txt`. 0 is off and 1 is on. This does not change audio sync, latency, sample rate, resampler, timing skew, volume, or mute. `GET /api/rctl?rom=` reads the same file. |
| Automatic frame delay | Not a row on this page. `osctl fdauto set "<rom path>" 0|1` stores RetroArch `video_frame_delay_auto` in `game-fdauto.txt`. 0 is off and 1 is on. This does not change the manual frame delay, max frame latency, run-ahead, or hard sync. `GET /api/fdauto?rom=` reads the same file. |
| Turbo mode | Not a row on this page. `osctl tmode set "<rom path>" 0|1|2` stores RetroArch `input_turbo_mode` in `game-tmode.txt`. 0 is classic hold, 1 is single button, and 2 is toggle. This does not change the turbo period and does not bind a turbo button. `GET /api/tmode?rom=` reads the same file. |
| 存档 | Save slots (`.stateN`), with time and thumbnail when RetroArch wrote one. `osctl saves "<rom path>"` and `GET /api/saves?stem=` list the same slots. Slot 0 is `.state`, slot 10 is the auto save. The page does not download the file. |
| 合集 | Add or remove this ROM from your collections. |
| 收藏 | Favourite. The row shows a star. Settings can filter the list to favourites. |
| 隐藏 | Takes this ROM off the home list, Recent, and collections. The file stays. Apps → 已隐藏 puts it back. The folder browser can still open it. `osctl hide` is the same list. |

**Y** on this page opens game details: description, developer, and a local
screenshot when a `gamelist.xml`, a sidecar `.txt`, or a picture under
`media/screenshots` / `Imgs` exists. **L** there plays a video preview
(`<video>` URL or `media/videos/<name>.mp4`) through mpv or ffplay, if one of
those players is installed.

## Search

**Y** opens an on-screen keyboard. Matching uses the title, pinyin initials,
full pinyin, and a built-in English alias table (`魂斗罗` also matches
`contra`). Results update as you type. **A** on a result starts it. **B**
returns to the list. A hidden game is left out, the same as the game list.
If **只显示收藏** is on, search returns favourites only. The folder browser
can still open a hidden file.

## Empty library

If no `Roms/` folder is mounted, the home screen says so and lists the paths
it looked in. A missing library does not crash the launcher. Create
`Roms/<SYSTEM>/` and restart the launcher (`osctl frontend restart`) or reboot.
