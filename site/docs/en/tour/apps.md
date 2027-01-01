# Apps

Press **B** from the game list to open the Apps grid: twelve quick-access tiles above an **AI control** banner that opens the on-device [Agent control](agent.md) guide.

| Tile | Opens |
|---|---|
| **Games** | [Home game list](home.md) |
| **Recent** | Game switcher (four recent games per page; **A** resumes auto-save, **X** starts fresh) |
| **Search** | Global game search |
| **Favorite** | Toggles the Favorites-only filter on the game list |
| **Systems** | Full 6-column console grid (**A** jumps to that system) |
| **Save state** | [LAN save sharing](saves.md) |
| **Screenshot** | Captures the current screen to the card |
| **Info** | Details page for the currently selected game |
| **Apps** | Scrolling utilities & installed apps list (below) |
| **Settings** | [Settings](settings.md) |
| **System** | [System & network](network.md) (Wi-Fi, Bluetooth, brightness, volume, clock, storage, About, SSH, reboot, power off) |
| **Power** | [Power menu](power.md) |

From this grid, **Y** jumps to Search, **START** opens Settings, **B** returns to the game list, and pressing **Down** from the bottom row highlights the **AI control** banner.

## Built-in tools & installed apps

Selecting the **Apps** tile opens a scrolling list containing built-in utilities first, followed by any detected stock apps and custom user apps:

| Entry | What it does |
|---|---|
| **SSH service** | [SSH page](network.md): enable/disable SSH and update the root password. |
| **AI control** | On-device quick reference for `osctl` and MCP. |
| **Online scraper** | Fetches cover art and metadata for the selected game (requires `scraper.conf`). |
| **Reader** | Lightweight plain-text (`.txt`) bookshelf and reader. |
| **Save sharing** | [LAN save sharing](saves.md) web server on `:8787`. |
| **Game switcher** | Visual card switcher for recently played games. |
| **Setup wizard** | First-run walkthrough for language, Wi-Fi, clock, and library setup. |
| **Screenshots** | Browse captured screenshots newest-first (**A** view, **X** take another; never deletes files). Same directory as `osctl shots`. |
| **Emulator cores** | Counts installed libretro cores on TF1 (read-only; does not download cores). |
| **Maintenance** | Safe maintenance tasks with live progress output: config check, clear scan/theme caches, free space report, clear play history (with confirmation), back up settings & SSH keys to TF2 (`Backup/`), and rescan library. Never deletes ROMs or saves; add `--saves` with `osctl backup --saves` to include saves. CLI equivalent: `osctl task list` / `osctl task run <id>`. |
| **Web status** | Toggles the passwordless [LAN status dashboard](web.md) on `:8765`, including a read-only `/library` browser. |
| **Folder** | [Folder browser](browse.md) for navigating `Roms/` directly by directory. |
| **PortMaster** | [Runtime check](portmaster.md) for bash, Python, and SDL2 (inspection only). |
| **Firmware check** | Reports missing BIOS files for PS, PCE CD, Sega CD, Saturn, 3DO, PCFX, NeoCD, and NDS (also accessible with **Y** on the About page; read-only and never blocks game launches). |
| **Recently added** | Lists ROMs by file modification time, newest first (**A** launches; same order as `osctl added`). |
| **Hidden** | Lists games hidden from the library (**A** restores the selected entry; never deletes files). Matches `osctl hide list`. |
| **Library check** | Three tabs switched with **L/R**: **Same name** (`osctl dupes`), **Missing files** (`osctl missing` for broken `.m3u`/`.cue`/`.gdi` references), and **Stale entries** (`osctl stale` for history/favorites/hidden/collection rows pointing to removed ROMs; press **A** to clear a single stale entry). Never deletes ROM files. |
| **Save states** | Preview, launch, delete, or restore RetroArch slots for the selected game. Same list as `osctl saves`. Delete asks first and never removes SRAM. |
| **Multi-disc playlists** | Finds Disc 1 / Disc 2 sets that have no `.m3u` yet. **A** writes the playlist. Disc files are not deleted. CLI: `osctl playlist` / `osctl playlist make`. |
| **Random pick** | **L/R** switches All / Unplayed / Least played. **X** rerolls, **A** launches. |
| **Restart frontend** | Restarts the launcher cleanly. |

Stock apps (RetroArch, PPSSPP, Drastic, OpenBOR, media players, file manager, etc.) only appear when their binaries actually exist under `/mnt/system/stock` or `/mnt/vendor`.

To add your own standalone apps or scripts, place a folder containing `launch.sh` in any of these paths:

- `/mnt/system/apps`
- `/mnt/sdcard/apps`
- `/mnt/sdcard/Roms/APPS`
- `/mnt/system/Roms/APPS`
- `/mnt/sdcard/APPS`

`osctl apps` lists all discovered entries, and `osctl ui open "<name>"` launches one remotely.
