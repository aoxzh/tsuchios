# 游戏列表

开机后就是这个页面。上面一条是栏目，左边是列表，右边是当前游戏。

```text
┌────────────────────────────────────────────┐
│  时间                                电量  │
│  [最近] [合集] [FC] [GBA] [PS] ...         │
│  ┌──────────────────┐  ┌─────────────────┐ │
│  │  1942            │  │                 │ │
│  │  马里奥          │  │     封面        │ │
│  │ > 魂斗罗         │  │                 │ │
│  │                  │  │ FC · H · 12/80  │ │
│  └──────────────────┘  └─────────────────┘ │
│ A 开始  Y 搜索  L/R 栏目  L2/R2 A-Z        │
└────────────────────────────────────────────┘
```

机种名和「第几款」中间的字母，是当前游戏所在的字母组。`osctl ui state` 里的 `"letter"` 就是它。`马里奥` 是 **M**，`魂斗罗` 是 **H**（拼音 hun）。搜索时 `魂斗罗` 仍能用英文别名 `contra` 找到，但字母组跟着你看见的标题，不跟着别名。没有旁边图片时，右边留空。`osctl sidecar` 列出没有 `Imgs/<名字>.png` 的 ROM，不读 `covers.pack`。

## 栏目

**L1** 和 **R1** 切换栏目，顺序是：

1. **最近**（玩过才会出现），新的在前。
2. 你的合集，最多 8 个。
3. 每个有 ROM 的机种一个图标。

「最近」是历史记录，不按名称排序。`osctl added` 另按文件修改时间列出 ROM，新的在前，那不是游玩记录。

## 列表

| 键 | 作用 |
|---|---|
| 上 / 下 | 一款。按住会重复。 |
| 左 / 右 | 翻一页（10 行）。 |
| **L2 / R2** | 上一个 / 下一个**字母**。按住会重复。 |
| A | 开始游戏。 |
| X | [游戏选项](#options)：核心、存档槽、合集、收藏、隐藏。 |
| Y | 搜索（拼音、首字母、英文别名）。 |
| B | [应用](apps.md)。 |
| SELECT | 在当前列表里随机跳到另一款。 |
| START | [设置](settings.md)。 |

以前 L2 和 L1 做同一件事。现在 L2 是字母跳转，L1/R1 仍然换栏目。如果你在 **设置 → 按键映射** 里把 L2 映射成了 L1，那个映射仍然有效。

### 字母

默认排序是 **设置 → 排序 → 名称**。列表按组排。**显示文件名**（`osctl settings set show_file 1`）改成显示文件名，名称排序也跟着文件名。搜索仍用清洗后的标题。

- A–Z，不区分大小写。`(USA)`、`[!]` 这类标记不算，所以 `Zelda (USA)` 在 **Z**。
- 中文用拼音。`马里奥` 在 **M**（ma）。`超级马里奥` 在 **C**（chao）。
- 数字和符号都算 **#**，排在 Z 后面。`1942` 在这一组。

在 **最近** 和 **玩得最久** 里，L2/R2 仍会跳到下一个字母不同的条目。这两个列表不是按字母排的，所以这是「跳过一段」，不是「进入一个字母区」。

跳过去时会提示字母。整个列表只有一个字母时，会提示没有其他字母。

`osctl ui letter M` 直接跳到那个字母组（A–Z，或 `#` 表示数字和符号）。当前列表没有这个字母时，选中不变，并提示没有这个字母。如果正停在别的页面，这条命令会先打开游戏列表。它不启动游戏。

```sh
osctl ui key r2
osctl ui letter M
osctl ui state
```

## 游戏选项 {#options}

在游戏上按 **X**。

| 行 | 作用 |
|---|---|
| 开始游戏 | A 启动。如果打开了**启动前确认**，A 会先问，选中的是取消。`osctl launch` 仍直接启动。如果选了存档槽，就从那个槽读。PS、PCE CD、Sega CD、Saturn、3DO、PCFX、NeoCD、NDS 缺 BIOS 时这一行标红，游戏仍然能启动。`osctl bios` 列出同一份检查。 |
| 核心 | 左右键只给这一款换核心。写在 `game-cores.txt`，`play.sh` 读的是同一份。`osctl overrides` 列出这些行。核心名必须是普通名字。路径里有 `..` 的行会丢掉。它不启动游戏。`osctl patches` 列出旁边同名的 `.ips` 或 `.bps`。补丁不读取，也不应用。`osctl cheats` 列出旁边同名的 `.cht`。作弊文件不读取，也不启用。 |
| CPU | 这一页没有这一行。`osctl gov set "<ROM 路径>" 0|1|2` 把省电、均衡或性能记在 `game-gov.txt`。下次启动时，内核有 governor 文件，`play.sh` 才会写进去。`osctl gov clear` 去掉覆盖。 |
| 视频线程 | 这一页没有这一行。`osctl vthread set "<ROM 路径>" 0|1` 把 RetroArch 的 `video_threaded` 关或开记在 `game-thread.txt`。下次启动由 `play.sh` 传进去。`osctl vthread clear` 去掉覆盖。这不会在游戏上画电量或时钟。 |
| 整数缩放 | 这一页没有这一行。`osctl iscale set "<ROM 路径>" 0|1` 把 RetroArch 的 `video_scale_integer` 关或开记在 `game-scale.txt`。下次启动由 `play.sh` 传进去。`osctl iscale clear` 去掉覆盖。`GET /api/iscale?rom=` 读同一份文件。这不会在游戏上画电量或时钟。 |
| 静音 | 这一页没有这一行。`osctl amute set "<ROM 路径>" 0|1` 把 RetroArch 的 `audio_mute` 记在 `game-mute.txt`。0 是有声，1 是静音。下次启动由 `play.sh` 传进去。`GET /api/amute?rom=` 读同一份文件。这不会画在游戏上。 |
| 平滑 | 这一页没有这一行。`osctl vsmooth set "<ROM 路径>" 0|1` 把 RetroArch 的 `video_smooth` 记在 `game-smooth.txt`。0 是锐利像素，1 是双线性。下次启动由 `play.sh` 传进去。`GET /api/vsmooth?rom=` 读同一份文件。这不会画在游戏上。 |
| 回溯 | 这一页没有这一行。`osctl rewind set "<ROM 路径>" 0|1` 把 RetroArch 的 `rewind_enable` 记在 `game-rewind.txt`。0 是关闭，1 是打开。下次启动由 `play.sh` 传进去。`GET /api/rewind?rom=` 读同一份文件。这不会画在游戏上。 |
| 快进 | 这一页没有这一行。`osctl ffwd set "<ROM 路径>" 0|2|3|4|5` 把 RetroArch 的 `fastforward_ratio` 记在 `game-ffwd.txt`。0 是不限速，2–5 是倍数，1 不接受。按住快进时才用这个上限，开局不会自动加速。下次启动由 `play.sh` 传进去。`GET /api/ffwd?rom=` 读同一份文件。这不会画在游戏上。 |
| 音量偏移 | 这一页没有这一行。`osctl gvol set "<ROM 路径>" <-12..12>` 把 RetroArch 的 `audio_volume` 记在 `game-vol.txt`，单位是分贝。0 也会记下。下次启动由 `play.sh` 传进去。`GET /api/gvol?rom=` 读同一份文件。这不改启动器音量，也不会画在游戏上。 |
| 画面比例 | 这一页没有这一行。`osctl aspect set "<ROM 路径>" 0|1|5|22` 把 RetroArch 的 `aspect_ratio_index` 记在 `game-aspect.txt`。0 是 4:3，1 是 16:9，5 是 1:1，22 是核心自己的比例。下次启动由 `play.sh` 传进去。`GET /api/aspect?rom=` 读同一份文件。这不改整数缩放，也不会画在游戏上。 |
| 旋转 | 这一页没有这一行。`osctl rotate set "<ROM 路径>" 0|1|2|3` 把 RetroArch 的 `video_rotation` 记在 `game-rotate.txt`。0 不转，1 是顺时针 90 度，2 是 180 度，3 是 270 度。下次启动由 `play.sh` 传进去。`GET /api/rotate?rom=` 读同一份文件。这不改画面比例，也不会画在游戏上。 |
| 提前运行 | 这一页没有这一行。`osctl ahead set "<ROM 路径>" 0|1|2|3|4` 把 RetroArch 的提前运行记在 `game-ahead.txt`。0 是关闭，1–4 是提前几帧。下次启动由 `play.sh` 传进去。不开启第二核心实例。`GET /api/ahead?rom=` 读同一份文件。这不会画在游戏上。 |
| 帧延迟 | 这一页没有这一行。`osctl fdelay set "<ROM 路径>" 0..8` 把 RetroArch 的 `video_frame_delay` 记在 `game-delay.txt`，单位是毫秒。0 也会记下。下次启动由 `play.sh` 传进去。不改提前运行。`GET /api/fdelay?rom=` 读同一份文件。这不会画在游戏上。 |
| 自动存档 | 全局开关在设置里。这一款可以单独覆盖：`osctl asave set "<ROM 路径>" 0|1|2|3` 写 `game-asave.txt`。0 都关，1 只在退出时存，2 只在启动时读，3 都开。没有记录就沿用全局。不删存档。`GET /api/asave?rom=` 读同一份文件。 |
| 过扫描 | 这一页没有这一行。`osctl crop set "<ROM 路径>" 0|1` 把 RetroArch 的 `video_crop_overscan` 记在 `game-crop.txt`。0 保留整幅，1 裁掉边缘。下次启动由 `play.sh` 传进去。不改画面比例。`GET /api/crop?rom=` 读同一份文件。这不会画在游戏上。 |
| 音频延迟 | 这一页没有这一行。`osctl latency set "<ROM 路径>" 32|64|96|128` 把 RetroArch 的 `audio_latency` 记在 `game-latency.txt`，单位是毫秒。下次启动由 `play.sh` 传进去。不改音量和静音。`GET /api/latency?rom=` 读同一份文件。这不会画在游戏上。 |
| 垂直同步 | 这一页没有这一行。`osctl vsync set "<ROM 路径>" 0|1` 把 RetroArch 的 `video_vsync` 记在 `game-vsync.txt`。0 是关闭，1 是打开。下次启动由 `play.sh` 传进去。不改过扫描和音频延迟。`GET /api/vsync?rom=` 读同一份文件。这不会画在游戏上。 |
| 音频同步 | 这一页没有这一行。`osctl audsync set "<ROM 路径>" 0|1` 把 RetroArch 的 `audio_sync` 记在 `game-audsync.txt`。0 是关闭，1 是打开。下次启动由 `play.sh` 传进去。不改音频延迟和垂直同步。`GET /api/audsync?rom=` 读同一份文件。这不会画在游戏上。 |
| 黑帧插入 | 这一页没有这一行。`osctl bfi set "<ROM 路径>" 0|1` 把 RetroArch 的 `video_black_frame_insertion` 记在 `game-bfi.txt`。0 是关闭，1 是在两帧之间插一帧黑。下次启动由 `play.sh` 传进去。不改垂直同步和音频同步。`GET /api/bfi?rom=` 读同一份文件。这不会画在游戏上。 |
| 回溯步长 | 这一页没有这一行。`osctl rstep set "<ROM 路径>" 1|2|4|6|8` 把 RetroArch 的 `rewind_granularity` 记在 `game-rstep.txt`，单位是帧。下次启动由 `play.sh` 传进去。不改回溯开关。`GET /api/rstep?rom=` 读同一份文件。这不会画在游戏上。 |
| 快进跳帧 | 这一页没有这一行。`osctl ffskip set "<ROM 路径>" 0|1` 把 RetroArch 的 `fastforward_frameskip` 记在 `game-ffskip.txt`。0 是不跳帧，1 是快进时跳帧。下次启动由 `play.sh` 传进去。不改快进倍数。`GET /api/ffskip?rom=` 读同一份文件。这不会画在游戏上。 |
| 硬同步 | 这一页没有这一行。`osctl hsync set "<ROM 路径>" 0|1|2|3` 把 RetroArch 的硬同步记在 `game-hsync.txt`。0 是关闭，1–3 是同步几帧。下次启动由 `play.sh` 传进去。不改垂直同步。`GET /api/hsync?rom=` 读同一份文件。这不会画在游戏上。 |
| 采样率 | 这一页没有这一行。`osctl arate set "<ROM 路径>" 44100|48000` 把 RetroArch 的 `audio_out_rate` 记在 `game-arate.txt`。下次启动由 `play.sh` 传进去。不改延迟、音量、静音和音频同步。`GET /api/arate?rom=` 读同一份文件。这不会画在游戏上。 |
| 交换链 | 这一页没有这一行。`osctl chain set "<ROM 路径>" 2|3` 把 RetroArch 的 `video_max_swapchain_images` 记在 `game-chain.txt`。2 延迟更低，3 更顺。下次启动由 `play.sh` 传进去。不改垂直同步和硬同步。`GET /api/chain?rom=` 读同一份文件。这不会画在游戏上。 |
| 存档槽递增 | 这一页没有这一行。`osctl sindex set "<ROM 路径>" 0|1` 把 RetroArch 的 `savestate_auto_index` 记在 `game-sindex.txt`。0 停在当前槽，1 每次存档后进下一槽。不改自动存档和启动续玩，不删存档。`GET /api/sindex?rom=` 读同一份文件。 |
| 时序容差 | 这一页没有这一行。`osctl skew set "<ROM 路径>" 0|2|5|10` 把 RetroArch 的 `audio_max_timing_skew` 记在 `game-skew.txt`。0 是 0.00，2 是 0.02，5 是 0.05，10 是 0.10。不改延迟、采样率和音频同步。`GET /api/skew?rom=` 读同一份文件。 |
| 记忆间隔 | 这一页没有这一行。`osctl sram set "<ROM 路径>" 0|10|30|60|300` 把 RetroArch 的 `autosave_interval` 记在 `game-sram.txt`，单位是秒。0 也会记下，表示不按定时器写入卡带记忆。不改即时存档，不删存档。`GET /api/sram?rom=` 读同一份文件。 |
| 交换间隔 | 这一页没有这一行。`osctl vswap set "<ROM 路径>" 1|2|3|4` 把 RetroArch 的 `video_swap_interval` 记在 `game-vswap.txt`。1 每次刷新换一帧。不改垂直同步、硬同步和交换链张数。`GET /api/vswap?rom=` 读同一份文件。 |
| 输入轮询 | 这一页没有这一行。`osctl ipoll set "<ROM 路径>" 0|1|2` 把 RetroArch 的 `input_poll_type_behavior` 记在 `game-ipoll.txt`。0 提前，1 正常，2 延后。不改帧延迟、提前运行和硬同步。`GET /api/ipoll?rom=` 读同一份文件。 |
| 回溯缓冲 | 这一页没有这一行。`osctl rbuf set "<ROM 路径>" 10|20|50|100` 把 RetroArch 的 `rewind_buffer_size` 记在 `game-rbuf.txt`，单位是兆字节。不改回溯开关和步长。`GET /api/rbuf?rom=` 读同一份文件。 |
| 重采样 | 这一页没有这一行。`osctl resamp set "<ROM 路径>" 0|1` 把 RetroArch 的 `audio_resampler` 记在 `game-resamp.txt`。0 是 sinc，1 是 nearest。不改延迟、采样率、音频同步、音量和静音。`GET /api/resamp?rom=` 读同一份文件。 |
| 最大帧延迟 | 这一页没有这一行。`osctl mlat set "<ROM 路径>" 1|2|3` 把 RetroArch 的 `video_max_frame_latency` 记在 `game-mlat.txt`。1 队列最短。不改垂直同步、硬同步、交换间隔、交换链和帧延迟。`GET /api/mlat?rom=` 读同一份文件。 |
| 连发间隔 | 这一页没有这一行。`osctl tper set "<ROM 路径>" 2|4|6|8|10` 把 RetroArch 的 `input_turbo_period` 记在 `game-tper.txt`，单位是帧。不改连发模式，不绑定连发键。`GET /api/tper?rom=` 读同一份文件。 |
| 动态码率 | 这一页没有这一行。`osctl rctl set "<ROM 路径>" 0|1` 把 RetroArch 的 `audio_rate_control` 记在 `game-rctl.txt`。0 关，1 开。不改音频同步、延迟、采样率、重采样、时序容差、音量和静音。`GET /api/rctl?rom=` 读同一份文件。 |
| 自动帧延迟 | 这一页没有这一行。`osctl fdauto set "<ROM 路径>" 0|1` 把 RetroArch 的 `video_frame_delay_auto` 记在 `game-fdauto.txt`。0 关，1 开。不改手动帧延迟、最大帧延迟、提前运行和硬同步。`GET /api/fdauto?rom=` 读同一份文件。 |
| 连发模式 | 这一页没有这一行。`osctl tmode set "<ROM 路径>" 0|1|2` 把 RetroArch 的 `input_turbo_mode` 记在 `game-tmode.txt`。0 按住，1 单键，2 切换。不改连发间隔，不绑定连发键。`GET /api/tmode?rom=` 读同一份文件。 |
| 存档 | `.stateN` 槽位。RetroArch 写过缩略图的话，这里能看到时间和图。`osctl saves "<ROM 路径>"` 和 `GET /api/saves?stem=` 列出同一批槽位。0 是 `.state`，10 是自动存档。网页不下载存档。 |
| 合集 | 把这个 ROM 加入或移出合集。 |
| 收藏 | 标星。设置里可以只显示收藏。 |
| 隐藏 | 把这款从游戏列表、最近和合集里拿掉。文件还在。应用 → 已隐藏 可以放回。目录浏览仍能打开。`osctl hide` 是同一份列表。 |

在这一页按 **Y** 打开详情：简介、开发者，以及本地截图（`gamelist.xml`、旁边的 `.txt`，或 `media/screenshots` / `Imgs` 里的图）。详情页按 **L** 播放视频预览（`<video>` 地址或 `media/videos/<名字>.mp4`），需要系统里有 mpv 或 ffplay。

## 搜索

**Y** 打开屏幕键盘。匹配标题、拼音首字母、全拼，以及内置英文别名。边打边出结果。结果上按 **A** 启动，**B** 回到列表。隐藏的游戏不会出现，和游戏列表一样。打开**只显示收藏**时，搜索只返回收藏。目录浏览仍能打开隐藏的文件。

## 没有游戏时

没有挂上 `Roms/` 时，主页会说明，并列出它找过的路径。没有游戏库不会把启动器弄崩溃。建好 `Roms/<机种>/` 之后，`osctl frontend restart` 或重启即可。
