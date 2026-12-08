# Hotkeys

Two layers. The launcher sees the pad when you are in the menus. Inside a
game, RetroArch sees it, and the power daemon watches the power button and
MENU combinations without taking the pad away from the game.

## Launcher

### Game list

| Button | Action |
|---|---|
| Up / Down | Move one row |
| Left / Right | Move one page |
| L1 / R1 | Previous / next section (Recent, collections, systems) |
| L2 / R2 | Previous / next letter. `osctl ui letter M` jumps to one letter. See [Home and games](tour/home.md). |
| A | Play |
| B | Apps |
| X | Game options |
| Y | Search |
| SELECT | Random game in the current list |
| START or MENU | Settings |

### In most other pages

**B** goes back. **A** confirms. Up/down move the row. Left/right change a
value when the row has one (a core, a save slot, a slider).

### Power button

| Gesture | Action |
|---|---|
| Short press | Whatever **Settings → 电源键短按** says: sleep, the power menu, or nothing. Default is sleep. |
| Long press (about one second) | Power menu. In a game, the daemon saves and quits first, then the menu opens. |

The first button after the screen blanks only wakes the screen. It is not
treated as a press. For about 1.5 seconds after wake, the power button is
ignored so the wake press does not immediately sleep again.

Volume keys adjust the volume and show a toast, including on the game list.

## In a game

Hold **MENU**, then the other button. Defaults match the stock hotkey table.
Change them in **Settings → 游戏热键**. The new mapping is written into
RetroArch's override and applies the next time a game starts.

| Default | Action |
|---|---|
| MENU | RetroArch's own menu |
| MENU + START | Quit the game |
| MENU + R1 | Save state |
| MENU + L1 | Load state |
| MENU + R2 | Fast forward |
| MENU + Y | FPS |
| MENU + L2 | Screenshot |
| MENU + SELECT | TsuchiOS quick menu: save, screenshot, quit, then the launcher's pause menu |

MENU+L2 is a screenshot **in a game**. L2 **on the game list** is the letter
jump. They do not overlap.

Volume in a game is the volume keys. Brightness is MENU + volume, handled by
the power daemon, and RetroArch shows it with `SHOW_MSG`.

Ports (a `.sh` under `Roms/PORTS`) do not speak RetroArch's command port.
Short-press power still sleeps. Long-press power sends SIGTERM to the port's
process group. SELECT+START is PortMaster's own quit chord.

## Remapping

**Settings → 按键映射** rebinds the ten physical buttons (A B X Y L1 R1 L2 R2
SELECT START). The launcher and RetroArch both follow it. **Y** on that page
restores the defaults.

**Settings → A/B 键对调** and **X/Y 键对调** are the short version of the same
idea.

`osctl ui key` names: `up down left right a b x y l r l2 r2 start select mode volup voldown esc`.
