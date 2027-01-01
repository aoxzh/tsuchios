# 游戏列表

开机后最先进入的就是游戏列表：顶部是可横向滚动的栏目条，左侧是游戏列表，右侧展示当前游戏的封面、机种、字母分组与游玩统计。

```text
┌────────────────────────────────────────────┐
│  时钟                                电量  │
│  [最近] [合集] [FC] [GBA] [PS] ...         │
│  ┌──────────────────┐  ┌─────────────────┐ │
│  │  1942            │  │                 │ │
│  │  马里奥          │  │      封面       │ │
│  │ > 魂斗罗         │  │                 │ │
│  │                  │  │ FC · H · 12/80  │ │
│  └──────────────────┘  └─────────────────┘ │
│ [A] 开始  [Y] 搜索  [L/R] 栏目  [L2/R2] A-Z│
└────────────────────────────────────────────┘
```

机种名称与计数之间的字母表示当前游戏所属的字母分组（对应 `osctl ui state` 中的 `"letter"` 字段）。中文标题按拼音首字母分组，例如 `马里奥` 归入 **M**，`魂斗罗` 归入 **H**；搜索时依然可以用英文别名（如 `contra`）搜到，但列表分组以实际显示的标题为准。如果某个游戏没有配套封面，右侧会保持留白；可以通过 `osctl sidecar` 快速查出缺少 `Imgs/<游戏名>.png` 封面的 ROM。

## 顶部栏目

按 **L1 / R1** 切换栏目，依次排列为：

1. **最近**：至少玩过一款游戏后自动出现，按最近游玩顺序倒序排列。
2. **自定义合集**：最多支持 8 个自建合集。
3. **机种**：每个包含 ROM 的机种目录都会生成一个对应图标。

「最近」记录的是实际游玩历史；如果你想按文件拷贝时间查看最新加入的游戏，请前往 **应用 → 最近加入**，或运行 `osctl added`。

## 列表按键

| 按键 | 功能 |
|---|---|
| 上 / 下 | 上下移动一行（长按连发） |
| 左 / 右 | 上下翻页（每次 10 行） |
| **L2 / R2** | 跳转到上一个 / 下一个字母分组（长按连发） |
| A | 启动游戏 |
| X | 打开[游戏选项](#options)（核心、存档槽、合集、收藏、隐藏） |
| Y | 搜索（支持标题、拼音首字母、全拼与英文别名） |
| B | 打开[应用宫格](apps.md) |
| SELECT | 在当前列表中随机挑选一款游戏 |
| START | 打开[设置](settings.md) |

### 字母快速跳转

在默认按名称排序（**设置 → 外观 → 排序 → 名称**）下，游戏分为以下几组：

- **A–Z**：不区分大小写，自动忽略 `(USA)`、`[!]` 等地区和版本标记。
- **中文标题**：按拼音首字母归类（如 `马里奥` → **M**，`超级马里奥` → **C**）。
- **#**：数字或符号开头的标题（如 `1942`），排在 **Z** 之后。

如果开启了 **显示文件名**（`osctl settings set show_file 1`），列表显示与名称排序会以原始文件名为准，但搜索仍同时匹配清洗后的标题。

在远程控制时，可以直接运行 `osctl ui letter M`（或 `#`）跳到指定字母分组；即使当时停在其他页面，命令也会自动切回游戏列表并定位，不会误启动游戏：

```sh
osctl ui key r2
osctl ui letter M
osctl ui state
```

## 游戏选项 {#options}

选中任意游戏按 **X** 打开游戏选项页：

| 选项 | 说明 |
|---|---|
| **开始游戏** | 启动游戏；若开启了 **启动前确认** 会先弹出确认框（`osctl launch` 仍直接启动）。下方若指定了存档槽，则会从该槽位直接续玩。PS、PCE CD、Sega CD、Saturn、3DO、PCFX、NeoCD、NDS 等需要 BIOS 的机种若缺固件，此行会以高亮色提醒，但不会阻止启动（可用 `osctl bios` 查看详细列表）。 |
| **核心** | 按左/右键为该游戏单独指定 libretro 核心（保存在 `game-cores.txt`，由 `play.sh` 与 `osctl overrides` 读取）。同目录下的 `.ips`/`.bps` 补丁和 `.cht` 金手指文件可用 `osctl patches` 和 `osctl cheats` 查看。 |
| **存档槽位** | 左/右切换 `.stateN` 槽位；若 RetroArch 生成过缩略图，可同时预览画面与保存时间（`0` 对应 `.state`，`10` 对应自动存档）。按 **A** 打开存档管理：预览、启动、删除，或把某一槽恢复到槽 0。也支持通过 `osctl saves "<ROM路径>"` 查询，以及 `osctl saves delete` / `osctl saves copy`。 |
| **合集** | 将该游戏加入或移出自定义合集。 |
| **收藏** | 标星收藏，便于在开启「只显示收藏」后快速筛选。 |
| **隐藏** | 从游戏列表、最近游玩、合集和搜索中隐藏该游戏，不会删除 ROM 文件。随时可在 **应用 → 已隐藏** 中恢复（对应 `osctl hide`）。 |

在游戏选项页按 **Y** 可打开 **游戏详情**，查看简介、开发商、发行日期及本地截图（读取自 `gamelist.xml`、同级 `.txt` 或 `media/screenshots`/`Imgs`）。在详情页按 **L** 可播放视频预览（需配置 `<video>` 或放入 `media/videos/<游戏名>.mp4`，且系统装有 `mpv` 或 `ffplay`）。

### 单游戏 RetroArch 参数覆盖（`osctl`）

为了保持掌机界面清爽，更细粒度的单游戏 RetroArch 调参通过 `osctl` 管理，格式统一为 `osctl <子命令> set "<ROM路径>" <数值>` 和 `osctl <子命令> clear "<ROM路径>"`。配置保存在 `/data/tsuchi/game-*.txt`，由 `play.sh` 在下次启动游戏时自动传入，同时提供只读查询接口 `GET /api/<子命令>?rom=`：

| 子命令 | 作用与可选值 | 对应 RetroArch 配置 / 文件 |
|---|---|---|
| `gov` | CPU 性能模式：`0` 省电、`1` 均衡、`2` 性能 | 内核 governor（`game-gov.txt`） |
| `vthread` | 多线程渲染：`0` 关、`1` 开 | `video_threaded`（`game-thread.txt`） |
| `iscale` | 整数缩放：`0` 关、`1` 开 | `video_scale_integer`（`game-scale.txt`） |
| `vsmooth` | 画面平滑：`0` 锐利像素、`1` 双线性滤波 | `video_smooth`（`game-smooth.txt`） |
| `aspect` | 画面比例：`0` 4:3、`1` 16:9、`5` 1:1、`22` 核心默认 | `aspect_ratio_index`（`game-aspect.txt`） |
| `rotate` | 画面旋转：`0` 不转、`1` 90°、`2` 180°、`3` 270° | `video_rotation`（`game-rotate.txt`） |
| `crop` | 裁切过扫描：`0` 保留整幅、`1` 裁切边缘 | `video_crop_overscan`（`game-crop.txt`） |
| `vsync` | 垂直同步：`0` 关、`1` 开 | `video_vsync`（`game-vsync.txt`） |
| `hsync` | GPU 硬同步：`0` 关、`1–3` 帧 | 硬同步（`game-hsync.txt`） |
| `bfi` | 黑帧插入：`0` 关、`1` 开 | `video_black_frame_insertion`（`game-bfi.txt`） |
| `chain` | 交换链张数：`2` 低延迟、`3` 更流畅 | `video_max_swapchain_images`（`game-chain.txt`） |
| `vswap` | 交换间隔：`1–4` 次刷新换一帧 | `video_swap_interval`（`game-vswap.txt`） |
| `mlat` | 最大帧延迟：`1–3` | `video_max_frame_latency`（`game-mlat.txt`） |
| `ahead` | 提前运行（Run-ahead）：`0` 关、`1–4` 帧（单核心实例） | 提前运行（`game-ahead.txt`） |
| `fdelay` | 手动帧延迟：`0–8` 毫秒 | `video_frame_delay`（`game-delay.txt`） |
| `fdauto` | 自动帧延迟：`0` 关、`1` 开 | `video_frame_delay_auto`（`game-fdauto.txt`） |
| `ipoll` | 输入轮询时机：`0` 提前、`1` 正常、`2` 延后 | `input_poll_type_behavior`（`game-ipoll.txt`） |
| `tper` | 连发间隔：`2\|4\|6\|8\|10` 帧 | `input_turbo_period`（`game-tper.txt`） |
| `tmode` | 连发模式：`0` 按住、`1` 单键、`2` 切换 | `input_turbo_mode`（`game-tmode.txt`） |
| `amute` | 音频静音：`0` 正常、`1` 静音 | `audio_mute`（`game-mute.txt`） |
| `gvol` | 音频增益偏移：`-12..12` dB | `audio_volume`（`game-vol.txt`） |
| `latency` | 音频延迟：`32\|64\|96\|128` 毫秒 | `audio_latency`（`game-latency.txt`） |
| `audsync` | 音频同步：`0` 关、`1` 开 | `audio_sync`（`game-audsync.txt`） |
| `arate` | 输出采样率：`44100\|48000` Hz | `audio_out_rate`（`game-arate.txt`） |
| `resamp` | 重采样算法：`0` sinc、`1` nearest | `audio_resampler`（`game-resamp.txt`） |
| `skew` | 最大时序容差：`0\|2\|5\|10`（0.00–0.10） | `audio_max_timing_skew`（`game-skew.txt`） |
| `rctl` | 动态码率控制：`0` 关、`1` 开 | `audio_rate_control`（`game-rctl.txt`） |
| `rewind` | 游戏回溯：`0` 关、`1` 开 | `rewind_enable`（`game-rewind.txt`） |
| `rstep` | 回溯步长：`1\|2\|4\|6\|8` 帧 | `rewind_granularity`（`game-rstep.txt`） |
| `rbuf` | 回溯缓冲区：`10\|20\|50\|100` MB | `rewind_buffer_size`（`game-rbuf.txt`） |
| `ffwd` | 快进倍速上限：`0` 不限速、`2–5` 倍 | `fastforward_ratio`（`game-ffwd.txt`） |
| `ffskip` | 快进跳帧：`0` 不跳帧、`1` 跳帧 | `fastforward_frameskip`（`game-ffskip.txt`） |
| `asave` | 自动存档覆盖：`0` 全关、`1` 仅退出存、`2` 仅启动读、`3` 全开 | 自动存档（`game-asave.txt`） |
| `sindex` | 存档槽自动递增：`0` 关、`1` 开 | `savestate_auto_index`（`game-sindex.txt`） |
| `sram` | 卡带记忆定时写入：`0\|10\|30\|60\|300` 秒 | `autosave_interval`（`game-sram.txt`） |

## 搜索

在游戏列表按 **Y** 呼出屏幕键盘，输入时结果会实时刷新，同时匹配游戏标题、拼音首字母、全拼以及内置英文别名。已隐藏的游戏不会出现在搜索结果中；开启 **只显示收藏** 时，搜索也仅返回收藏项。

## 还没有放游戏时

如果系统尚未检测到 `Roms/` 目录，主界面会直接给出提示并列出已扫描的路径，不会出现报错或闪退。按 `Roms/<机种>/` 放好 ROM 后，重启或运行 `osctl frontend restart` 即可载入游戏库。
