# H700 掌机系统横向对照（2026-11-24）

目标：找出同样跑在 Allwinner H700 上的其它系统，学它们「让用户更快进入游戏」的做法，
把适合 TsuchiOS 的部分落进代码。H700 机型包括 RG35XX Plus/2024/H/SP、RG28XX、RG34XX、
RG40XX H/V、RGCubeXX。

## 对照对象

| 系统 | 底子 / 前端 | 为什么看它 |
|---|---|---|
| 原厂 Anbernic | 自家 dmenu + 32 位 RetroArch | 我们保留了它的 RetroArch 运行时和热键；原厂菜单本身不可扩展 |
| muOS (MustardOS) | 自研 mux* 前端 + Pickles 播放器 | 设置最全、Pickles 有游戏内前端、主题/PortMaster；我们已对齐大部分设置 |
| Knulli | Batocera 分支 + EmulationStation / SimpleMenu | 抓取元数据、视频预览、合集、成就、联机、Quick Resume |
| NextUI / MinUI | 极简前端 + minarch | 启动快、Game Switcher、按住电源快存、A 新开 / X 带存档开 |
| GarlicOS | 原厂 H700 的自制固件 | 最早把「自动存档 + 开机续玩」做成默认体验 |
| ROCKNIX | mainline Linux + Panfrost + Sway + EmulationStation | 官方支持全部 H700；Fake Suspend（待机但保持服务）值得对照 |
| Batocera | 桌面级模拟器系统 | 抓取、主题、成就；对 H700 来说太重，Knulli 是它的轻量分支 |

## 它们做得好的地方

1. **自动存档 / 开机续玩**（GarlicOS、MinUI、NextUI、Knulli 都有）
   - GarlicOS：关机/退出写自动存档，开机直接回到上次的游戏；睡眠唤醒也恢复。
   - MinUI：按住 POWER 生成 Quicksave，下次开机继续；在菜单里按 X 带存档启动，
     按 A 从头开始。
   - NextUI：Game Switcher 把最近游戏连存档预览一起列出来。
   - Knulli：Quick Resume 是明确卖点，并在关机前先保存再断电。
   - 结论：这是「方便进入游戏」最关键的一项，TsuchiOS 之前只有手动槽位。
2. **Game Switcher / 最近游戏**
   - NextUI/Onion 风格：最近游戏 + 存档缩略图，直接切换。
   - 我们的「最近」rail 已有，但之前没有自动存档作为落点。
3. **抓取元数据与媒体**
   - Knulli 内置 ScreenScraper / TheGamesDB / ArcadeDB，抓封面、简介、发行日期、视频。
   - 我们已有 6246 张 `covers.pack`，但没有简介/视频/评分；需要联网和账号，暂不做。
4. **首次上手**
   - MinUI：卡里放好 Roms/BIOS 就能开机玩，前端极简。
   - Knulli：EmulationStation 首次启动会走语言/手柄/网络。
   - 我们之前第一次开机直接落在应用页，没有引导。
5. **合集 / 收藏 / 多碟**
   - Knulli、muOS、NextUI 都有命名合集；我们本轮补齐了合集，多碟 m3u 之前已有。
6. **主题与生态**
   - muOS/Knulli 有主题下载、PortMaster；我们有主题文件（颜色/背景/图标/字体/音效）
     和 PortMaster，但没有在线主题商店。
7. **成就 / 联机**
   - Knulli 直接暴露 RetroAchievements 和 Netplay；我们的 RetroArch 也支持，
     但前端没有入口（属于「进游戏后用 RetroArch 菜单」）。
8. **Fake Suspend（ROCKNIX）**
   - ROCKNIX 在 H700 上用「假挂起」：屏幕/游戏停、系统和服务保持，唤醒快。
   - TsuchiOS 的默认「保持联网」休眠（`sleep_mode=0`）是同一思路，而且 SSH/Wi-Fi
     不断；这条我们已经有，不需要改。

## 本轮落地

| 学到的点 | TsuchiOS 的实现 |
|---|---|
| 自动存档（GarlicOS/MinUI/Knulli） | `savestate_auto_save` 默认开；退出游戏写 `<rom>.state.auto` |
| 开机续玩（GarlicOS） | 设置 → 游戏 → **启动续玩**：RetroArch 启动时自动载入自动存档。另有 **开机进入上次游戏**（`boot_last`，默认关）：重新开机后启动器第一次起来打开上次的 ROM。退出游戏回到启动器，不会再自动打开 |
| 带存档启动 / 从头开始（MinUI X vs A） | 游戏选项的「存档」行列出 **自动存档** 与槽 0–9；选自动档按 A 即「继续上次」，不选则从头开始 |
| Game Switcher（NextUI/Onion） | **应用 → 游戏切换**：2×2 最近游戏 + 自动存档缩略图；A 继续、X 从头开始、L/R 翻页；`osctl ui screen switcher` 也能打开 |
| 存档缩略图（NextUI Game Switcher） | 自动存档也读 `.state.auto.png` 预览 |
| 首次上手引导（Knulli/MiniUI） | 全新卡首次开机进 **首次设置**：语言 / Wi-Fi / 时间 / 游戏库 / 完成；写 `.setup-done` 后不再出现 |
| 大字无障碍（muOS 的无障碍项） | 设置 → 无障碍 → **大字模式**：所有文字按 1.15 倍绘制，`fit_text`/省略号仍按新宽度算；偏好写 `system.conf` 的 `large_text`，下次开机保持 |
| 离线元数据（Knulli 抓取器的免联网替代） | **游戏详情**页（游戏选项按 Y / `osctl ui screen gameinfo`）读 `gamelist.xml`、`<rom>.txt` 和本地截图，显示类型/开发/发行/发售/评分/人数/简介；不联网、不替代 ScreenScraper |
| 在线刮削（可选） | 设置 → 在线刮削或游戏详情按 Y：配置 `scraper.conf` 的 JSON 接口（支持 ScreenScraper 形状），按名字/CRC 获取并缓存到 `gamelist.xml` + 本地截图；没有内置账号 |
| 视频预览（Knulli/Batocera 的刮削视频） | 游戏详情按 **L**：播放 `gamelist.xml` 的 `<video>` URL 或 `media/videos/<游戏名>.mp4`，调用 mpv/ffplay；没有播放器时明确提示。视频不自动下载 |
| 主题包管理（muOS/Knulli 主题生态） | 设置 → **主题管理**：列内置/本地主题、文件夹主题、本地 zip 包、`store.txt` 里的 URL；A 应用/导入/下载；配置 `theme-store.conf` 的 `catalog=` 后 Y 更新 JSON 在线目录，缓存后列出条目，A 下载并安装 |
| 先检查 BIOS（MinUI/Knulli 的 Add BIOS 步骤） | 游戏选项对 PS / PCE CD / Sega CD / Saturn / 3DO / PCFX / NDS / NeoCD 检查常用 BIOS 文件，缺了在「开始游戏」行标红，但不阻止启动 |
| 合集（muOS/Knulli/NextUI） | 已实现（rail + 游戏选项勾选） |
| 游戏内快捷菜单（Pickles 式暂停菜单） | 游戏中 **MENU + SELECT**：存档 + 截图 + 退出，启动器显示「继续游戏 / 读取状态 / 保存到槽位 / 游戏详情 / 退出到菜单」；继续时用 `entry-auto` 读最新存档。SSH 下 `osctl game save/load/shot/exit` 直接走 RetroArch 命令口 |
| 局域网存档共享（muOS 的 Syncthing 方向） | 设置 → **存档共享**：游戏机开 HTTP 8787，电脑**不用装软件**，浏览器打开就能①下载、②选文件上传；网页也显示待导入文件；「发送到游戏机」仍可推到另一台 TsuchiOS；只接受存档扩展名，同名自动去重；`osctl save ...`、MCP 也能用 |
| 一键给 AI 控制（我们自己的长项） | 首页 AI 向导 + `osctl`/MCP 23 项工具 |

## 已知差距（下一批）

- 元数据/视频抓取：在线刮削已做（需自己配置接口/账号）；视频只存 URL，播放依赖系统里的 mpv/ffplay，不会自动下载视频。
- 游戏内前端（Pickles 式）：已有暂停式快捷菜单（退出游戏后显示，继续时读档）；真正的**实时叠加层**仍需自写 libretro 宿主/合成器，工作量最大。
- Game Switcher 的「多游戏最近缩略图网格」：已做 2×2，但还没有每页更多数量；游戏详情已有视频预览（外部播放器）。
- 主题商店：已有可配置的 JSON 在线目录（Y 拉取、缓存、下载安装），但没有官方托管/搜索/评分，目录 URL 需要自己提供。
- 存档同步：已有手动局域网共享（HTTP 8787 / 发送到游戏机或电脑 / 电脑端脚本双向传 / 接收后导入），但没有 Syncthing 自动同步、账号或设备自动发现。
- 大字无障碍：115% 已做；还没有更大档位（需要重排布局）。

## 来源

- GarlicOS 使用体验与续玩：<https://retrohandheldguides.com/rg35xx-garlicos-install-guide/>、
  Black-Seraph 的 GarlicOS changelog（自动存档、关机前同步、睡眠恢复）：
  <https://www.patreon.com/blackseraph/posts/garlicos-for-76561333>
- MinUI 快存/续玩、X 带存档启动：<https://retrogamecorps.com/2024/12/09/my-simple-trimui-brick-setup/>
- NextUI（MinUI 分支）Game Switcher / 自动续玩 / 收藏合集：
  <https://github.com/LoveRetro/NextUI>、<https://www.joeysretrohandhelds.com/guides/nextui-setup-guide/>
- Knulli Quick Resume、抓取源、合集、成就/联机：
  <https://knulli.org/>、<https://knulli.org/play/quick-start/>、<https://knulli.org/play/scraping/>
- ROCKNIX H700（RG CubeXX 设备页、Fake Suspend、H700 安装说明）：
  <https://rocknix.org/devices/anbernic/rg-cubexx/>、
  <https://rocknix.org/configure/fake-suspend/>、
  <https://rocknix.org/configure/h700-installation/>
- muOS 设置/Pickles 对照见 [muos-gap.md](muos-gap.md) 与 [settings-parity.md](settings-parity.md)。
