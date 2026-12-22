# 应用

游戏列表按 **B** 打开应用网格。十二个图标，底下一条 **AI 控制**。这条是设备上的 [agent 说明](agent.md) 入口。

| 图标 | 打开 |
|---|---|
| 游戏 | [游戏列表](home.md) |
| 最近 | 游戏切换：每页四款最近的游戏。**A** 继续自动存档，**X** 从头开始。 |
| 搜索 | 搜索 |
| 收藏 | 游戏列表只显示收藏 |
| 机种 | 全部机种，六列。**A** 选中并回到游戏列表。 |
| 存档 | [存档共享](saves.md) |
| 截图 | 把当前画面存到卡上 |
| 详情 | 当前游戏的详情 |
| 应用 | 下面的应用列表 |
| 设置 | [设置](settings.md) |
| 系统 | [系统](network.md)：网络、蓝牙、亮度、音量、时间、存储、关于、SSH、重启、关机 |
| 电源 | [电源菜单](power.md) |

在这个网格上，**Y** 是搜索，**START** 是设置，**B** 回到游戏列表。十字键移动。最下面一行再按「下」会落到 AI 那一条。

## 应用列表

**应用** 是第二页：内置工具，然后是卡上真的有二进制时才出现的原厂应用，再然后是你自己放了 `launch.sh` 的文件夹。

内置：

| 条目 | 作用 |
|---|---|
| SSH 服务 | [SSH 页](network.md)：开关、改密码 |
| AI 控制 | 设备上的 agent 介绍 |
| 在线刮削 | 给当前游戏刮元数据。要先写 `scraper.conf`。 |
| 阅读 | TXT 书架 |
| 存档共享 | [存档共享](saves.md) |
| 游戏切换 | 最近游戏的切换页 |
| 设置向导 | 语言、网络、时间、游戏库 |
| 截图 | 已保存的画面，新的在前。**A** 打开一张。**X** 再截当前画面。不删除。应用网格上的「截图」仍然是立刻存一张。`osctl shots` 和 `osctl ui screen shots` 用同一个目录。 |
| 模拟器核心 | 数 TF1 上的 libretro 核心。它不下载核心。 |
| 维护 | 检查配置目录、清除游戏库扫描缓存、清除主题目录缓存、查看剩余空间，或在确认后清除游玩记录和时长，或把设置备份到游戏卡，或清缓存后重启启动器。每次运行把步骤列在 **进度** 下面。不删除 ROM 或存档。备份包含 `/data/tsuchi` 里的普通文件（设置、Wi-Fi、合集、按键）和 SSH 密钥，跳过日志和缓存，不含存档。`osctl backup --saves` 才带存档。`osctl task list` / `osctl task run <id>`（`check`、`clear-scan`、`clear-catalog`、`space`、`clear-history`、`backup`、`rescan`）。 |
| 网页状态 | 开关 [局域网状态页](web.md)，端口 8765，没有密码。`/library` 只读列出 ROM 文件夹。 |
| 目录 | 在 `Roms/` 里[按文件夹浏览](browse.md)。 |
| PortMaster | [运行时检查](portmaster.md)：bash、Python、SDL2。不安装，不启动。 |
| 固件检查 | 列出 PS、PCE CD、Sega CD、Saturn、3DO、PCFX、NeoCD、NDS 缺了哪些 BIOS。关于页按 **Y** 打开同一页。不下载，不阻止启动。`osctl bios` 和 `osctl ui screen bios` 读的是同一份。 |
| 最近加入 | 按文件修改时间列出 ROM，新的在前。不是游玩记录。**A** 启动。不删除。`osctl added` 和 `osctl ui screen added` 是同一顺序。 |
| 已隐藏 | 从游戏列表拿掉的 ROM。**A** 把选中的放回。文件已经不在了，也可以从这份列表拿掉。不删除文件。`osctl ui screen hidden` 打开同一页。`osctl hide list` 打印路径。 |
| 游戏库检查 | **L/R** 换三份列表。同名是 `osctl dupes`：折成同一个名字的 ROM。缺文件是 `osctl missing`：`.m3u`、`.cue`、`.gdi` 点到的文件不在同一文件夹。失效记录是 `osctl stale`：游玩记录、收藏、隐藏列表或合集还写着已经不在的 ROM。收藏的 ROM 不在了，路径仍留在 `fav.txt`，重启启动器后这一页还能看到。在失效记录上按 **A** 只清掉这一条。把 ROM 放回后，星标还在。不删 ROM。`osctl ui screen library` 打开同一页。 |
| 重启前端 | 重启启动器 |

原厂条目（RetroArch、PPSSPP、Drastic、OpenBOR、音乐、视频、电子书、PDF、文件管理、哔哩哔哩）只有文件在 `/mnt/system/stock` 或 `/mnt/vendor` 里才会出现。

带 `launch.sh` 的文件夹可以放在：

- `/mnt/system/apps`
- `/mnt/sdcard/apps`
- `/mnt/sdcard/Roms/APPS`
- `/mnt/system/Roms/APPS`
- `/mnt/sdcard/APPS`

`osctl apps` 列出同样的文件夹。`osctl ui open "<名字>"` 启动其中一个。
