# Home and games

This is the first screen you see after boot: a horizontal section rail across the top, the game list on the left, and cover art plus metadata for the highlighted game on the right.

```text
┌────────────────────────────────────────────┐
│  Clock                             Battery │
│  [Recent] [Collections] [FC] [GBA] [PS]... │
│  ┌──────────────────┐  ┌─────────────────┐ │
│  │  1942            │  │                 │ │
│  │  Mario           │  │     Cover       │ │
│  │ > Contra         │  │                 │ │
│  │                  │  │ FC · C · 12/80  │ │
│  └──────────────────┘  └─────────────────┘ │
│ [A] Play  [Y] Search  [L/R] Sections ...   │
└────────────────────────────────────────────┘
```

Between the system name and item counter sits the current game's A–Z letter group (exposed as `"letter"` in `osctl ui state`). Chinese titles are grouped by pinyin (`马里奥` → **M**, `魂斗罗` → **H**), following the displayed title rather than English aliases. Games without local artwork (`covers.pack` or `Imgs/<name>.png`) show a clean empty preview area; run `osctl sidecar` to list ROMs missing sidecar `Imgs/<name>.png` covers.

## Section rail

Press **L1** / **R1** to cycle through sections in order:

1. **Recent** (appears once you have played at least one game, newest first).
2. **Custom collections** (up to 8).
3. **Systems** — one badge per console folder containing ROMs.

*Recent* tracks play history rather than file timestamps. To view newly copied ROMs by file modification time, open **Apps → Recently added** or run `osctl added`.

## Controls

| Button | Action |
|---|---|
| Up / Down | Move one game (hold to repeat) |
| Left / Right | Jump one page (10 rows) |
| **L2 / R2** | Jump to previous / next letter group (hold to repeat) |
| A | Launch game |
| X | Open [Game options](#options) (core, save slot, collections, favorite, hide) |
| Y | Search (title, pinyin initials, full pinyin, English aliases) |
| B | Open [Apps](apps.md) |
| SELECT | Jump to a random game in the current list |
| START | Open [Settings](settings.md) |

### Letter jumping

When sorted by name (**Settings → Appearance → Sort → Name**), games are grouped as:

- **A–Z** (case-insensitive; region tags like `(USA)` and `[!]` are ignored when cleaning titles).
- **Chinese titles** grouped by pinyin initial (`马里奥` → **M**, `超级马里奥` → **C**).
- **#** for titles starting with digits or symbols (such as `1942`), placed after **Z**.

If **Show file name** (`osctl settings set show_file 1`) is enabled, display and sorting follow the raw filename stem while search still matches cleaned titles.

You can also jump straight to a letter remotely via `osctl ui letter M` (or `#`), which switches back to the game list if needed without launching a game:

```sh
osctl ui key r2
osctl ui letter M
osctl ui state
```

## Game options {#options}

Press **X** on any game to open its options page:

| Option | Behavior |
|---|---|
| **Start game** | Launches the game (or asks first if **Confirm launch** is enabled; `osctl launch` always starts immediately). If a save slot is selected below, it resumes from that slot. Systems that require BIOS files (PS, PCE CD, Sega CD, Saturn, 3DO, PCFX, NeoCD, NDS) highlight this row in red when a BIOS is missing, though launching is never blocked (`osctl bios` checks the same files). |
| **Core** | Press Left/Right to override the libretro core for this game (`game-cores.txt`, read by `play.sh` and `osctl overrides`). Sidecar patches (`.ips`/`.bps`) and cheat files (`.cht`) can be inspected via `osctl patches` and `osctl cheats`. |
| **Save state** | Left/Right cycles `.stateN` slots with thumbnail and timestamp previews (`0` = `.state`, `10` = auto-save). **A** opens the save-state manager: preview, launch, delete, or restore a slot onto slot 0. Also inspectable via `osctl saves "<rom>"` and `GET /api/saves?stem=`. Delete or copy with `osctl saves delete` / `osctl saves copy`. |
| **Collections** | Add or remove the game from your custom collections. |
| **Favorite** | Star the game so it appears when **Favorites only** is turned on. |
| **Hide** | Removes the game from the game list, Recent, collections, and search without deleting the ROM file. Restore hidden titles anytime under **Apps → Hidden** (`osctl hide`). |

Press **Y** on Game options to open **Game details** (description, developer, release date, screenshots from `gamelist.xml`, sidecar `.txt`, or `media/screenshots`/`Imgs`). From Game details, press **L** to play a video preview (`<video>` or `media/videos/<name>.mp4`, requires `mpv` or `ffplay`).

### Per-game RetroArch overrides (`osctl`)

For fine-tuning individual games without cluttering the handheld UI, TsuchiOS supports per-game overrides managed via `osctl <cmd> set "<rom>" <value>` / `osctl <cmd> clear "<rom>"`. Each setting is stored in its own `game-*.txt` file under `/data/tsuchi/`, passed to RetroArch by `play.sh` on the next launch, and exposed read-only at `GET /api/<cmd>?rom=`:

| Command | Setting & values | RetroArch key / file |
|---|---|---|
| `gov` | CPU governor: `0` powersave, `1` balanced, `2` performance | kernel governor (`game-gov.txt`) |
| `vthread` | Threaded video: `0` off, `1` on | `video_threaded` (`game-thread.txt`) |
| `iscale` | Integer scaling: `0` off, `1` on | `video_scale_integer` (`game-scale.txt`) |
| `vsmooth` | Bilinear filtering: `0` sharp pixels, `1` smooth | `video_smooth` (`game-smooth.txt`) |
| `aspect` | Aspect ratio: `0` 4:3, `1` 16:9, `5` 1:1, `22` core provided | `aspect_ratio_index` (`game-aspect.txt`) |
| `rotate` | Rotation: `0` 0°, `1` 90° CW, `2` 180°, `3` 270° | `video_rotation` (`game-rotate.txt`) |
| `crop` | Crop overscan: `0` full frame, `1` crop | `video_crop_overscan` (`game-crop.txt`) |
| `vsync` | Vertical sync: `0` off, `1` on | `video_vsync` (`game-vsync.txt`) |
| `hsync` | Hard GPU sync: `0` off, `1–3` frames | hard sync (`game-hsync.txt`) |
| `bfi` | Black frame insertion: `0` off, `1` on | `video_black_frame_insertion` (`game-bfi.txt`) |
| `chain` | Swapchain images: `2` lower latency, `3` smoother | `video_max_swapchain_images` (`game-chain.txt`) |
| `vswap` | Swap interval: `1–4` refreshes per frame | `video_swap_interval` (`game-vswap.txt`) |
| `mlat` | Max frame latency: `1–3` | `video_max_frame_latency` (`game-mlat.txt`) |
| `ahead` | Run-ahead frames: `0` off, `1–4` frames (single instance) | run-ahead (`game-ahead.txt`) |
| `fdelay` | Manual frame delay: `0–8` ms | `video_frame_delay` (`game-delay.txt`) |
| `fdauto` | Auto frame delay: `0` off, `1` on | `video_frame_delay_auto` (`game-fdauto.txt`) |
| `ipoll` | Input poll timing: `0` early, `1` normal, `2` late | `input_poll_type_behavior` (`game-ipoll.txt`) |
| `tper` | Turbo period: `2\|4\|6\|8\|10` frames | `input_turbo_period` (`game-tper.txt`) |
| `tmode` | Turbo mode: `0` hold, `1` single-button, `2` toggle | `input_turbo_mode` (`game-tmode.txt`) |
| `amute` | Audio mute: `0` unmuted, `1` muted | `audio_mute` (`game-mute.txt`) |
| `gvol` | Audio gain offset: `-12..12` dB | `audio_volume` (`game-vol.txt`) |
| `latency` | Audio latency: `32\|64\|96\|128` ms | `audio_latency` (`game-latency.txt`) |
| `audsync` | Audio sync: `0` off, `1` on | `audio_sync` (`game-audsync.txt`) |
| `arate` | Output sample rate: `44100\|48000` Hz | `audio_out_rate` (`game-arate.txt`) |
| `resamp` | Audio resampler: `0` sinc, `1` nearest | `audio_resampler` (`game-resamp.txt`) |
| `skew` | Max timing skew: `0\|2\|5\|10` (0.00–0.10) | `audio_max_timing_skew` (`game-skew.txt`) |
| `rctl` | Dynamic rate control: `0` off, `1` on | `audio_rate_control` (`game-rctl.txt`) |
| `rewind` | Rewind: `0` off, `1` on | `rewind_enable` (`game-rewind.txt`) |
| `rstep` | Rewind granularity: `1\|2\|4\|6\|8` frames | `rewind_granularity` (`game-rstep.txt`) |
| `rbuf` | Rewind buffer size: `10\|20\|50\|100` MB | `rewind_buffer_size` (`game-rbuf.txt`) |
| `ffwd` | Fast-forward speed cap: `0` unlimited, `2–5`× | `fastforward_ratio` (`game-ffwd.txt`) |
| `ffskip` | Fast-forward frameskip: `0` off, `1` on | `fastforward_frameskip` (`game-ffskip.txt`) |
| `asave` | Per-game auto-save: `0` off, `1` save on exit, `2` load on start, `3` both | auto-save (`game-asave.txt`) |
| `sindex` | Auto-increment save slot: `0` off, `1` on | `savestate_auto_index` (`game-sindex.txt`) |
| `sram` | Periodic SRAM flush: `0\|10\|30\|60\|300` s | `autosave_interval` (`game-sram.txt`) |

## Search

Press **Y** to bring up the on-screen keyboard. Results update live as you type and match titles, pinyin initials, full pinyin, and built-in English aliases. Hidden games are excluded automatically, and when **Favorites only** is active, search filters to starred games as well.

## Empty library state

If no `Roms/` folders are found yet, the home screen explains where TsuchiOS looked instead of crashing. Once you populate `Roms/<SYSTEM>/`, reboot or run `osctl frontend restart` to pick up your games.
