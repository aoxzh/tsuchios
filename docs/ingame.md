# 游戏内快捷菜单（Pickles 式暂停菜单）

> **实时叠加层**：单按 `MENU` 是 RetroArch 原生菜单，真正覆盖在运行中的游戏上；
> 本文件的 `MENU + SELECT` 是「存档 + 截图 + 退出 → 启动器暂停菜单」。
> 另外，`play.sh` 在没有机种遮罩时会加载一个透明的 TsuchiOS HUD
> （`tsuchi/ra/tsuchi-hud.png`），由 RetroArch 每帧合成在游戏画面上；它只显示
> 品牌和两个热键提示，电池/时间这类动态信息仍需要合成器。

H700 上 RetroArch 用 GL/DRM 独占屏幕，启动器不能在它上面画一层 UI（没有合成器，
硬画 framebuffer 会被下一帧覆盖）。所以这里的做法和 muOS Pickles 一样是
**暂停 → 存状态 → 退出 → 启动器自己的菜单 → 重新进入并读档**。

## 实时 HUD 叠加层

`play.sh` 在某个机种没有配置遮罩时，会自动启用：

```
tsuchi/ra/tsuchi-hud.png    720×720 透明 PNG，顶部一条 HUD
```

RetroArch 把它合成在游戏画面上，属于真正的实时叠加层；它不依赖启动器，也不会
打断游戏。想关闭时二选一：

- 在 `System/shaders.conf` 里把该机种的 overlay 写成 `off` 或 `none`；
- 启动游戏时设置环境变量 `TSUCHI_HUD=0`。

电池、时间、温度这类动态信息不能靠静态 PNG 实现，但已通过 RetroArch 的 `SHOW_MSG` 实时 OSD 通道实现：

- **音量 / 亮度**：游戏内按 `VOL+/-` 或 `MENU + VOL+/-` 时实时弹出百分比；
- **时钟 / 电量 / 温度速查**：游戏内按 **`MENU + X`**，立即弹出当前时间（遵循 12/24 小时制）、电量百分比/充电状态与 SoC 温度；
- **低电量提醒与临界自动存档**：游戏中每 30 秒检查一次电量，低于设定阈值（默认 15%）时弹出 OSD 提醒并震动；降至 5% 及以下时立即提醒并向 RetroArch 发送 `SAVE_STATE` + `SAVE_FILES` 防止断电丢档；
- **休眠前安全自动存档**：启用自动存档时，游戏中按电源键休眠或翻盖休眠前也会先触发 `SAVE_STATE` + `SAVE_FILES`，再暂停并挂起。

## 触发

游戏中按 **MENU + SELECT**（物理 SELECT；按键映射改了也跟着变）：

1. 电源守护进程（`tsuchi --powerd`，一直在跑）向 RetroArch 发 `SAVE_STATE`；
2. 发 `SCREENSHOT`（RetroArch 自己保存暂停画面）；
3. 发 `QUIT`，游戏退出，启动器回到前台；
4. 启动器打开 **快捷菜单**（`osctl ui screen quickmenu` 也能直接看）。

单按 MENU 仍然是 RetroArch 菜单；MENU+START 仍然是退出游戏（设置 → 热键里可改）。

## 菜单

- **继续游戏**：把最新的即时存档复制成 `.state.auto`，写一次性 `entry-auto`，
  重新启动同一个 ROM，由 play.sh 读档接着玩。
- **读取状态**：←/→ 选槽 0–9，A 用 `entry-slot` 启动并读该槽。
- **保存到槽位**：把自动/最新状态复制到槽 0–9（`.stateN` + `.stateN.png`）。
- **游戏详情**：进入详情页（简介、截图、视频）。
- **退出到菜单**：回到游戏列表。

端口游戏（PortMaster）没有 RetroArch 命令口，MENU+SELECT 不会触发；用已有的
POWER 菜单退出。

## 从 SSH / AI 控制

游戏运行时也可以直接发命令（走同一个 UDP 命令口）：

```
osctl game status        # {"running":true,...}
osctl game save          # SAVE_STATE
osctl game load          # LOAD_STATE
osctl game shot          # SCREENSHOT
osctl game menu          # MENU_TOGGLE
osctl game pause         # PAUSE_TOGGLE
osctl game fast          # FAST_FORWARD_HOLD
osctl game reset         # RESET
osctl game exit          # 先 SAVE_STATE，再 QUIT
```

MCP 对应 `tsuchi_game`。启动器二进制本身也有 `--ra-cmd <action>`，便于脚本和
主机测试（`TSUCHI_RA_PORT` 可换端口）。

## 限制

- 不是真正的叠加层：菜单出现时游戏已经退出，音乐/画面中断（重新进入约几秒）。
- 依赖 RetroArch 的 `network_cmd_enable`（`retroarch-override.cfg` 已写）。
- 端口、原生 NDS/PSP 启动器没有统一命令口，只能退出。
- 暂停截图由 RetroArch 保存，路径取决于它的 `screenshot_directory`。

## 测试

- `tools/tests/test-quickmenu.sh` 主机编译 `src/quickmenu.c`：
  UDP 监听收到 `SAVE_STATE/LOAD_STATE/SCREENSHOT/MENU_TOGGLE/PAUSE_TOGGLE/
  FAST_FORWARD_HOLD/RESET/QUIT`，会话文件解析，最新槽选择，`.state.auto`
  提升，存档复制；
- qemu 用同一脚本打开快捷菜单，断言
  `quickmenu: open game=0 slot=2 rows=5 promote=2` 并生成 BMP；
- 截图：`work/quickmenu.png`。
