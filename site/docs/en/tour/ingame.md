# In-game

RetroArch draws with GL and owns the screen. The launcher cannot paint a
menu on top of a running game: the next frame would cover it. TsuchiOS does
what a pause menu has to do without a compositor.

## While the game is running

A transparent HUD image (`tsuchi/ra/tsuchi-hud.png`) is composited by
RetroArch itself when that system has no bezel. It shows the name and the
two chords worth remembering. It does not show a live battery or a clock.
Those need a compositor, which this launcher does not have.

Turn the HUD off for one system by setting that system's overlay to `off`
or `none` in `System/shaders.conf`, or start the game with `TSUCHI_HUD=0`.

Volume and brightness changes show up immediately as RetroArch's own
`SHOW_MSG` line. MENU alone still opens RetroArch's menu.

## MENU + SELECT

This is the TsuchiOS quick menu.

1. The power daemon tells RetroArch to save state.
2. It takes a screenshot.
3. It quits the game.
4. The launcher opens **快捷菜单**.

The menu:

| Row | Action |
|---|---|
| 继续游戏 | Resume. If an auto save exists, it loads that. Otherwise the game starts from the beginning. |
| 读取状态 | Load the slot shown. Left/right change the slot. |
| 保存到槽位 | Copy the newest state into the slot you picked. |
| 游戏详情 | The same details page as **Y** on game options. |
| 退出到菜单 | Back to the game list, without relaunching. |

`osctl game save|load|shot|menu|pause|fast|reset|exit` talks to the same
RetroArch command port while the game is still running. `exit` saves first.
`osctl ui screen quickmenu` opens the pause menu when the launcher is up.

## Shaders and cores

Each system has a default shader and bezel in `shaders.conf`. Per-game core
overrides are the **核心** row in game options. Cheats, soft patches, netplay,
and achievements stay in RetroArch's own menu. They work when that menu can
reach them. They are not reimplemented in the launcher.

## Ports

A game that is a shell script (PortMaster and anything else under `Roms/PORTS`)
is not RetroArch. MENU+SELECT does not open this pause menu for it. Quit with
the port's own chord (PortMaster uses SELECT+START). See the
[roadmap](../roadmap.md) for what is still unproven on hardware.
