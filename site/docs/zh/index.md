# TsuchiOS

TsuchiOS 是一套专为全志 H700 掌机打造的轻量级 Linux 系统，已在 **RG CubeXX**（720×720）上完成实机验证。开机约两秒直达游戏列表，没有 Android、没有桌面环境，也不需要登录账号。

它的设计同时照顾到两种使用方式：

- **日常手持游玩**：流畅的游戏列表、封面展示、自定义合集、多套主题、Wi-Fi 联网、待机唤醒以及游戏内快捷菜单。
- **AI Agent 远程操控**：设备自带完整说明书，并通过 SSH / ADB 提供 `osctl` 控制面。连上后运行 `osctl doctor` 即可自检；手柄按键能做的操作，都可以用 `osctl ui key` 远程执行。

作者 [@aoxzh](https://x.com/aoxzh)，当前版本：**0.5.9** · [5 分钟快速上手](quickstart.md)。

## 下载

前往 [GitHub Releases](https://github.com/aoxzh/tsuchios/releases/latest) 获取最新版：

| 文件 | 说明 |
|---|---|
| `tsuchios-rgcubexx-<version>.img.zip` | 完整系统镜像，首次刷机写入 TF1 系统卡。 |
| `tsuchios-rgcubexx-<version>.bosupd` | A/B 升级包，放到游戏卡根目录后重启即可更新。 |
| `tsuchios-rgcubexx-<version>-pack.zip` | 仅包含启动器和资源包，适合不重刷系统直接更新前端。 |

每次发布都会附带 `SHA256SUMS.txt`，建议刷卡前核对校验值。

发布镜像**不包含** RetroArch、模拟核心、ROM 或原厂固件，需要的话请参考[安装与更新](install.md)里的运行时提取步骤。

## 快速导航

1. [安装与更新](install.md) — 首次刷卡，以及后续无损升级方法。
2. [界面导览](tour/index.md) — 逐一了解启动器里的各个页面。
3. [导览地图](tour/map.md) — 全页面索引及对应的按键 / `osctl` 入口。
4. [热键](hotkeys.md) — 启动器内与游戏内的按键对照表。
5. [Agent 控制](tour/agent.md) — SSH / MCP 接入指南与标准操作闭环。

## 与 MustardOS 的设计取舍

MustardOS（muOS）是 H700 平台上功能非常完整的参考标杆，但 TsuchiOS 并不是它的复刻，而是刻意保留了几项不同的重心：

- **两秒级冷启动 + A/B 槽位回滚**，让系统升级更稳妥。
- **原生的中文与拼音检索体验**，拼音搜索和按拼音首字母跳转都是一等公民。
- **单一静态 C 启动器**，直接写 framebuffer，不依赖 SDL 或桌面合成器。
- **独立于前端的远程控制面**，即使启动器异常退出，依然可以通过 `osctl` 排查和恢复。

想了解目前与 muOS 相比还缺少哪些功能，可以查看[路线图](roadmap.md)。
