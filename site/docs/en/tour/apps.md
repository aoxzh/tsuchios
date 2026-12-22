# Apps

**B** on the game list opens the app grid. Twelve tiles, then an **AI 控制**
banner. The banner is the door to the [agent guide](agent.md) on the device
itself.

| Tile | Opens |
|---|---|
| 游戏 | [Home](home.md) |
| 最近 | Game switcher: four recent games per page. **A** continues the auto save, **X** starts fresh. |
| 搜索 | Search |
| 收藏 | Favourites-only filter on the game list |
| 机种 | All systems, six columns. **A** selects one and returns home. |
| 存档 | [Save sharing](saves.md) |
| 截图 | Saves the current frame to the card |
| 详情 | Game details for the selected game |
| 应用 | The scrolling app list (below) |
| 设置 | [Settings](settings.md) |
| 系统 | [System](network.md): network, Bluetooth, brightness, volume, clock, storage, about, SSH, reboot, power off |
| 电源 | [Power menu](power.md) |

**Y** on this grid opens search. **START** opens settings. **B** returns to
the game list. The d-pad moves. Down from the bottom row lands on the AI banner.

## The app list

**应用** is a second page: built-in tools, then stock apps when their binaries
exist under `/mnt/system/stock` or `/mnt/vendor`, then any folder you added
with a `launch.sh`.

Built-ins:

| Entry | What it does |
|---|---|
| SSH 服务 | [SSH page](network.md): on/off, change password |
| AI 控制 | The on-device agent introduction |
| 在线刮削 | Optional metadata scrape for the current game. Needs `scraper.conf`. |
| 阅读 | TXT bookshelf |
| 存档共享 | [Save sharing](saves.md) |
| 游戏切换 | The recent-game switcher |
| 设置向导 | Language, network, time, library |
| 截图 | Saved pictures, newest first. **A** opens one. **X** captures the current frame. Nothing is deleted. The apps-grid tile still saves a picture immediately. `osctl shots` and `osctl ui screen shots` use the same folder. |
| 模拟器核心 | Counts libretro cores on TF1. It does not download any. |
| 维护 | Check the config directory, clear the ROM scan cache, clear the theme-catalog cache, report free space, clear play history after a confirm step, back up settings onto the games card, or clear the scan cache and restart the launcher. Each run lists its steps under **进度**. It does not delete ROMs or saves. Backup writes every regular file under `/data/tsuchi` (settings, Wi-Fi, collections, the button map) plus SSH keys, and skips logs and caches. It does not include saves; `osctl backup --saves` does. `osctl task list` / `osctl task run <id>` (`check`, `clear-scan`, `clear-catalog`, `space`, `clear-history`, `backup`, `rescan`). |
| 网页状态 | Toggle the [LAN status page](web.md) on port 8765. No password. `/library` lists ROM folders, read-only. |
| 目录 | [Folder browser](browse.md) under `Roms/`. |
| PortMaster | [Runtime check](portmaster.md) for bash, Python, and SDL2. It does not install or start a port. |
| 固件检查 | Which of PS, PCE CD, Sega CD, Saturn, 3DO, PCFX, NeoCD, and NDS are missing a BIOS file. The About page opens the same list with **Y**. It does not download a BIOS and it does not block launch. `osctl bios` and `osctl ui screen bios` read the same report. |
| 最近加入 | ROMs by file modification time, newest first. This is not the play-history list. **A** starts one. It does not delete a file. `osctl added` and `osctl ui screen added` read the same order. |
| 已隐藏 | ROMs taken off the game list. **A** puts the selected one back. A missing file can still be removed from this list. Nothing is deleted. `osctl ui screen hidden` opens the same page. `osctl hide list` prints the paths. |
| 游戏库检查 | Three lists, switched with **L/R**. 同名 is `osctl dupes`: ROMs whose folded titles match. 缺文件 is `osctl missing`: a `.m3u`, `.cue`, or `.gdi` names a file that is not in the same folder. 失效记录 is `osctl stale`: history, favourites, the hidden list, or a collection still names a ROM that is gone. A missing favourite stays in `fav.txt` across a launcher restart, so this list can still show it. **A** on a stale row drops that list entry only. Putting the ROM back restores the star. No ROM file is deleted. `osctl ui screen library` opens the same page. |
| 重启前端 | Restarts the launcher (`exit` so init brings it back) |

Stock entries (RetroArch, PPSSPP, Drastic, OpenBOR, music, video, ebook, PDF,
file manager, wiliwili) appear only when the file is on the card. An icon
for an app you cannot start is worse than no icon.

Drop a folder with `launch.sh` in any of:

- `/mnt/system/apps`
- `/mnt/sdcard/apps`
- `/mnt/sdcard/Roms/APPS`
- `/mnt/system/Roms/APPS`
- `/mnt/sdcard/APPS`

`osctl apps` prints the same folders. `osctl ui open "<name>"` runs one.
