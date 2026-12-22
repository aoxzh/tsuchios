# Tour map

Every launcher page. **Open** is the button path. **Agent** is the name
`osctl ui screen` accepts. A dash means the page is only reached from another
page, because it needs a game, a password, or a confirmation.

| Page | Open | Agent |
|---|---|---|
| [Home / games](home.md) | Boot, or Apps → 游戏 | `home` |
| [Apps grid](apps.md) | B on the game list | `apps` |
| Systems grid | Apps → 机种 | `systems` |
| [Settings](settings.md) | START | `settings` |
| [System](network.md) | Apps → 系统 | `system` |
| Wi-Fi | System → 网络 | `net` |
| Bluetooth | System → 蓝牙 | `bt` |
| SSH | System → SSH, or Apps → SSH 服务 | `ssh` |
| About | System → 关于, or System → 存储 | `info` or `about` |
| Search | Y on the game list | `search` |
| [Theme manager](themes.md) | Settings → 主题管理 | `themes` |
| Scraper | Settings → 在线刮削, or Apps → 在线刮削 | `scrape` |
| [Save sharing](saves.md) | Settings → 存档共享 | `saveshare` |
| Key remap | Settings → 按键映射 | `keymap` |
| Game hotkeys | Settings → 游戏热键 | `hotkeys` |
| Date and time | Settings → 日期与时间 | `time` |
| [Power menu](power.md) | Hold the power button, or Apps → 电源 | `power` |
| Game options | X on a game | `gameopts` |
| Collection picker | Game options → 合集 | `collpick` |
| Game details | Y on game options, or Apps → 详情 | `gameinfo` |
| [Quick menu](ingame.md) | MENU+SELECT in a game | `quickmenu` |
| Game switcher | Apps → 最近 | `switcher` |
| [AI guide](agent.md) | Apps → the AI banner, or Apps list → AI 控制 | `ai` |
| Setup guide | Apps list → 设置向导 | `setup` |
| Installed apps | The scrolling app list under Apps | `installed` |
| Maintenance | Apps list → 维护 | `tasks` |
| [Web status](web.md) | Apps list → 网页状态, or `osctl web on` | — |
| [Folder browser](browse.md) | Apps list → 目录 | `browse` |
| [PortMaster check](portmaster.md) | Apps list → PortMaster | `pmcheck` |
| Firmware check | Apps list → 固件检查, or **Y** on About | `bios` |
| Newly added | Apps list → 最近加入 | `added` |
| Screenshots | Apps list → 截图 | `shots` |
| Hidden games | Apps list → 已隐藏 | `hidden` |
| Library check | Apps list → 游戏库检查 | `library` |
| Store | Remote only; the theme manager replaced the old store page | `store` |
| Confirm | Reboot, power off, factory reset, USB disk, stock launcher | — |
| Password keyboard | Wi-Fi password, SSH password, new collection name | — |
| Bookshelf | Apps list → 阅读 | — |
| Reader | Open a TXT from the shelf | — |

Pages the agent can open are the same list `osctl help` prints under
`ui screen`. Adding a page in the launcher means adding it there too; the
repository hygiene test checks they match.

## How an agent jumps

```sh
osctl ui screen settings
osctl ui state          # page, selection, game, letter, volume, battery
osctl ui key down a
osctl shot              # screenshot path
```

`osctl ui key` returns only after the launcher has handled the key.
