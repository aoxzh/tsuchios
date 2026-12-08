# 游戏中

RetroArch 用 GL 画，屏幕归它。启动器不能在正在跑的游戏上再画一层菜单：下一帧会盖住。没有合成器时，暂停菜单只能这样做。

## 游戏还在跑的时候

某个机种没有遮罩时，RetroArch 会自己叠一张透明 HUD（`tsuchi/ra/tsuchi-hud.png`）。它显示名字和两个值得记住的组合键。它不显示实时电量和时钟。那需要合成器，这个启动器没有。

想关掉某一机种的 HUD：在 `System/shaders.conf` 里把该机种的 overlay 写成 `off` 或 `none`，或启动时加上 `TSUCHI_HUD=0`。

音量和亮度的变化会马上变成 RetroArch 自己的 `SHOW_MSG`。单按 MENU 仍然是 RetroArch 的菜单。

## MENU + SELECT

这是 TsuchiOS 的快捷菜单。

1. 电源守护进程让 RetroArch 存档。
2. 截一张图。
3. 退出游戏。
4. 启动器打开 **快捷菜单**。

菜单：

| 行 | 作用 |
|---|---|
| 继续游戏 | 继续。有自动存档就读它，否则从头开始。 |
| 读取状态 | 读取显示的那个槽。左右换槽。 |
| 保存到槽位 | 把最新的存档复制到你选的槽。 |
| 游戏详情 | 和游戏选项里按 Y 是同一页。 |
| 退出到菜单 | 回到游戏列表，不再启动游戏。 |

游戏还在跑时，`osctl game save|load|shot|menu|pause|fast|reset|exit` 走同一个 RetroArch 命令端口。`exit` 会先存档。启动器在前台时，`osctl ui screen quickmenu` 打开这个暂停菜单。

## 滤镜和核心

每个机种的默认滤镜和遮罩在 `shaders.conf`。单游戏核心在游戏选项的 **核心** 一行。金手指、软补丁、联机和成就仍在 RetroArch 自己的菜单里。那个菜单够得到，它们就能用。启动器没有再做一套。

## 端口

脚本游戏（PortMaster，以及 `Roms/PORTS` 下的其他 `.sh`）不是 RetroArch。MENU+SELECT 不会给它们打开这个暂停菜单。用端口自己的退出组合（PortMaster 是 SELECT+START）。实机上还没证实的部分见[路线图](../roadmap.md)。
