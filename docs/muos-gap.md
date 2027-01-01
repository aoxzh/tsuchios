# TsuchiOS 对标 muOS（MustardOS）的完成度

> 对照对象：muos.dev 上的 MustardOS **2606.0 Andromeda**（2026-11-22 读取；项目现在叫
> MustardOS，前端模块叫 mux*，内置模拟器前端叫 Pickles）。
> 状态：✅ 有　◐ 部分有 / 靠 RetroArch 自带　✗ 没有。

## 一句话结论

**整体大约 60%**（游戏列表已能按字母跳：L2/R2，中文走拼音。更早的轮次补了最近玩过、排序、时长、多碟、合集、单游戏核心、存档槽、主题、刮削、游戏内快捷菜单、存档共享、无障碍，见 [settings-parity.md](settings-parity.md)）。「开机 → 选游戏 → 玩 → 回来」这条主线已经能用，而且有几处比 muOS 强
（1.4 秒开机、agent 控制、中文和拼音搜索、A/B 系统更新）。还没对齐的主要是：

1. **游戏内体验**：muOS 自己写了 Libretro 播放器 Pickles；我们用的是原厂 32 位 RetroArch。
   暂停菜单（MENU+SELECT）和静态 HUD 已经有了；实时电量/时钟叠加层还没有。作弊仍不启用，只是 `osctl cheats` 能列出旁边的 `.cht`。联机和成就仍在 RetroArch 自己的菜单里。
2. **维护工具**：应用 → **维护** 有检查配置、清扫描缓存、清主题目录缓存、剩余空间、清除游玩记录、备份设置、重新扫描，步骤写在页面下方；`osctl task` 是同一套。剩余空间只报告。清除游玩记录会先确认。备份写到游戏卡 `Backup/`，不含日志和存档。不删 ROM、存档和收藏。仍然不做 fsck。网页不能备份。
3. **生态**：PortMaster 的运行时已经打进镜像。应用 → PortMaster 只检查 bash / Python / SDL2 在不在，不安装、不启动；64 位窗口还没上机证实。局域网状态页（`osctl web`，端口 8765）能看状态，`/library` 和启动器里的「目录」能在 `Roms/` 下按文件夹看，不能走出这个根，也没有登录。实时电量/时钟叠加层仍然没有。

## 逐项对照

### 1. 前端 / 导航
| muOS | TsuchiOS | 说明 |
|---|---|---|
| 按目录浏览所有卡和 U 盘 | ✅ 本轮 | 应用 → 目录：在 `Roms/` 里进子文件夹。A 打开文件夹；ROM 用该机种目录的核心启动（含子文件夹）。`osctl games` 同样列出下面两层。`osctl counts` 和 `GET /api/counts` 按机种文件夹汇总数量，两张卡上的同名目录加在一起。不是游戏扩展名的文件不启动、也不计入。不浏览 ROM 根以外的路径 |
| 搜索 | ✅ | 拼音、首字母、别名搜索，比 muOS 更适合中文库。隐藏的游戏不出现。打开「只显示收藏」时只搜收藏。目录浏览仍能打开隐藏的文件 |
| 收藏 / 合集（Collection） | ✅ | 收藏 +「只显示收藏」；最多 8 个自定义合集，按 ROM 路径存。`osctl fav` 读 `fav.txt`。启动器按 `fav.txt` 恢复收藏。ROM 已经不在卡上的路径会留在 `fav.txt` 里，游戏库检查的失效记录能看到，按 A 清掉。把文件放回后，星标还在。游戏选项 → 隐藏，或 `osctl hide add`，把一款从游戏列表拿掉（`hidden.txt`）。应用 → 已隐藏，或 `osctl ui screen hidden`，按 A 放回。目录浏览仍可打开。不删文件 |
| 历史（Previously Played） | ✅ 本轮 | 「最近」放在 rail 最前面，按游玩记录。应用 → 最近加入，或 `osctl ui screen added`，另按文件修改时间列出 ROM，新的在前，不是游玩记录，不删除。`osctl added` 和 `GET /api/added` 是同一份。设置 → 游戏 → 开机进入上次游戏（`boot_last`，默认关）在重新开机后打开上次玩的 ROM；退出游戏回到启动器，不会再自动打开 |
| 排序（字母 / 最近 / 最常玩） | ✅ 本轮 | 设置 → 排序：名称（英文不区分大小写，中文按拼音）/ 最近玩 / 玩得最久 |
| 随机（Shuffle） | ✅ 本轮 | 游戏列表里按 SELECT 跳到当前列表的随机一款。应用 → 随机挑选，或 `osctl ui screen pick`，可在全部 / 还没玩过 / 玩得最少之间切换，X 再抽，A 启动 |
| 翻页跳转 | ✅ | ←→ 整页翻；L2/R2 跳到上一个/下一个字母组（名称排序按拼音分组，中文和英文混排）。`osctl ui letter M` 直接跳到该组 |
| 多文件游戏当作一项（m3u/cue/gdi 自动隐藏子文件） | ✅ 本轮 | 扫描时读 .m3u/.cue/.gdi，隐藏它们引用的文件，只留播放列表这一项。应用 → 多碟列表，或 `osctl playlist`，找出还没有 `.m3u` 的 Disc 1 / Disc 2 组合；A 或 `osctl playlist make` 写入播放列表，不删碟片。应用 → 游戏库检查，或 `osctl ui screen library`，在机器上列出同名 ROM、播放列表缺的文件，以及游玩记录、收藏、隐藏列表、合集里已经不在的路径。**A** 只清掉失效记录。`osctl dupes` 列出折成同一个名字的 ROM。`osctl missing` 和 `GET /api/missing` 列出播放列表点名、但同目录里没有的文件。`osctl stale` 列出失效记录。都不删 ROM。`osctl tracks <列表>` 和 `GET /api/tracks?path=` 列出列表里的每一项，并标出文件在不在。名字里的 `..` 会被忽略 |
| 游戏列表 + 封面预览 | ✅ 本轮重做 | 左边名字、右边封面，没有封面就不画。`osctl sidecar` 和 `GET /api/sidecar` 列出旁边没有 `Imgs/<名字>.png` 的 ROM。不读 `covers.pack`，打包封面仍可能有图 |

### 2. 模拟
| muOS | TsuchiOS | 说明 |
|---|---|---|
| Libretro 播放器（Pickles） | ◐ | 原厂 32 位 RetroArch + 91 个核心，Mali GPU 硬件 GL；游戏内 **MENU+SELECT** 打开暂停式快捷菜单（存档/截图/退出，继续时读档），实时叠加层仍未做 |
| 按机种 / 目录 / 单个游戏指定核心 | ✅ | 机种默认核心 + 游戏选项（X）里按单个游戏覆盖，存在 `<config>/game-cores.txt`，`play.sh` 读同一份。`osctl overrides` 和 `GET /api/overrides` 列出这份文件。核心名必须是普通名字，路径里有 `..` 的行会丢掉。不启动游戏 |
| 单游戏设置（governor、视频线程等） | ◐ | 每个游戏可用 `osctl gov set` 记下省电/均衡/性能，`play.sh` 在启动时写入 CPU governor。`osctl vthread set <rom> 0|1` 记下 RetroArch 的 `video_threaded`。`osctl iscale set <rom> 0|1` 记下整数缩放（`video_scale_integer`）。`osctl amute set <rom> 0|1` 记下静音（`audio_mute`，1 是静音）。`osctl vsmooth set <rom> 0|1` 记下双线性过滤（`video_smooth`，0 是锐利像素，1 是模糊）。`osctl rewind set <rom> 0|1` 记下回溯（`rewind_enable`，0 关，1 开）。`osctl ffwd set <rom> 0|2|3|4|5` 记下快进上限（`fastforward_ratio`，0 是不限，2–5 是几倍；按住快进时才用，开局不会自动加速）。`osctl gvol set <rom> <-12..12>` 记下音量偏移（`audio_volume`，单位分贝；0 也会记下，没有记录才沿用 RetroArch）。不改启动器音量。`osctl aspect set <rom> 0|1|5|22` 记下画面比例（`aspect_ratio_index`：0 是 4:3，1 是 16:9，5 是 1:1，22 是核心自己的比例）。不改整数缩放。`osctl rotate set <rom> 0|1|2|3` 记下画面旋转（`video_rotation`：0 不转，1 是顺时针 90 度，2 是 180 度，3 是 270 度）。不改画面比例。`osctl ahead set <rom> 0|1|2|3|4` 记下提前运行（0 关闭 `run_ahead_enabled`，1–4 同时写 `run_ahead_frames`）。不开启第二核心实例。`osctl fdelay set <rom> 0..8` 记下帧延迟（`video_frame_delay`，单位毫秒；0 也会记下）。不改提前运行。`osctl asave set <rom> 0|1|2|3` 记下这一款的自动存档和启动续玩（0 都关，1 只在退出时存，2 只在启动时读，3 都开），盖过全局开关。没有记录就沿用全局设置。不删存档。`osctl crop set <rom> 0|1` 记下过扫描（`video_crop_overscan`：0 保留整幅，1 裁掉边缘）。不改画面比例。`osctl latency set <rom> 32|64|96|128` 记下音频延迟（`audio_latency`，单位毫秒）。不改音量和静音。`osctl vsync set <rom> 0|1` 记下垂直同步（`video_vsync`：0 关，1 开）。不改过扫描和音频延迟。`osctl audsync set <rom> 0|1` 记下音频同步（`audio_sync`：0 关，1 开）。不改音频延迟和垂直同步。`osctl bfi set <rom> 0|1` 记下黑帧插入（`video_black_frame_insertion`：0 关，1 在两帧之间插一帧黑）。不改垂直同步和音频同步。`osctl rstep set <rom> 1|2|4|6|8` 记下回溯步长（`rewind_granularity`，单位帧）。不改回溯开关。`osctl ffskip set <rom> 0|1` 记下快进跳帧（`fastforward_frameskip`：0 不跳，1 快进时跳帧）。不改快进倍数。`osctl hsync set <rom> 0|1|2|3` 记下硬同步（0 关闭 `video_hard_sync`，1–3 同时写 `video_hard_sync_frames`）。不改垂直同步。`osctl arate set <rom> 44100|48000` 记下采样率（`audio_out_rate`，单位赫兹）。不改延迟、音量、静音和音频同步。`osctl chain set <rom> 2|3` 记下交换链张数（`video_max_swapchain_images`：2 延迟更低，3 更顺）。不改垂直同步和硬同步。`osctl sindex set <rom> 0|1` 记下存档槽是否递增（`savestate_auto_index`：0 停在当前槽，1 每次存档后进下一槽）。不改自动存档和启动续玩，不删存档。`osctl skew set <rom> 0|2|5|10` 记下时序容差（`audio_max_timing_skew`，5 是 0.05）。不改延迟、采样率和音频同步。`osctl sram set <rom> 0|10|30|60|300` 记下记忆体自动保存间隔（`autosave_interval`，单位秒；0 也会记下，表示不按定时器写入）。不改即时存档的自动存、启动续玩和槽位递增，不删存档。`osctl vswap set <rom> 1|2|3|4` 记下交换间隔（`video_swap_interval`：1 每次刷新换一帧，2、3、4 隔那么多次）。不改垂直同步、硬同步和交换链张数。`osctl ipoll set <rom> 0|1|2` 记下输入轮询（`input_poll_type_behavior`：0 提前，1 正常，2 延后）。不改帧延迟、提前运行和硬同步。`osctl rbuf set <rom> 10|20|50|100` 记下回溯缓冲（`rewind_buffer_size`，单位兆字节）。不改回溯开关和回溯步长。`osctl resamp set <rom> 0|1` 记下重采样（`audio_resampler`：0 是 sinc，1 是 nearest）。不改延迟、采样率、音频同步、音量和静音。`osctl mlat set <rom> 1|2|3` 记下最大帧延迟（`video_max_frame_latency`：1 队列最短，3 等更久）。不改垂直同步、硬同步、交换间隔、交换链和帧延迟。`osctl tper set <rom> 2|4|6|8|10` 记下连发间隔（`input_turbo_period`，单位帧）。不改连发模式，不绑定连发键。`osctl rctl set <rom> 0|1` 记下动态码率（`audio_rate_control`：0 关，1 开）。不改音频同步、延迟、采样率、重采样、时序容差、音量和静音。`osctl fdauto set <rom> 0|1` 记下自动帧延迟（`video_frame_delay_auto`：0 关，1 开）。不改手动帧延迟、最大帧延迟、提前运行和硬同步。`osctl tmode set <rom> 0|1|2` 记下连发模式（`input_turbo_mode`：0 按住，1 单键，2 切换）。不改连发间隔，不绑定连发键。没有记录就沿用 RetroArch 自己的设置。实时画面叠加层仍未做 |
| 存档（多槽位、截图预览） | ✅ | 游戏选项（X）里列出 `.stateN` 槽位、时间和缩略图。左/右换槽，A 打开存档管理：预览、从该槽启动、删除（先确认）、恢复到槽 0。`osctl saves <rom>` 列出槽位；`osctl saves delete` / `copy` 删除或复制。不下载存档，不删记忆档。需要 BIOS 的机种在「开始游戏」行标红。应用 → 固件检查，或关于页按 Y，列出 PS、PCE CD、Sega CD、Saturn、3DO、PCFX、NeoCD、NDS 缺了哪些文件。`osctl bios`、`osctl ui screen bios` 和 `GET /api/bios` 是同一份。不下载、不阻止启动 |
| 滤镜 / 遮罩 | ✅ | 每个机种有默认设置（`shaders.conf`），RetroArch 里可以改 |
| 作弊、IPS/BPS 软补丁、联机、成就 | ◐ | RetroArch 自带作弊、联机和成就。`osctl patches` 和 `GET /api/patches` 只列出 ROM 旁边同名的 `.ips` / `.bps`。`osctl cheats` 和 `GET /api/cheats` 只列出旁边同名的 `.cht`。不读取文件内容，不启用作弊，不应用补丁，不启动游戏 |
| PSP / NDS 独立模拟器 | ✅ | 原厂 PPSSPP / Drastic（应用页） |

### 3. 封面和元数据
| muOS | TsuchiOS | 说明 |
|---|---|---|
| 封面 | ✅ | 预先打包的 `covers.pack`（6246 张）+ ROM 旁边的图片。`osctl sidecar` 只列出没有旁边 `Imgs/<名字>.png` 的 ROM，不打开 `covers.pack` |
| 截图预览 / 视频预览 | ✅ 本轮 | 游戏详情页显示本地截图（`media/screenshots`、`Imgs`、`/mnt/sdcard/Screenshots`）；按 **L** 播放 `<video>` URL 或 `media/videos/<游戏名>.mp4`，调用系统 mpv/ffplay，没有播放器时明确提示。应用列表 → 截图可以打开这些图，**X** 再截一张，不删除。应用网格上的「截图」仍然立刻存当前画面。`osctl shots` 和 `GET /api/shots` 列出同一目录里的 png/jpg/bmp，新的在前，不返回图片内容 |
| 游戏简介文字 | ✅ 本轮 | 读 ROM 目录的 `gamelist.xml`（EmulationStation 格式）或 `<rom>.txt`，游戏详情页显示类型/开发/发行/发售/评分/人数/简介 |
| 友好名称 / 标签 | ✅ | 中文标题清洗、别名表（`title_aliases.json`）。设置 → 外观 → 显示文件名，或 `osctl settings set show_file 1`，列表改成文件名。默认仍是清洗后的标题。搜索仍用清洗后的标题。设置 → 游戏 → 启动前确认，或 `osctl settings set confirm_launch 1`，从列表、搜索、目录和游戏选项启动前先问一次。默认关，选中的是取消。`osctl launch` 仍直接启动 |
| 设备上刮削封面 | ◐ 本轮 | 可选在线刮削：配置 `scraper.conf`（ScreenScraper/自定义 JSON），结果缓存到 `gamelist.xml` + 本地截图；没有内置账号 |

### 4. 主题
| muOS | TsuchiOS | 说明 |
|---|---|---|
| 主题格式（`.muxthm`：颜色、字体、背景、布局、声音） | ✅ 本轮 | 配色、背景图、图标包、**字体**、**音效包**都是主题文件里的键（`themes/*.txt`）：内置石墨 / 深蓝 + 抹茶 / 樱（带背景图）；布局仍不能改。设置 → 显示与声音 → 界面音效，或 `osctl settings set ui_sound 0`，关掉启动器的按键音。不改游戏里的声音 |
| 图标包 | ✅ 本轮 | 经典 / Material / Phosphor / Lucide，在「设置 → 图标」里切换 |
| 主题下载、主题商店 | ✅ 本轮 | 设置 → **主题管理**：扫描本地主题文件夹/zip、导入并应用、从 `store.txt` 配置的 URL 下载；`theme-store.conf` 的 `catalog=` 指向 JSON 索引，Y 拉取并缓存，条目按 WEB 列出、A 下载安装（没有官方托管/搜索）。`osctl themes` 按同一顺序列出名字和强调色，不切换主题 |
| 自定义开机 logo | ✅ 本轮 | 新 logo（陶土色方块里的「土」字 + TsuchiOS），启动器接着播 1.5 秒开机动画，设置里可关 |

### 5. 系统
| muOS | TsuchiOS | 说明 |
|---|---|---|
| Wi-Fi（扫描、连接） | ✅ | |
| 蓝牙（扫描、配对、连接） | ✅ | |
| SSH / SFTP | ✅ | 默认开启，`tsuchi.local` |
| Web 面板 / API | ✅ 本轮 | `osctl web on` 在 8765 开一个无密码状态页，并有 `/library` 按文件夹看 ROM（只读）。当前文件夹可按名字过滤，游戏文件标 game，其他标 not a game。能跑检查配置 / 清扫描缓存 / 清主题缓存 / 查看剩余空间。不浏览卡上的任意路径，不能从网页启动游戏、重启或删存档。agent 仍走 osctl / MCP |
| Syncthing（存档同步） | ◐ 本轮 | 没有 Syncthing；设置 → **存档共享** 起 HTTP 8787，电脑只用浏览器就能下载/上传，也能推到另一台游戏机；手动按游戏共享 |
| 时区 / NTP | ✅ 本轮 | 设置 → 系统：时区（22 个）、手动日期时间、12 小时制（`hour12`，只改启动器顶栏和局域网状态页的时钟）。`osctl zones` 和 `GET /api/zones` 按同一顺序列出这 22 个时区。网络对时仍在「系统」页。不在游戏画面上画时钟 |
| HDMI | ◐ 本轮 | 插线自动切到 720p，界面居中显示（照 muOS 的 dispdbg 切换）；没上机，实验性。`osctl geometry 1280 720` 只算出居中方块（720，x=280），不切换输出 |
| 休眠 / 待机、低电量提示 | ✅ 本轮 | 电源键短按休眠、长按电源菜单；自动熄屏 / 自动休眠 / 休眠后定时关机。启动器状态栏在电量不高于 `low_bat`（默认 15）时变红。设置 → 外观 → 低电量变色，或 `osctl settings set low_bat 10`。0 是关掉。不在游戏画面上画电量 |
| CPU 性能模式、色温、RGB 灯、震动 | ✅ 本轮 | 设置 → 显示与声音 / 电源；硬件路径取自 muOS 的 rgcubexx-h 设备配置 |
| 恢复出厂设置 | ✅ 本轮 | 清设置、Wi-Fi、按键；保留游戏、存档、收藏、游玩记录 |
| 存储空间、设备信息 | ✅ | 「信息」页 |
| 备份 / 迁移 | ✅ | 应用 → 维护 → 备份设置，或 `osctl backup`。归档 `/data/tsuchi` 里的普通文件（含 `system.conf`、Wi-Fi、合集、按键和单游戏设置）、SSH 密钥和系统开关。不含日志、扫描缓存、主题目录缓存和存档。`--saves` 才带 `/mnt/sdcard/Saves`。`osctl restore` 只接受这几个目录，并且拒绝链接。网页不能备份 |
| 系统更新 | ✅ | BaseOS A/B 槽 + `.bosupd`，失败自动回滚（比 muOS 的 Archive Manager 更稳） |
| USB 模式 | ✅ | 开机按住 MENU，或 设置 → U 盘模式（本轮）；ADB / 仅充电可选 |
| 开机速度 | ✅✅ | 1.4 秒进前端；muOS 要十几秒 |

### 6. 应用和工具
| muOS | TsuchiOS | 说明 |
|---|---|---|
| PortMaster | ◐ | 镜像里有 bash / Python / SDL2。应用 → PortMaster 只检查这三个文件在不在，不安装、不启动。64 位 Mali 窗口还没在实机上证实，见 settings-parity.md |
| 文件管理器 | ◐ | 原厂双栏文件管理器（应用页） |
| 终端 | ◐ | SSH |
| 维护工具（Task Toolkit） | ✅ 本轮 | 应用 → 维护：检查配置、清扫描缓存、清主题目录缓存、剩余空间（只报告）、清除游玩记录（先确认）、备份设置、恢复最近一次备份（先确认，不删游戏和存档）、重新扫描。`osctl task list|run`。网页不能备份或恢复。不做 fsck |
| 游戏时长统计（Activity Tracker） | ✅ 本轮 | 每个游戏的次数和时长在封面下面；「信息」页有总时长和最常玩的 6 款。`osctl activity` 和局域网状态页的 `played` 读同一份 `playtime.txt`，只读 |
| 阅读器、音乐、视频 | ✅ | 内置 TXT 阅读器；原厂音乐、视频、电子书、PDF |

### 7. 语言和无障碍
| muOS | TsuchiOS | 说明 |
|---|---|---|
| 多语言（Weblate） | ◐ 本轮 | 中文 + English（设置 → 语言）；翻译是 `lang/<code>.txt` 数据文件，加语言不用改代码 |
| 无障碍配置（大字、高对比、减少动画） | ✅ 本轮 | 设置 → 无障碍：**大字模式**（全局文字 ×1.15，布局不变）、减少动画、高对比度；大字偏好存 `system.conf` |
| 按键重映射 | ✅ 本轮 | A/B、X/Y 对调 + 10 个键任意映射，界面和游戏同时生效；游戏热键 7 项可改 |

## 我们领先的地方（要保住）
- **agent 第一天就能控制**：`osctl`、MCP、skill，设备自带说明书。muOS 只有 Web 面板。
- **开机 1.4 秒**，A/B 更新可回滚，开机过程全程留日志（`/data/os/boot.log`）。
- **中文优先**：拼音搜索、标题清洗、CJK 字体。
- **单个静态二进制启动器**（1.3 MB），不依赖 SDL 和 GPU 驱动，崩溃面小。

## 路线图（按投入产出排）

| # | 做什么 | 为什么 | 量级 |
|---|---|---|---|
| 1 | ✅ 最近玩过 | 掌机最常用的入口 | 小（本轮） |
| 2 | ✅ 排序（名称 / 最近玩 / 玩得最久）+ 游戏时长统计 | 和 1 共用启动记录 | 小（本轮） |
| 3 | ✅ m3u / cue 多文件合并显示 | 多碟游戏不再重复 | 小（本轮） |
| 4 | ✅ 单游戏核心选择 + 游戏选项弹层（X 键菜单） | 对齐 muOS Content Options | 中（本轮） |
| 5 | ✅ 存档槽位预览（读 RetroArch 的 `.state` + `.png`） | 不进游戏就能看到存档，还能从选中槽启动 | 中（本轮） |
| 6 | PortMaster | 生态 | 中到大 |
| 7 | ✅ 主题格式：配色、背景图、图标包、字体、音效包（本轮）；布局仍不能改 | 和 muOS 主题对齐 | 小（本轮） |
| 8 | ✅ 设置页补齐：时区、HDMI、休眠、按键映射、热键、性能、色温、灯光 | 日常使用最缺的 | 中（本轮） |
| 9 | ✅ 英文界面（字符串表） | 开源出去的前提 | 中（本轮） |
| 10 | ✅ 备份到游戏卡 / 电脑（`osctl backup`） | 迁移、救砖 | 小（本轮） |
| 11 | ✅ 无障碍：减少动画 + 高对比度 + 115% 大字（设置 → 无障碍） | 和 muOS 对齐 | 小（本轮） |
| 12 | ✅ 自定义合集（最多 8 个，rail 里和机种并列） | muOS 的 Collection；按 ROM 路径存，换卡/重扫不丢 | 中（本轮） |
| 13 | ✅ 离线元数据 + 游戏详情页（gamelist.xml / txt / 本地截图） | 不联网也能看简介和截图 | 小（本轮） |
| 14 | ✅ 主题包管理：本地文件夹/zip 导入、应用、配置 URL 下载 | 对标 muOS/Knulli 主题生态的离线部分 | 中（本轮） |
| 15 | ✅ 可选在线刮削：配置 JSON 接口，缓存 gamelist + 截图 | 对标 ScreenScraper，账号自备 | 中（本轮） |
| 16 | ✅ 游戏视频预览：`<video>` URL 或本地 `media/videos`，调用 mpv/ffplay | 对标 Knulli/Batocera 的刮削视频 | 中（本轮） |
| 17 | ✅ 游戏内快捷菜单（MENU+SELECT）：存档/截图/退出、继续/读档/存槽 | 对标 muOS Pickles 的暂停菜单；实时叠加层仍未做 | 中（本轮） |
| 18 | ✅ 局域网存档共享：HTTP 8787，发到游戏机/电脑两种模式，电脑端 send/receive/list/pull | 对标 muOS 的存档同步方向；无 Syncthing/自动发现 | 中（本轮） |
| 19 | ✅ 字母跳转（L2/R2） | 大游戏库里按拼音/字母跳。`osctl ui letter M` 直接落到该字母组 | 小（本轮） |
| 20 | ✅ 维护任务页（检查 / 清缓存 / 剩余空间 / 重新扫描） | 对标 Task Toolkit 里安全的那几项。剩余空间只报告。没有磁盘修复 | 小（本轮） |
| 21 | ✅ 局域网状态页（8765） | 只读状态 + 三项安全按钮。`/library` 可按名字过滤，并标出是不是游戏文件。无登录，用完关掉。网页不能启动游戏 | 小（本轮） |
| 22 | ✅ 按文件夹浏览 ROM（启动器 + `/library`） | 只在 Roms 根下面。子目录里的 ROM 按该机种核心启动。设置 → 扫描子目录（默认关）让游戏列表也收录下面两层 | 小（本轮） |
| 23 | ✅ PortMaster 运行时检查页 | 只 stat 三个文件。不安装、不启动。上机画窗口仍未证实 | 小（本轮） |
