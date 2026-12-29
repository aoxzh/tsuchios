# Settings

Press **START** from the game list to open Settings. Use **Up/Down** to move between rows, **L/R** to jump between sections, **Left/Right** to adjust values, **A** to open sub-pages marked with `›`, and **B** to go back.

Settings shared with the power daemon and shell scripts live in `/data/tsuchi/system.conf` (`key=value`), while launcher-specific preferences (theme index, sort order, language, contrast) are stored in `/data/tsuchi/settings.bin`. Both live in `/data` and survive OS updates. For automation, prefer `osctl settings` and `tsuchi --set` instead of editing files directly.

Whenever a setting changes, the launcher sends `SIGHUP` to the power daemon so sleep timers and RGB LED changes take effect immediately.

## Appearance

| Setting | Description |
|---|---|
| **Theme** | Switch between built-in and imported color themes (swatches preview neighboring themes). |
| **Theme manager** | Open [Theme manager](themes.md) to import local folders/zips or download from a custom catalog URL. |
| **Icons** | Choose between Classic, Material, Phosphor, and Lucide icon packs. |
| **Sort** | Sort games by Name (A–Z / pinyin), Recent, or Most played. |
| **Show file name** | Display raw ROM filenames instead of cleaned titles (also changes Name sort; search still matches cleaned titles). CLI: `osctl settings set show_file 0|1`. |
| **Confirm launch** | Ask before launching a game from the list, search, folder browser, or game options (Cancel is pre-selected; `osctl launch` bypasses the prompt). CLI: `osctl settings set confirm_launch 1`. |
| **Language** | Toggle between 中文 and English. |
| **Favorites only** | Show only starred games in the game list and search. |
| **Boot animation** | Play or skip the ~1.5-second startup animation. |
| **Battery percentage** | Show or hide the numeric percentage next to the status-bar battery icon. |
| **Low battery alert** | Turn the status-bar battery icon red at or below this threshold (default 15%, capped at 50%, or Never). Applies to the launcher only. CLI: `osctl settings set low_bat 10`. |

## Games

| Setting | Description |
|---|---|
| **Auto save** | Tell RetroArch to write an auto save state when exiting a game. |
| **Auto load** | Automatically resume from that auto save state next time you launch the game. |
| **Boot to last game** | Off by default. When enabled, the first launcher start after a reboot opens your last played ROM automatically (skipping hidden or missing files). Exiting returns to the launcher until the next reboot. CLI: `osctl settings set boot_last 1`. |
| **Scan subfolders** | Index ROMs up to two additional directory levels deep (takes effect on next launch). |
| **Online scraper** | Open the metadata scraper (stays offline until you configure `scraper.conf`). |
| **Save sharing** | Open [LAN save sharing](saves.md). |

## Display & sound

| Setting | Description |
|---|---|
| **Brightness** | Screen backlight level (also adjustable on the System page or via `MENU + Volume` in games). |
| **Volume** | ALSA `digital volume` (mirrors the physical volume buttons). |
| **UI sounds** | Enable or mute launcher navigation, confirm, back, and error clicks without affecting game audio. CLI: `osctl settings set ui_sound 0|1`. |
| **Color temp** | Warm/cool display tuning using the H700 sysfs path. |
| **LED** | Off, match theme accent, or choose from six fixed colors. |
| **LED brightness** | Adjust RGB LED intensity. |

## Accessibility

| Setting | Description |
|---|---|
| **Reduce motion** | Disables screen fade transitions and toast slide animations. |
| **High contrast** | Switches to a pure black background with crisp white text and high-visibility yellow accents. |
| **Large text** | Scales all launcher typography to 115% without reflowing the layout. |

## Power {#power}

Detailed sleep and wake behavior is covered on the [Power](power.md) page. Configurable timers and modes here include:

- **Screen off** — blank the backlight after 1–30 minutes, or Never.
- **Auto sleep** — suspend after 3–60 minutes, or Never.
- **Sleep mode** — choose suspend depth.
- **Sleep shutdown** — power off via RTC alarm after sleeping 1–48 hours, or Never.
- **Short press** — map short-pressing Power to Sleep, Power menu, or Disabled.
- **Performance** — CPU governor preset (Powersave, Balanced, Performance).

## Controls

| Setting | Description |
|---|---|
| **Swap A/B** | Swap A and B in both the launcher and RetroArch. |
| **Swap X/Y** | Swap X and Y in both the launcher and RetroArch. |
| **Button map** | Rebind any of the ten physical buttons (**Y** restores defaults). |
| **Hotkeys** | Customize the seven in-game `MENU` combos (see [Hotkeys](../hotkeys.md)). |
| **Rumble** | Haptic feedback when entering sleep or opening the power menu. |

## System

| Setting | Description |
|---|---|
| **Timezone** | Pick from 22 common timezones (listed in the same order by `osctl zones` and `GET /api/zones`). |
| **12-hour clock** | Toggle AM/PM format for the launcher status bar, System page, and `GET /api/status` (`clock`). CLI: `osctl settings set hour12 0|1`. |
| **Date & time** | Manually set the clock (turns off automatic NTP sync until re-synced from the System page). |
| **HDMI output** | Experimental 720p output with a centered 720×720 viewport (not yet validated on physical hardware; `osctl geometry 1280 720` computes the centered offset without switching output). |
| **USB mode** | Switch between ADB and charge-only. |
| **USB storage** | Reboot once to expose the SD card over USB mass storage. |
| **Factory reset** | Resets settings, Wi-Fi, button maps, scraper/save-share configs, per-game `game-*.txt` overrides, and SSH/ADB disable flags while keeping your ROMs, saves, favorites, collections, hidden list, and play history intact. |
| **Back to stock** | Shown only when the stock `dmenu.bin` is installed on the card. |
| **Restart** | Reboot after confirmation. |
| **Power off** | Shut down after confirmation. |

Destructive or power-changing actions (Factory reset, Restart, Power off, USB storage, and Back to stock) always show a confirmation dialog first (**A** confirms, **B** cancels).
