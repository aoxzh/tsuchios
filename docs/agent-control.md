# Agent 友好：第一天就能被 AI agent 控制

> 目标：拿到一台刷了这个系统的机器，**不装任何东西、不改任何配置**，
> 电脑上的 AI agent（Claude Code、Cursor、任何能跑 shell 的 agent）
> 就能连上、看清状态、操作、出问题时自己取证。

## 1. 原则

1. **控制面在系统里，不在卡上。** 操作命令 `osctl` 装在 rootfs（`/usr/bin/osctl`），
   启动器崩了、游戏卡坏了、系统卡没挂上，它都在。以前的 `tsuchi-ctl` 在卡上，
   正好在最需要它的时候不可用。
2. **自描述。** agent 登录后什么都不知道也能找到路：登录 banner（`/etc/motd`）
   一句话指向 `osctl`；`osctl help --json` 给出完整命令表；`osctl agents` 打印
   给 agent 看的操作手册（与仓库里的 skill 同一份内容）。
3. **机器可读。** 查询类命令输出 JSON，退出码固定：
   `0` 成功、`1` 失败、`2` 用法错、`3` 启动器没在跑（UI 类命令）。
4. **可审计。** 每条会改变状态的 `osctl` 命令写一行到 `/data/os/agent.log`
   （时间、命令、来源 IP）。出事后能回答「agent 到底做了什么」。
5. **先取证再动手。** `osctl doctor` 把开机轨迹、前端退出码、卡状态、最近错误
   汇总成一份 JSON。skill 里明确要求 agent 先跑它，不要靠反复重启试。

## 2. 三个入口（都是开箱即用）

| 入口 | 什么时候用 | 怎么连 |
|---|---|---|
| **USB ADB** | 没有网络、Wi-Fi 坏了、首次上手 | 开机前插好数据线，`adb shell osctl info` |
| **SSH** | 日常；agent 默认走这个 | `ssh root@tsuchi.local`（mDNS），密码默认 `root`；或放公钥免密 |
| **MCP** | Claude Desktop / Cursor 这类只认 MCP 的客户端 | `tools/tsuchi-mcp/tsuchi_mcp.py`，底层走 SSH 调 `osctl` |

- 主机名默认 `tsuchi` → `tsuchi.local`。多台同网时 mDNS 会自动变成 `tsuchi-2.local`；
  在系统卡 `baseos.conf` 里写 `hostname=` 可改。
- 公钥：把 `authorized_keys` 放到系统卡 `System/authorized_keys`，或运行
  `osctl ssh add-key "<公钥>"`；保存在 `/data/ssh/`，系统 A/B 更新后仍然有效。
- SSH 和 ADB 默认开。可以在启动器「系统 → SSH」里关，也可以运行 `osctl ssh off`。

> 取舍：默认开 SSH + 默认密码 `root`，意味着同一 Wi-Fi 下谁都能登录。
> 这是为了第一天就能被 agent 接管而有意做的选择；启动器的 SSH 页会显示
> 「默认密码未修改」提示，`osctl doctor` 也会报出来。公开场合用之前改密码或关 SSH。

## 3. `osctl` 命令表（第一版）

| 命令 | 作用 | 输出 |
|---|---|---|
| `osctl info` | 版本、机型、卡布局、电量、Wi-Fi/IP、运行时间、前端是否在跑 | JSON |
| `osctl doctor` | 健康检查 + 最近一次失败的证据 | JSON（`ok` + `problems[]`） |
| `osctl logs boot\|frontend\|agent [n]` | 开机轨迹 / 前端输出 / agent 审计 | 文本 |
| `osctl cards` | 两张卡的挂载、读写、容量 | JSON |
| `osctl ui state` | 启动器当前页面、选中项 | JSON（来自启动器） |
| `osctl ui key <键>` | 按键：up/down/left/right/a/b/x/y/l/r/start/select/mode… | JSON ack |
| `osctl ui screen <页>` | 跳页：home/apps/systems/net/bt/ssh/info/about/system/settings/search/ai/setup/switcher/gameinfo/gameopts/themes/scrape/quickmenu/saveshare/keymap/hotkeys/time/power/collpick/store | JSON ack |
| `osctl ui launch <关键字>` | 启动第一个匹配的游戏 | JSON ack |
| `osctl ui open <应用>` | 打开应用页里的应用 | JSON ack |
| `osctl ai` | 能力清单：SSH/MCP 地址、开放范围、全部命令（JSON） | JSON |
| `osctl update <url\|file> [--reboot]` | 把 `.bosupd` 放到游戏卡根目录；`--reboot` 立即应用 | JSON |
| `osctl settings [get [键]]` | 读 system.conf + 启动器 UI 值（主题/音量/亮度/语言/排序/对比度/动画） | JSON / 数值 |
| `osctl settings set <键> <值>` | 写设置；亮度用 0–100，大字 `large_text 0/1`，其它按 system.conf | JSON |
| `osctl collections list\|add\|toggle\|remove` | 管理合集（按 ROM 路径） | 文本 |
| `osctl power status\|sleep\|wake` | 待机（Wi-Fi/SSH 不断）与唤醒 | 文本 |
| `osctl game status\|save\|load\|shot\|menu\|pause\|fast\|reset\|exit` | 游戏运行中通过 RetroArch 命令口操作；exit 先存档再退出 | JSON / 文本 |
| `osctl save status\|on [port]\|off\|peer <host[:port]>\|pc <host[:port]>\|send <host[:port]> <文件>` | 局域网存档共享：HTTP 8787，只共享存档扩展名；peer=游戏机，pc=电脑接收端 | JSON / 文本 |
| `osctl apps` / `osctl cores` | 列应用目录 / 模拟器核心 | 文本 |
| `osctl shot [文件]` | 截屏。启动器在跑：BMP；否则直接抓 fb0 原始数据 | 文件路径 |
| `osctl games [关键字]` | 列出/搜索 ROM，含机种目录下两层子文件夹。跳过 APPS、Imgs、media、saves | 每行一个，`系统<TAB>路径` |
| `osctl activity` | 读 `playtime.txt`，玩得最久的在前。不改文件 | `秒<TAB>次数<TAB>路径` |
| `osctl themes` | 按启动器顺序列出主题（内置、txt、文件夹）。不改当前主题 | `序号<TAB>id<TAB>名字<TAB>英文<TAB>强调色` |
| `osctl fav` | 列出收藏的 ROM 路径（`fav.txt`）。不增删收藏 | 每行一个路径 |
| `osctl gov get\|set\|clear` | 单款游戏的 CPU 模式，0 省电、1 均衡、2 性能。存在 `game-gov.txt` | 数字或 none |
| `osctl vthread get\|set\|clear` | 单款游戏的 RetroArch `video_threaded`，0 关、1 开。存在 `game-thread.txt`。不是画面上的电量或时钟 | 数字或 none |
| `osctl iscale get\|set\|clear` | 单款游戏的整数缩放，0 拉伸、1 开 `video_scale_integer`。存在 `game-scale.txt`。不是画面上的电量或时钟 | 数字或 none |
| `osctl amute get\|set\|clear` | 单款游戏静音。0 有声，1 开 `audio_mute`。存在 `game-mute.txt`。不是画面上的叠加 | 数字或 none |
| `osctl vsmooth get\|set\|clear` | 单款游戏双线性过滤。0 锐利，1 开 `video_smooth`。存在 `game-smooth.txt`。不是画面上的叠加 | 数字或 none |
| `osctl rewind get\|set\|clear` | 单款游戏回溯。0 关，1 开 `rewind_enable`。存在 `game-rewind.txt`。不是画面上的叠加 | 数字或 none |
| `osctl ffwd get\|set\|clear` | 单款游戏快进上限。0 不限，2–5 是几倍。存在 `game-ffwd.txt`。按住快进时才用这个上限，开局不会自动加速。不是画面上的叠加 | 数字或 none |
| `osctl gvol get\|set\|clear` | 单款游戏音量偏移，单位分贝，-12 到 12。0 也会记下。存在 `game-vol.txt`。不改启动器音量，不是画面上的叠加 | 数字或 none |
| `osctl aspect get\|set\|clear` | 单款游戏画面比例。0 是 4:3，1 是 16:9，5 是 1:1，22 是核心自己的比例。存在 `game-aspect.txt`。不改整数缩放，不是画面上的叠加 | 数字或 none |
| `osctl rotate get\|set\|clear` | 单款游戏画面旋转。0 不转，1 是顺时针 90 度，2 是 180 度，3 是 270 度。存在 `game-rotate.txt`。不改画面比例，不是画面上的叠加 | 数字或 none |
| `osctl ahead get\|set\|clear` | 单款游戏提前运行。0 关闭，1–4 是提前几帧。存在 `game-ahead.txt`。不开启第二核心实例，不是画面上的叠加 | 数字或 none |
| `osctl fdelay get\|set\|clear` | 单款游戏帧延迟，0–8 毫秒。0 也会记下。存在 `game-delay.txt`。不改提前运行，不是画面上的叠加 | 数字或 none |
| `osctl asave get\|set\|clear` | 单款游戏自动存档和启动续玩。0 都关，1 只存，2 只读，3 都开。存在 `game-asave.txt`。盖过全局开关。不删存档 | 数字或 none |
| `osctl crop get\|set\|clear` | 单款游戏过扫描。0 保留整幅画面，1 裁掉边缘。存在 `game-crop.txt`。不改画面比例，不是画面上的叠加 | 数字或 none |
| `osctl latency get\|set\|clear` | 单款游戏音频延迟，32、64、96 或 128 毫秒。存在 `game-latency.txt`。不改音量和静音，不是画面上的叠加 | 数字或 none |
| `osctl vsync get\|set\|clear` | 单款游戏垂直同步。0 关，1 开。存在 `game-vsync.txt`。不改过扫描和音频延迟，不是画面上的叠加 | 数字或 none |
| `osctl audsync get\|set\|clear` | 单款游戏音频同步。0 关，1 开。存在 `game-audsync.txt`。不改音频延迟和垂直同步，不是画面上的叠加 | 数字或 none |
| `osctl bfi get\|set\|clear` | 单款游戏黑帧插入。0 关，1 在两帧之间插一帧黑。存在 `game-bfi.txt`。不改垂直同步和音频同步，不是画面上的叠加 | 数字或 none |
| `osctl rstep get\|set\|clear` | 单款游戏回溯步长，1、2、4、6 或 8 帧。存在 `game-rstep.txt`。不改回溯开关，不是画面上的叠加 | 数字或 none |
| `osctl ffskip get\|set\|clear` | 单款游戏快进跳帧。0 不跳，1 快进时跳帧。存在 `game-ffskip.txt`。不改快进倍数，不是画面上的叠加 | 数字或 none |
| `osctl hsync get\|set\|clear` | 单款游戏硬同步。0 关，1–3 是同步几帧。存在 `game-hsync.txt`。不改垂直同步，不是画面上的叠加 | 数字或 none |
| `osctl arate get\|set\|clear` | 单款游戏采样率，44100 或 48000。存在 `game-arate.txt`。不改延迟、音量、静音和音频同步，不是画面上的叠加 | 数字或 none |
| `osctl chain get\|set\|clear` | 单款游戏交换链张数，2 或 3。存在 `game-chain.txt`。不改垂直同步和硬同步，不是画面上的叠加 | 数字或 none |
| `osctl sindex get\|set\|clear` | 单款游戏存档槽递增。0 停在当前槽，1 每次存档后进下一槽。存在 `game-sindex.txt`。不改自动存档和启动续玩，不删存档 | 数字或 none |
| `osctl skew get\|set\|clear` | 单款游戏时序容差，百分数 0、2、5、10，对应 0.00、0.02、0.05、0.10。存在 `game-skew.txt`。不改延迟、采样率和音频同步 | 数字或 none |
| `osctl sram get\|set\|clear` | 单款游戏记忆体自动保存间隔，秒：0、10、30、60、300。0 也会记下。存在 `game-sram.txt`。不改即时存档，不删存档 | 数字或 none |
| `osctl vswap get\|set\|clear` | 单款游戏交换间隔，1、2、3、4。1 每次刷新换一帧。存在 `game-vswap.txt`。不改垂直同步、硬同步和交换链 | 数字或 none |
| `osctl ipoll get\|set\|clear` | 单款游戏输入轮询。0 提前，1 正常，2 延后。存在 `game-ipoll.txt`。不改帧延迟、提前运行和硬同步 | 数字或 none |
| `osctl rbuf get\|set\|clear` | 单款游戏回溯缓冲，兆字节：10、20、50、100。存在 `game-rbuf.txt`。不改回溯开关和步长 | 数字或 none |
| `osctl resamp get\|set\|clear` | 单款游戏重采样。0 是 sinc，1 是 nearest。存在 `game-resamp.txt`。不改延迟、采样率、音频同步、音量和静音 | 数字或 none |
| `osctl mlat get\|set\|clear` | 单款游戏最大帧延迟，1、2、3。1 队列最短。存在 `game-mlat.txt`。不改垂直同步、硬同步、交换间隔、交换链和帧延迟 | 数字或 none |
| `osctl tper get\|set\|clear` | 单款游戏连发间隔，帧：2、4、6、8、10。存在 `game-tper.txt`。不改连发模式，不绑定连发键 | 数字或 none |
| `osctl rctl get\|set\|clear` | 单款游戏动态码率。0 关，1 开。存在 `game-rctl.txt`。不改音频同步、延迟、采样率、重采样、时序容差、音量和静音 | 数字或 none |
| `osctl fdauto get\|set\|clear` | 单款游戏自动帧延迟。0 关，1 开。存在 `game-fdauto.txt`。不改手动帧延迟、最大帧延迟、提前运行和硬同步 | 数字或 none |
| `osctl tmode get\|set\|clear` | 单款游戏连发模式。0 按住，1 单键，2 切换。存在 `game-tmode.txt`。不改连发间隔，不绑定连发键 | 数字或 none |
| `osctl zones` | 设置页的 22 个时区。不改当前时区 | `序号<TAB>时区<TAB>中文<TAB>是否当前` |
| `osctl settings set hour12 0\|1` | 启动器时钟。0 是 24 小时，1 是 AM/PM。局域网状态页的 `clock` 用同一套。不在游戏画面上画时钟 | 数字 |
| `osctl settings set low_bat N` | 启动器电量图标变红的百分比。0 关掉，默认 15，高于 50 按 50。不在游戏画面上画 | 数字 |
| `osctl settings set ui_sound 0\|1` | 启动器按键音。1 开，0 安静。不改游戏声音 | 数字 |
| `osctl settings set show_file 0\|1` | 列表用文件名还是清洗后的标题。1 是文件名。搜索仍用清洗后的标题 | 数字 |
| `osctl settings set confirm_launch 0\|1` | 从界面启动前先问。1 先问，默认按钮是取消。`osctl launch` 直接启动 | 数字 |
| `osctl shots` | 启动器截图目录里的 png/jpg/bmp，新的在前。不返回图片内容 | `秒<TAB>文件名` |
| `osctl counts` | 每个机种文件夹里的 ROM 数量。同名目录加在一起。不启动 | `名字<TAB>数量` |
| `osctl bios` | 需要 BIOS 的机种。`ok` 或 `missing`，NDS 会带上缺的文件名。不下载，不阻止启动 | `机种<TAB>状态` |
| `osctl sidecar` | 旁边没有 `Imgs/<名字>.png` 的 ROM。不读 `covers.pack` | 路径 |
| `osctl added` | 按文件修改时间列出 ROM，新的在前。不是游玩记录。不删除 | `秒<TAB>路径` |
| `osctl overrides` | 单游戏核心。`核心<TAB>ROM`。名字不合法或路径含 `..` 的行丢掉。不启动 | 文本 |
| `osctl patches` | ROM 旁边同名的 `.ips` / `.bps`。不读内容，不应用，不启动 | `ips或bps<TAB>路径` |
| `osctl cheats` | ROM 旁边同名的 `.cht`。不读内容，不启用，不启动 | 路径 |
| `osctl tracks <列表>` | 播放列表里的每一项。1 表示同目录里有这个文件。不删除 | `1或0<TAB>名字` |
| `osctl hide list\|add\|remove` | 从游戏列表拿掉或放回一款 ROM。目录浏览仍可打开。存在 `hidden.txt` | 每行一个路径 |
| `osctl saves <rom>` | 列出这款的 RetroArch 存档槽。0 是 `.state`，10 是自动存档 | `槽<TAB>字节<TAB>有无缩略图` |
| `osctl dupes` | 列出折成同一个名字的 ROM（大小写、括号标记、拼音）。不删文件 | `名字<TAB>路径` |
| `osctl missing` | 播放列表点名、但同目录里没有的文件。不删文件 | `列表<TAB>文件名` |
| `osctl geometry [宽 高]` | 计算某种分辨率下界面居中方块。默认 1280 720。不切换 HDMI | JSON |
| `osctl wifi status\|connect <SSID> <密码>` | Wi-Fi 状态 / 连接 | JSON |
| `osctl ssh status\|on\|off\|add-key <公钥>` | SSH 开关和公钥 | 文本 |
| `osctl frontend restart\|stop\|start` | 重启/停止启动器（init 会自动拉起） | — |
| `osctl syscard rw\|ro` | 系统卡临时改成可写 / 改回只读 | — |
| `osctl reboot\|poweroff` | 重启 / 关机 | — |
| `osctl agents` / `osctl guide` | 打印给 agent 的操作手册 | Markdown |
| `osctl help [--json]` | 命令表 | 文本 / JSON |

## 4. 电脑端

- **首页内置向导**：应用页底部「AI 控制」横幅 → 4 页说明（能做什么、三分钟上手、
  自然语言示例、MCP 配置），实时显示 SSH 地址；`osctl ui screen ai` 也能直接打开。
- **Claude Code skill**：`.claude/skills/tsuchi-device/SKILL.md`。在这个仓库里打开
  Claude Code 就会自动加载：怎么找到设备、怎么连、常用流程、哪些事不要做。
  别的项目要用，把这个目录拷到 `~/.claude/skills/`。
- **MCP**：`tools/tsuchi-mcp/tsuchi_mcp.py` 改成调用 `osctl`，支持公钥和密码两种认证；
  工具覆盖 info/doctor/logs/shell、设置、合集、电源、截图、按键、启动游戏、游戏内快捷操作、存档共享、推送与 OTA 等 25 项。
- 设备上 `osctl agents` 输出的手册与 skill 正文是同一份
  （`os/overlay/usr/share/os/AGENTS.md`），不会出现两边说法不一致。

## 5. 分期

| 阶段 | 内容 | 状态 |
|---|---|---|
| A（本轮） | `osctl` 进 rootfs、motd、AGENTS.md、公钥持久化、默认主机名、审计日志、skill、MCP 改造 | 本轮完成 |
| B | 启动器 SSH 页显示 IP / 主机名 / 「默认密码未修改」提示；`osctl ui` 的结果回执（命令是否被启动器执行） | 本轮完成 |
| C | 远程装/换游戏和资产（`tools/tsuchi-push.py` / MCP `tsuchi_push`）、设备端 OTA（`osctl update`）、多设备发现（`tools/tsuchi-discover.py`） | 本轮完成（OTA 下载依赖设备上的 curl/wget） |
