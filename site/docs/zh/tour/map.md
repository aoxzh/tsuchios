# 导览地图

启动器的每个页面。**打开**是按键路径。**Agent** 是 `osctl ui screen` 认识的名字。横线表示这个页面只能从别的页面进来，因为它需要一款游戏、一个密码，或一次确认。

| 页面 | 打开 | Agent |
|---|---|---|
| [游戏列表](home.md) | 开机，或 应用 → 游戏 | `home` |
| [应用网格](apps.md) | 游戏列表按 B | `apps` |
| 机种网格 | 应用 → 机种 | `systems` |
| [设置](settings.md) | START | `settings` |
| [系统](network.md) | 应用 → 系统 | `system` |
| Wi-Fi | 系统 → 网络 | `net` |
| 蓝牙 | 系统 → 蓝牙 | `bt` |
| SSH | 系统 → SSH，或应用列表里的 SSH 服务 | `ssh` |
| 关于 | 系统 → 关于，或 系统 → 存储 | `info` 或 `about` |
| 搜索 | 游戏列表按 Y | `search` |
| [主题管理](themes.md) | 设置 → 主题管理 | `themes` |
| 在线刮削 | 设置 → 在线刮削，或应用列表 | `scrape` |
| [存档共享](saves.md) | 设置 → 存档共享 | `saveshare` |
| 按键映射 | 设置 → 按键映射 | `keymap` |
| 游戏热键 | 设置 → 游戏热键 | `hotkeys` |
| 日期与时间 | 设置 → 日期与时间 | `time` |
| [电源菜单](power.md) | 长按电源键，或 应用 → 电源 | `power` |
| 游戏选项 | 游戏上按 X | `gameopts` |
| 合集选择 | 游戏选项 → 合集 | `collpick` |
| 游戏详情 | 游戏选项上按 Y，或 应用 → 详情 | `gameinfo` |
| [快捷菜单](ingame.md) | 游戏中 MENU+SELECT | `quickmenu` |
| 游戏切换 | 应用 → 最近 | `switcher` |
| [AI 说明](agent.md) | 应用页底部的 AI 条，或应用列表 → AI 控制 | `ai` |
| 设置向导 | 应用列表 → 设置向导 | `setup` |
| 已安装应用 | 应用网格里的「应用」 | `installed` |
| 维护 | 应用列表 → 维护 | `tasks` |
| [局域网状态](web.md) | 应用列表 → 网页状态，或 `osctl web on` | — |
| [文件夹](browse.md) | 应用列表 → 目录 | `browse` |
| [PortMaster 检查](portmaster.md) | 应用列表 → PortMaster | `pmcheck` |
| 固件检查 | 应用列表 → 固件检查，或关于页按 **Y** | `bios` |
| 最近加入 | 应用列表 → 最近加入 | `added` |
| 截图册 | 应用列表 → 截图 | `shots` |
| 已隐藏 | 应用列表 → 已隐藏 | `hidden` |
| 游戏库检查 | 应用列表 → 游戏库检查 | `library` |
| 商店 | 只给远程打开；日常用主题管理 | `store` |
| 确认 | 重启、关机、恢复出厂、U 盘模式、回原厂启动器 | — |
| 密码键盘 | Wi-Fi 密码、SSH 密码、新合集的名字 | — |
| 书架 | 应用列表 → 阅读 | — |
| 阅读器 | 从书架打开一个 TXT | — |

Agent 能打开的页面和 `osctl help` 里 `ui screen` 那一行是同一份名单。仓库的卫生检查会比对它们。

## Agent 怎么跳

```sh
osctl ui screen settings
osctl ui state          # 页面、选中项、游戏、字母、音量、电量
osctl ui key down a
osctl shot              # 截图路径
```

`osctl ui key` 要等启动器处理完这个键才返回。
