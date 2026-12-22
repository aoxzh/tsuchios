# Settings

**START** opens settings from the game list. It is one scrolling list. Headers
are not selectable. Left and right change the selected row. **A** opens a
sub-page when the row ends in ›. **B** goes back.

Values that the power daemon and the shell scripts also need live in
`/data/tsuchi/system.conf` (`key=value`). The launcher's own preferences
(theme index, sort, language, contrast) live in `settings.bin` next to it.
Both survive an update. An agent uses `osctl settings` and `tsuchi --set`,
not the files.

After a change, the launcher signals the power daemon (SIGHUP) so sleep timers
and the LED update immediately.

## 外观 Appearance

| Row | What it does |
|---|---|
| 主题 | Pick a colour theme. Swatches show the next few themes. |
| 主题管理 | [Theme manager](themes.md): import a folder or zip, download from a URL you configured. |
| 图标 | Classic, Material, Phosphor, or Lucide. |
| 排序 | 名称 (A–Z / pinyin), 最近玩, 玩得最久. Letter jump groups the name sort. |
| 显示文件名 | Off shows the cleaned title. On shows the file stem in the list and in name order. `osctl settings set show_file 0|1`. Search still uses the cleaned title. |
| 启动前确认 | Off starts immediately. On asks first from the list, search, folder browser, and game options. The highlighted button is Cancel. `osctl settings set confirm_launch 1`. `osctl launch` still starts immediately. |
| 语言 | 中文 or English. |
| 只显示收藏 | Hide everything that is not a favourite. |
| 开机动画 | The 1.5 second boot animation. Off skips it. |
| 电量百分比 | Show or hide the percent next to the battery icon. |
| 低电量变色 | Launcher status bar only. The icon turns red at or below this percent. Off is 永不. Default is 15. `osctl settings set low_bat 10`. Above 50 acts as 50. This does not draw over a game. |

## 游戏 Games

| Row | What it does |
|---|---|
| 自动存档 | Ask RetroArch to write an auto save state on exit. |
| 启动续玩 | Load that auto state the next time the game starts. |
| 开机进入上次游戏 | Off by default, so boot still lands in the launcher. On, the first launcher start after a reboot opens the last played ROM. A hidden ROM, or one no longer on the card, is skipped. Leaving the game returns to the launcher; it does not start again until the next reboot. `osctl settings set boot_last 1`. `GET /api/status` reports `boot_last`. |
| 扫描子目录 | Also index ROMs two folders deeper. Off by default. Applies on the next launch. |
| 在线刮削 | Open the scraper. It does nothing until you write `scraper.conf`. |
| 存档共享 | [Save sharing](saves.md). |

## 显示与声音 Display and sound

| Row | What it does |
|---|---|
| 亮度 | Backlight. Also on the System page, and MENU+volume in a game. |
| 音量 | ALSA `digital volume`. The volume keys do the same. |
| 界面音效 | Launcher clicks only. On plays nav, confirm, back, and error. Off is quiet. `osctl settings set ui_sound 0|1`. Game audio stays as it is. |
| 色温 | Warm/cool, the same sysfs path muOS uses on this SoC. |
| 灯光 | Off, follow the theme accent, or one of six colours. |
| 灯光亮度 | How strong that LED is. |

The LED protocol is the one muOS uses on the RG CubeXX. It has not been
re-checked on every panel.

## 无障碍 Accessibility

| Row | What it does |
|---|---|
| 减少动画 | No page fades, no toast slide. |
| 高对比度 | Black background, white text, yellow accent. |
| 大字模式 | All text at 115%. The layout does not reflow. |

## 电源 Power

Sleep timing, what a short power press does, and the CPU governor. The
[Power](power.md) page is the behaviour. The rows are the timers:

- 自动熄屏 — blank the screen after 1–30 minutes, or never.
- 自动休眠 — sleep after 3–60 minutes, or never.
- 休眠方式 — how deep that sleep is.
- 休眠后自动关机 — power off 1–48 hours after sleep, using the RTC alarm, or never.
- 电源键短按 — sleep, open the power menu, or do nothing.
- 性能模式 — power save, balanced, or performance.

## 控制 Controls

| Row | What it does |
|---|---|
| A/B 键对调 | Swap A and B in the launcher and in games. |
| X/Y 键对调 | Swap X and Y the same way. |
| 按键映射 | Any of the ten buttons. **Y** on that page restores the stock map. |
| 游戏热键 | The seven MENU chords. Defaults are the stock table. See [Hotkeys](../hotkeys.md). |
| 震动反馈 | Rumble when sleeping and when the power menu opens. |

## 系统 System

| Row | What it does |
|---|---|
| 时区 | One of 22 common zones. `osctl zones` and `GET /api/zones` list them in the same order. They do not change the zone. |
| 12 小时制 | Launcher clock only. Off is 24-hour. On shows AM/PM in the status bar, on the system page, and in `GET /api/status` as `clock`. `osctl settings set hour12 0|1`. This does not draw a clock over a game. |
| 日期与时间 | Set the clock by hand. Doing so turns network time off until you sync again from the System page. |
| HDMI 输出 | Experimental. Plugging the Mini-HDMI switches to 720p and letterboxes the UI. Not validated on hardware. `osctl geometry 1280 720` only computes that centred 720 square (x=280). It does not switch the output. |
| USB 功能 | ADB or charge-only. |
| U 盘模式 | Reboot once with the card exported as USB storage. |
| 恢复出厂设置 | Clears settings, Wi-Fi, the button map, scraper config, save-share addresses, and every per-game `game-*.txt` file, including the core override. Also removes `/data/os/ssh.off` and `adb.off`. Keeps games, saves, favourites, collections, the hidden list, and play history. |
| 回到原厂启动器 | Only if the stock `dmenu.bin` is installed. A normal TsuchiOS image does not have it, and the row stays hidden. |
| 重启设备 | Confirm, then reboot. |
| 关机 | Confirm, then power off. |

Factory reset, reboot, power off, USB disk mode, and the stock-launcher switch
all stop on a confirm page. **A** on the highlighted side runs it. **B** cancels.
