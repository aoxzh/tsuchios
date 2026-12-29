# Hotkeys

Input handling is split into two clean layers: while you are in the menus, the launcher owns the gamepad; once a game starts, RetroArch takes over, while the background power daemon quietly listens for the power button and `MENU` combos without interfering with gameplay.

## Launcher controls

### Game list

| Button | Action |
|---|---|
| Up / Down | Move one row |
| Left / Right | Jump one page |
| L1 / R1 | Previous / next section (Recent, collections, systems) |
| L2 / R2 | Previous / next letter (`osctl ui letter M` jumps directly; see [Home and games](tour/home.md)) |
| A | Play |
| B | Open Apps grid |
| X | Game options |
| Y | Search |
| SELECT | Pick a random game from the current list |
| START or MENU | Settings |

### General navigation

On sub-pages, **A** confirms, **B** goes back, **Up/Down** moves between rows, and **Left/Right** adjusts values (cores, save slots, toggles, and sliders).

### Power & volume buttons

| Action | Behavior |
|---|---|
| Short press Power | Follows **Settings → Power → Short press**: sleep (default), power menu, or disabled. |
| Long press Power (~1 s) | Opens the power menu. If a game is running, the daemon saves and exits cleanly first. |
| Volume +/- | Adjusts system volume with a live on-screen indicator, both in menus and in games. |

When the screen is dimmed/blanked, the first button press wakes the display without triggering an action. For ~1.5 seconds after waking, the power button is ignored so the wake press cannot accidentally put the device back to sleep.

## In-game hotkeys

Hold **MENU** together with another button. Defaults match the Anbernic stock layout and can be customized under **Settings → Controls → Hotkeys** (changes apply the next time you launch a game):

| Combo | Action |
|---|---|
| MENU | Open RetroArch's native menu |
| MENU + START | Quit game |
| MENU + R1 | Save state |
| MENU + L1 | Load state |
| MENU + R2 | Fast-forward |
| MENU + Y | Toggle FPS counter |
| MENU + L2 | Take screenshot |
| MENU + SELECT | Open TsuchiOS Quick Menu (auto-saves, captures a preview, and opens the pause menu) |

Note that `MENU + L2` only takes screenshots inside games; on the game list, `L2` jumps by letter without conflict.

Inside games, **Volume +/-** adjusts audio and **MENU + Volume +/-** adjusts screen brightness via the power daemon (shown using RetroArch's `SHOW_MSG` OSD).

Standalone ports (`.sh` launchers under `Roms/PORTS`, including PortMaster) do not use RetroArch's command socket: short-pressing Power still suspends the device, long-pressing Power sends `SIGTERM` to the port's process group, and `SELECT + START` is PortMaster's standard exit combo.

## Remapping buttons

Use **Settings → Controls → Button map** to rebind any of the ten physical buttons (`A`, `B`, `X`, `Y`, `L1`, `R1`, `L2`, `R2`, `SELECT`, `START`). Remappings apply to both the launcher and RetroArch; press **Y** on that page to reset to defaults.

For quick Nintendo/Xbox-style flips, use **Swap A/B** or **Swap X/Y** directly under **Settings → Controls**.

For remote scripting, `osctl ui key` accepts: `up down left right a b x y l r l2 r2 start select mode volup voldown esc`.
