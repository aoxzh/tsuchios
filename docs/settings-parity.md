# 设置与电源：对照原厂和 muOS（2026-11-22）

这份文档记录「原厂 RG CubeXX 系统、muOS、TsuchiOS 各自提供哪些设置」，以及我们
每一项是照着谁的代码做的。结论都来自源码或公开资料，没有凭记忆写。

## 资料来源

| 来源 | 读了什么 | 可信度 |
|---|---|---|
| muOS 源码 `MustardOS/internal`（`git clone --depth 1`，2026-11-22） | `device/rgcubexx-h/config/*`（这台机器的硬件路径）、`script/system/suspend.sh`（休眠）、`script/device/hdmi.sh` + `script/var/display.sh`（HDMI）、`script/var/governor.sh`（CPU）、`device/rgcubexx-h/control/retroarch.device.cfg`（游戏热键） | 高：同一颗 SoC、同一个原厂内核 |
| muOS 源码 `MustardOS/frontend` | `module/muxpower.c` `muxtweakgen.c` `muxtweakadv.c` `muxhdmi.c` `muxrtc.c` `muxdanger.c` `muxgov.c`（设置项清单）、`module/murgb.c`（RGB 灯串口协议）、`module/muhotkey.c`（电源键短按 / 长按） | 高 |
| PortMaster 源码 `PortsMaster/PortMaster-GUI` | `PortMaster/control.txt`、`mod_*.txt`、`trimui/*`（各系统怎么接 PortMaster） | 高 |
| RetroGameCorps《Anbernic RG35XX Family Starter Guide》 | 原厂系统的设置入口、游戏内热键表 | 中：同系列（H700）的原厂系统，不是专门讲 CubeXX |
| GBAtemp 的 RG CubeXX 评测 | 网页返回 403，没读到正文；搜索摘要提到「原厂默认没开休眠」「有时唤醒失败」 | 低，仅作参考 |
| 原厂固件本身 | 我们的 `stock-harvest.tar` 只抽了运行库，**不含原厂菜单程序**，所以没法直接读原厂设置页 | — |

**原厂菜单没能逐项核对**：这需要原厂镜像里的菜单程序（几个 GB 的镜像），以后要做可以用
`tools/stock/make_runtime.sh` 同样的挂载方法去读。下面原厂一栏里标「?」的就是没核实的。

## 对照表

✅ 有　◐ 部分　✗ 没有　? 没核实

| 设置 | 原厂 | muOS | TsuchiOS（本轮之后） | 我们的实现照着谁 |
|---|---|---|---|---|
| 电源键短按 = 休眠 | ◐（快速关机 app 打开后才有） | ✅ | ✅ 可选：休眠 / 电源菜单 / 无动作 | muOS `suspend.sh` |
| 长按电源键 = 电源菜单 | ? | ✅（`POWER_LONG`） | ✅ 1 秒；游戏中先即时存档再退出 | muOS `muhotkey.c` |
| 自动熄屏 / 自动休眠 | ? | ✅（`idle.display` / `idle.sleep`） | ✅ 1–30 分钟 / 3–60 分钟 | muOS `muxpower` |
| 休眠 N 小时后自动关机 | ✗ | ✅（RTC 闹钟） | ✅ 1–48 小时 | muOS `suspend.sh` 的 `wakealarm` |
| 亮度 / 音量 | ✅ | ✅ | ✅（游戏中 MENU+音量 调亮度、音量键调音量） | 原厂热键表 |
| 界面音效 | ? | ✅ | ✅ 设置 → 显示与声音 → 界面音效，或 `osctl settings set ui_sound 0\|1`。1 播放启动器按键音，0 安静。不改游戏声音。`GET /api/status` 带 `ui_sound` | 自己做 |
| 显示文件名 | ? | ✅ | ✅ 设置 → 外观 → 显示文件名，或 `osctl settings set show_file 0\|1`。1 显示文件名，0 显示清洗后的标题。搜索仍用清洗后的标题。`GET /api/status` 带 `show_file` | 自己做 |
| 启动前确认 | ? | ✅ | ✅ 设置 → 游戏 → 启动前确认，或 `osctl settings set confirm_launch 0\|1`。1 时列表、搜索、目录和游戏选项会先问。默认关，默认按钮是取消。`osctl launch` 直接启动。`GET /api/status` 带 `confirm_launch` | 自己做 |
| 开机进入上次游戏 | ? | ✅ | ✅ 设置 → 游戏 → 开机进入上次游戏，或 `osctl settings set boot_last 0\|1`。默认关。1 时重新开机后启动器第一次起来打开上次玩的 ROM。隐藏的或卡上没有的会跳过。退出游戏回到启动器，不会再自动打开。`GET /api/status` 带 `boot_last`。这不是游戏画面上的叠加层 | GarlicOS / MinUI 的开机续玩；默认关是为了保住快速开机 |
| 截图列表 | ? | ✅ | ✅ `osctl shots` 和 `GET /api/shots` 列出 `/mnt/sdcard/tsuchi/screenshots` 里的 png/jpg/bmp，新的在前。不返回图片内容。`osctl shot` 仍是截一张图 | 自己做 |
| 机种数量 | ? | ✅ | ✅ `osctl counts` 和 `GET /api/counts` 按机种文件夹汇总 ROM 数量，同名目录加在一起。不启动游戏 | 自己做 |
| 色温 | ? | ✅（-255…255） | ✅ | muOS `screen/colour` 路径 |
| RGB 灯 | ✅（CubeXX 有灯） | ✅ | ✅ 关 / 跟随主题 / 6 种颜色 + 亮度 | muOS `murgb.c` 串口协议 |
| 震动反馈 | ? | ✅ | ✅（休眠、电源菜单时） | muOS `board/rumble` 路径 |
| CPU 性能模式 | ✅（自动 / 高性能，RG Cube 资料） | ✅（多档 governor） | ✅ 省电 / 均衡 / 性能。单款游戏可用 `osctl gov set` 覆盖，写在 `game-gov.txt`，`play.sh` 启动时应用 | muOS `governor.sh` |
| 单游戏整数缩放 | ? | ? | ✅ `osctl iscale set <rom> 0|1` 写 `game-scale.txt`。下次启动追加 RetroArch `video_scale_integer`。没有记录就沿用 RetroArch 自己的设置。不在画面上画电量或时钟 | 和 `video_threaded` 同一条追加配置 |
| 单游戏静音 | ? | ? | ✅ `osctl amute set <rom> 0|1` 写 `game-mute.txt`。1 是静音。下次启动追加 RetroArch `audio_mute`。没有记录就沿用 RetroArch 自己的设置。不在画面上画 | 和 `video_threaded` 同一条追加配置 |
| 单游戏平滑 | ? | ? | ✅ `osctl vsmooth set <rom> 0|1` 写 `game-smooth.txt`。0 是锐利像素，1 是 RetroArch `video_smooth`。没有记录就沿用 RetroArch 自己的设置。不在画面上画 | 和 `video_threaded` 同一条追加配置 |
| 单游戏回溯 | ? | ? | ✅ `osctl rewind set <rom> 0|1` 写 `game-rewind.txt`。0 关闭，1 是 RetroArch `rewind_enable`。没有记录就沿用 RetroArch 自己的设置。不在画面上画 | 和 `video_threaded` 同一条追加配置 |
| 单游戏快进 | ? | ? | ✅ `osctl ffwd set <rom> 0|2|3|4|5` 写 `game-ffwd.txt`。0 是不限速，2–5 是 RetroArch `fastforward_ratio` 的倍数。1 不接受。按住快进时才用这个上限，开局不会自动加速。没有记录就沿用 RetroArch 自己的设置。不在画面上画 | 和 `video_threaded` 同一条追加配置 |
| 单游戏音量 | ? | ? | ✅ `osctl gvol set <rom> <-12..12>` 写 `game-vol.txt`。单位是分贝，下次启动追加 RetroArch `audio_volume`。0 也会记下，和没有记录不同。超出 -12..12 不接受。不改启动器音量，不在画面上画 | 和 `video_threaded` 同一条追加配置 |
| 单游戏画面比例 | ? | ? | ✅ `osctl aspect set <rom> 0|1|5|22` 写 `game-aspect.txt`。0 是 4:3，1 是 16:9，5 是 1:1，22 是核心自己的比例，对应 RetroArch `aspect_ratio_index`。其他数字不接受。不改整数缩放，不在画面上画 | 和 `video_threaded` 同一条追加配置 |
| 单游戏旋转 | ? | ? | ✅ `osctl rotate set <rom> 0|1|2|3` 写 `game-rotate.txt`。0 不转，1 是顺时针 90 度，2 是 180 度，3 是 270 度，对应 RetroArch `video_rotation`。其他数字不接受。不改画面比例，不在画面上画 | 和 `video_threaded` 同一条追加配置 |
| 单游戏提前运行 | ? | ? | ✅ `osctl ahead set <rom> 0|1|2|3|4` 写 `game-ahead.txt`。0 关闭 RetroArch `run_ahead_enabled`，1–4 打开并设置 `run_ahead_frames`。不写第二核心实例。其他数字不接受。不在画面上画 | 和 `video_threaded` 同一条追加配置 |
| 单游戏帧延迟 | ? | ? | ✅ `osctl fdelay set <rom> 0..8` 写 `game-delay.txt`。单位是毫秒，对应 RetroArch `video_frame_delay`。0 也会记下。9 及以上不接受。不改提前运行，不在画面上画 | 和 `video_threaded` 同一条追加配置 |
| 单游戏自动存档 | ? | ? | ✅ `osctl asave set <rom> 0|1|2|3` 写 `game-asave.txt`。0 关闭自动存档和启动续玩，1 只存，2 只读，3 都开。下次启动盖过设置里的全局开关。没有记录就沿用全局。不删存档，不在画面上画 | 和 `video_threaded` 同一条追加配置 |
| 单游戏过扫描 | ? | ? | ✅ `osctl crop set <rom> 0|1` 写 `game-crop.txt`。0 保留整幅画面，1 是 RetroArch `video_crop_overscan`。其他数字不接受。不改画面比例，不在画面上画 | 和 `video_threaded` 同一条追加配置 |
| 单游戏音频延迟 | ? | ? | ✅ `osctl latency set <rom> 32|64|96|128` 写 `game-latency.txt`。单位是毫秒，对应 RetroArch `audio_latency`。其他数字不接受。不改音量和静音，不在画面上画 | 和 `video_threaded` 同一条追加配置 |
| 单游戏垂直同步 | ? | ? | ✅ `osctl vsync set <rom> 0|1` 写 `game-vsync.txt`。0 关闭 RetroArch `video_vsync`，1 打开。其他数字不接受。不改过扫描和音频延迟，不在画面上画 | 和 `video_threaded` 同一条追加配置 |
| 单游戏音频同步 | ? | ? | ✅ `osctl audsync set <rom> 0|1` 写 `game-audsync.txt`。0 关闭 RetroArch `audio_sync`，1 打开。其他数字不接受。不改音频延迟和垂直同步，不在画面上画 | 和 `video_threaded` 同一条追加配置 |
| 单游戏黑帧插入 | ? | ? | ✅ `osctl bfi set <rom> 0|1` 写 `game-bfi.txt`。0 关闭 RetroArch `video_black_frame_insertion`，1 在两帧之间插一帧黑。其他数字不接受。不改垂直同步和音频同步，不在画面上画 | 和 `video_threaded` 同一条追加配置 |
| 单游戏回溯步长 | ? | ? | ✅ `osctl rstep set <rom> 1|2|4|6|8` 写 `game-rstep.txt`。单位是帧，对应 RetroArch `rewind_granularity`。其他数字不接受。不改回溯开关，不在画面上画 | 和 `video_threaded` 同一条追加配置 |
| 单游戏快进跳帧 | ? | ? | ✅ `osctl ffskip set <rom> 0|1` 写 `game-ffskip.txt`。0 关闭 RetroArch `fastforward_frameskip`，1 快进时跳帧。其他数字不接受。不改快进倍数，不在画面上画 | 和 `video_threaded` 同一条追加配置 |
| 单游戏硬同步 | ? | ? | ✅ `osctl hsync set <rom> 0|1|2|3` 写 `game-hsync.txt`。0 关闭 RetroArch `video_hard_sync`，1–3 打开并设置 `video_hard_sync_frames`。其他数字不接受。不改垂直同步，不在画面上画 | 和 `video_threaded` 同一条追加配置 |
| 单游戏采样率 | ? | ? | ✅ `osctl arate set <rom> 44100|48000` 写 `game-arate.txt`。对应 RetroArch `audio_out_rate`。其他数字不接受。不改延迟、音量、静音和音频同步，不在画面上画 | 和 `video_threaded` 同一条追加配置 |
| 单游戏交换链 | ? | ? | ✅ `osctl chain set <rom> 2|3` 写 `game-chain.txt`。对应 RetroArch `video_max_swapchain_images`。2 延迟更低，3 更顺。其他数字不接受。不改垂直同步和硬同步，不在画面上画 | 和 `video_threaded` 同一条追加配置 |
| 单游戏存档槽递增 | ? | ? | ✅ `osctl sindex set <rom> 0|1` 写 `game-sindex.txt`。0 停在当前槽，1 是 RetroArch `savestate_auto_index`。其他数字不接受。不改自动存档和启动续玩，不删存档，不在画面上画 | 和 `video_threaded` 同一条追加配置 |
| 单游戏时序容差 | ? | ? | ✅ `osctl skew set <rom> 0|2|5|10` 写 `game-skew.txt`。百分数对应 RetroArch `audio_max_timing_skew`：0 是 0.00，2 是 0.02，5 是 0.05，10 是 0.10。其他数字不接受。不改延迟、采样率和音频同步，不在画面上画 | 和 `video_threaded` 同一条追加配置 |
| 单游戏记忆间隔 | ? | ? | ✅ `osctl sram set <rom> 0|10|30|60|300` 写 `game-sram.txt`。单位是秒，对应 RetroArch `autosave_interval`。0 也会记下，表示不按定时器写入卡带记忆。其他数字不接受。不改即时存档的自动存、启动续玩和槽位递增，不删存档，不在画面上画 | 和 `video_threaded` 同一条追加配置 |
| 单游戏交换间隔 | ? | ? | ✅ `osctl vswap set <rom> 1|2|3|4` 写 `game-vswap.txt`。对应 RetroArch `video_swap_interval`。1 每次刷新换一帧，2、3、4 隔那么多次。其他数字不接受。不改垂直同步、硬同步和交换链张数，不在画面上画 | 和 `video_threaded` 同一条追加配置 |
| 单游戏输入轮询 | ? | ? | ✅ `osctl ipoll set <rom> 0|1|2` 写 `game-ipoll.txt`。0 提前，1 正常，2 延后，对应 RetroArch `input_poll_type_behavior`。其他数字不接受。不改帧延迟、提前运行和硬同步，不在画面上画 | 和 `video_threaded` 同一条追加配置 |
| 单游戏回溯缓冲 | ? | ? | ✅ `osctl rbuf set <rom> 10|20|50|100` 写 `game-rbuf.txt`。单位是兆字节，对应 RetroArch `rewind_buffer_size`。其他数字不接受。不改回溯开关和回溯步长，不在画面上画 | 和 `video_threaded` 同一条追加配置 |
| 单游戏重采样 | ? | ? | ✅ `osctl resamp set <rom> 0|1` 写 `game-resamp.txt`。0 是 sinc，1 是 nearest，对应 RetroArch `audio_resampler`。其他数字不接受。不改延迟、采样率、音频同步、音量和静音，不在画面上画 | 和 `video_threaded` 同一条追加配置 |
| 单游戏最大帧延迟 | ? | ? | ✅ `osctl mlat set <rom> 1|2|3` 写 `game-mlat.txt`。对应 RetroArch `video_max_frame_latency`。1 队列最短，3 等更久。其他数字不接受。不改垂直同步、硬同步、交换间隔、交换链和帧延迟，不在画面上画 | 和 `video_threaded` 同一条追加配置 |
| 单游戏连发间隔 | ? | ? | ✅ `osctl tper set <rom> 2|4|6|8|10` 写 `game-tper.txt`。单位是帧，对应 RetroArch `input_turbo_period`。其他数字不接受。不改连发模式，不绑定连发键，不在画面上画 | 和 `video_threaded` 同一条追加配置 |
| 单游戏动态码率 | ? | ? | ✅ `osctl rctl set <rom> 0|1` 写 `game-rctl.txt`。0 关闭，1 打开 RetroArch `audio_rate_control`。其他数字不接受。不改音频同步、延迟、采样率、重采样、时序容差、音量和静音，不在画面上画 | 和 `video_threaded` 同一条追加配置 |
| 单游戏自动帧延迟 | ? | ? | ✅ `osctl fdauto set <rom> 0|1` 写 `game-fdauto.txt`。0 关闭，1 打开 RetroArch `video_frame_delay_auto`。其他数字不接受。不改手动帧延迟、最大帧延迟、提前运行和硬同步，不在画面上画 | 和 `video_threaded` 同一条追加配置 |
| 单游戏连发模式 | ? | ? | ✅ `osctl tmode set <rom> 0|1|2` 写 `game-tmode.txt`。0 按住，1 单键，2 切换，对应 RetroArch `input_turbo_mode`。其他数字不接受。不改连发间隔，不绑定连发键，不在画面上画 | 和 `video_threaded` 同一条追加配置 |
| A/B 对调、X/Y 对调 | ? | ✅ | ✅ 界面和游戏同时生效 | muOS `swap_abxy.sh` 的思路 |
| 按键映射 | ✗ | ✅ | ✅ 10 个键任意对应 | 写进 RetroArch override |
| 游戏热键自定义 | ✗（固定表） | ✅ | ✅ 7 项，默认值 = 原厂热键表 | 原厂表 + muOS 设备配置 |
| 游戏列表按字母跳 | ? | ✅ | ✅ L2 上一字母、R2 下一字母；名称排序按拼音分组。L1/R1 仍是切栏目。以前 L2 和 L1 做同一件事 | 自己做 |
| 维护任务 | ? | ✅ Task Toolkit | ✅ 应用 → 维护：检查配置、清扫描缓存、清主题目录缓存、剩余空间（只报告）、清除游玩记录（界面先确认；网页不能做）、重新扫描。不删 ROM/存档 | 自己做 |
| 局域网状态页 | ? | ✅ Web Services | ✅ `osctl web on` / 应用 → 网页状态，端口 8765，无密码。状态、最近记录、合集名、`/library` 文件夹列表（可按名字过滤，游戏文件标 game）。以及三项维护。不能从网页启动游戏、重启或删存档 | 自己做 |
| 按文件夹浏览 | ? | ✅ | ✅ 应用 → 目录可启动子文件夹里的 ROM。`osctl games` 列出下面两层。设置 → 扫描子目录（默认关，`scan_nested`）让游戏列表也收录下面两层，下次启动生效 | 自己做 |
| BIOS 检查 | ? | ✅ | ✅ 应用 → 固件检查，或关于页按 Y。游戏选项对当前机种标红。`osctl bios`、`osctl ui screen bios` 和 `GET /api/bios` 列出 PS、PCE CD、Sega CD、Saturn、3DO、PCFX、NeoCD、NDS。缺文件标 missing。不下载 BIOS，不阻止启动 | 自己做 |
| 旁边封面 | ? | ✅ | ✅ `osctl sidecar` 和 `GET /api/sidecar` 列出没有 `Imgs/<名字>.png` 的 ROM。不读 `covers.pack`，不下载图片 | 自己做 |
| 最近加入 | ? | ? | ✅ 应用 → 最近加入，或 `osctl ui screen added`。`osctl added` 和 `GET /api/added` 按文件修改时间列出 ROM，新的在前。不是游玩记录。不删除 | 自己做 |
| 单游戏核心 | ? | ✅ | ✅ 游戏选项写入 `game-cores.txt`。`osctl overrides` 和 `GET /api/overrides` 只列出合法行。不启动游戏 | 自己做 |
| 软补丁 | ? | ✅ | ✅ `osctl patches` 和 `GET /api/patches` 列出旁边同名的 `.ips` / `.bps`。不读内容，不应用，不启动 | 自己做 |
| 作弊文件 | ? | ✅ | ✅ `osctl cheats` 和 `GET /api/cheats` 列出旁边同名的 `.cht`。不读内容，不启用，不启动 | 自己做 |
| 播放列表内容 | ? | ✅ | ✅ `osctl tracks <列表>` 和 `GET /api/tracks?path=` 列出 `.m3u` / `.cue` / `.gdi` 里的每一项，并标出同目录里有没有这个文件。不删除。`..` 会被拒绝 | 自己做 |
| 游戏库检查 | ? | ✅ | ✅ 应用 → 游戏库检查，或 `osctl ui screen library`。L/R 切换同名、缺文件、失效记录。同名和缺文件与 `osctl dupes`、`osctl missing` 相同。失效记录是 `osctl stale`：history、fav、hidden、collection 里文件已经不在的路径。A 只清掉这一条记录。不删 ROM | 自己做 |
| PortMaster 检查页 | ? | ✅ | ◐ 应用 → PortMaster 检查 bash、python3、SDL2 在不在。不安装、不启动。画面仍要上机 | 自己做 |
| 时区 | ? | ✅ | ✅ 22 个常用时区。`osctl zones` 和 `GET /api/zones` 按设置页的同一顺序列出编号、时区名和中文。`TSUCHI_TZ` 或 `/data/timezone` 标出当前项。不改时区 | BaseOS `timedatectl` |
| 12 小时制 | ? | ✅ | ✅ 设置 → 系统 → 12 小时制，或 `osctl settings set hour12 1`。启动器顶栏、系统页和 `GET /api/status` 的 `clock` 用 AM/PM。默认仍是 24 小时。不在游戏画面上画时钟 | 自己做 |
| 手动设置日期时间 | ? | ✅ | ✅ | BusyBox `date` + `hwclock` |
| HDMI 输出 | ✅（有 Mini-HDMI 口） | ✅ | ◐ 插线自动切 720p（实验性，未上机）。`osctl geometry W H` 和 `GET /api/geometry` 只计算居中方块，不切换输出 | muOS `hdmi.sh` 的 dispdbg 切换 |
| USB 模式 | ? | ✅ | ✅ ADB / 仅充电；U 盘模式一键重启进入 | BaseOS `usb-storage-mode` |
| 电量百分比 | ? | ✅ | ✅ 可关 | — |
| 低电量变色 | ? | ✅ | ✅ 设置 → 外观 → 低电量变色，或 `osctl settings set low_bat N`。0 关掉，默认 15，最高按 50 算。只改启动器状态栏。`GET /api/status` 带 `low_bat` 和 `battery_low`。不在游戏画面上画 | 自己做 |
| 恢复出厂设置 | ? | ✅ | ✅ 清掉 `settings.bin`、`system.conf`、按键映射、Wi-Fi、刮削配置、存档共享地址，以及全部 `game-*.txt`（含单游戏核心）。同时删掉 `/data/os/ssh.off` 和 `adb.off`。保留游戏、存档、收藏、合集、隐藏列表和游玩记录 | — |
| 备份到游戏卡 | ? | ✅ | ✅ 应用 → 维护 → 备份设置，或 `osctl backup`。包含 `system.conf`、Wi-Fi、合集、按键映射和单游戏设置。不含日志、扫描缓存和存档。`osctl backup --saves` 才带存档。恢复备份写回游戏卡 `Backup/` 里最新的 `.tar.gz`，先确认，不删游戏和存档。网页不能备份或恢复 | 自己做 |
| 开机动画 | ✅（原厂 logo） | ✅（可换） | ✅ 新 logo + 1.5 秒开机动画，可关 | 自己做 |
| PortMaster | ◐（老版本支持原厂系统） | ✅ | ◐ 已接入，离线测试通过，未上机（见下） | PortMaster 官方 `pm_launch.txt` 钩子 + muOS 的 `mod_muOS.txt` / `control.txt` 写法 |

## 怎么做的

```
按键 ──┬─> tsuchi（启动器）       界面里的按键、设置页
       └─> tsuchi --powerd（常驻） 电源键、空闲计时、MENU+音量、HDMI 插拔
                │ 只读输入，不抢设备，所以游戏运行时也照常工作
                ├─ 暂停游戏：RetroArch 网络命令（UDP 55355）
                ├─ 关背光、关灯
                └─ /usr/sbin/tsuchi-sleep：静音、Wi-Fi 下线、设 RTC 闹钟、写 mem
共享配置：/data/tsuchi/system.conf（key=value，脚本和 agent 都能读）
游戏里的按键和热键：/data/tsuchi/retroarch-override.cfg，play.sh 用 --appendconfig 传给 RetroArch
```

- 命令行（agent 用）：`tsuchi --get`，`tsuchi --set sleep_after=30 --set ab_swap=1`。
- 改完设置页会给守护进程发 SIGHUP，立刻生效。
- 在启动器里，熄屏后按的第一个键只用来点亮屏幕，不会被当成按键（游戏里做不到：守护进程不抢输入）。
- 刚唤醒的 1.5 秒内忽略电源键，避免「唤醒那一下」又触发休眠（muOS 用 6 秒）。

## 需要上机确认的

1. **MENU 键在 RetroArch 里的编号**：BaseOS 文档说 MENU 是 `BTN_MODE`，按编号推是 12，
   默认就用 12。上机跑 `tsuchi --keylog`，如果不对，`tsuchi --set ra_menu_btn=N` 改掉，不用重编。
2. **休眠后 Wi-Fi 能否自动重连**：我们只把网卡 down/up，不卸驱动。muOS 会卸载 8821cs，
   但 BaseOS 文档提到有些机器的无线芯片需要断电 20 秒以上才能恢复，卸驱动可能更糟。
3. **唤醒后屏幕**：参照 muOS 的「先亮一档再设回」处理，部分面板低亮度唤醒会黑屏。
4. **HDMI**：dispdbg 切换和 1280×720 framebuffer 都没上机，标为实验性。
5. **RGB 灯**：串口协议照 muOS 抄的，没上机看颜色是否对。

## PortMaster：结论更正

上一轮说「64 位没有 GPU 驱动，所以 PortMaster 跑不了」，**这是错的**。系统镜像里有
原厂的 64 位 Mali 驱动 `/usr/lib/libmali.so.0`（aarch64，19 MB，fbdev），之前的文档只看了
`/usr/lib/aarch64-linux-gnu`（那里是软件渲染的 Mesa）。

真正缺的是三样，都要另外打包：

1. **bash**：PortMaster 的启动脚本全是 bash（BaseOS 只有 BusyBox ash）。
2. **Python 3**：PortMaster 的界面 `pugwash` 和下载器 `harbourmaster` 是 Python。
3. **能画到屏幕上的 64 位 SDL2**：要用 Mali fbdev 视频驱动编译（`--enable-video-mali`），
   并且链接 glibc（原厂是 Ubuntu 22.04，glibc 2.35）。

另外还要写 `mod_TsuchiOS.txt` 让 PortMaster 认出我们的系统，并在游戏列表里加「Ports」机种。

## PortMaster：已接入（2026-11-22）

三样缺的东西都进了镜像，平台接口照 PortMaster 上游的约定写，没有改 PortMaster 本身。

| 部件 | 在镜像里 | 怎么来的 |
|---|---|---|
| bash 5.2.37 | `/usr/bin/bash`（静态，musl） | `os/build-tools.sh`，Alpine 容器里从 GNU 源码编 |
| Python 3.10 | `/usr/bin/python3`、`/usr/lib/python3.10` | `os/build-glibc-runtime.sh`：Ubuntu 22.04 arm64 的 deb 原样解出来（glibc 2.35，和原厂一致），去掉 test/idle/tk，预编译 `.pyc`；它要的 libssl3/libffi8/sqlite 等原厂运行库里本来就有，只补了 libmpdec3、libncursesw6、libuuid1 |
| SDL2 2.28（Mali fbdev） | `/usr/lib/libSDL2-2.0.so.0` | 上游 SDL 根本没有 Mali fbdev 后端；用的是 JohnnyonFlame 的 [`SDL-malifbdev-rot`](https://github.com/JohnnyonFlame/SDL-malifbdev-rot)（PortMaster 在原厂 H700 系统上用的那份），按 commit + sha256 固定。不链接 libmali，运行时 dlopen 原厂的 `libEGL.so.1` / `libGLESv2.so.2` |
| SDL2_ttf / image / mixer / gfx | `/usr/lib/libSDL2_*.so` | 同一个 Ubuntu 22.04 容器编；image 用内置 stb_image、mixer 用内置解码器，不引入新库；ttf 用原厂的 libfreetype |
| PortMaster 2026.11.17-0700 | `/usr/share/tsuchi/portmaster/PortMaster.zip` | 官方 release，sha256 固定（和 GitHub 上的 `.md5` 一致） |

### 目录和启动

```
/roms/ports  ->  /mnt/sdcard/Roms/PORTS          （rootfs 里的软链：ArkOS 式默认路径，
                                                    PortMaster 的 control.txt 和 harbourmaster 不用改就认）
Roms/PORTS/PortMaster/          PortMaster 本体（第一次开机由 tsuchi-portmaster 解压；之后它自己更新，镜像不降级）
Roms/PORTS/PortMaster/mod_TsuchiOS.txt      平台文件（device_info.txt 按 os-release 的 NAME=TsuchiOS 找它）
Roms/PORTS/PortMaster/tsuchi/launch_hooks.txt  pm_launch.txt 的钩子（同 muos/、trimui/ 目录的约定）
Roms/PORTS/PortMaster.sh        启动 PortMaster 界面，出现在启动器的「独立游戏」里
Roms/PORTS/<游戏>.sh + <游戏>/   PortMaster 装的 port
```

- `/usr/sbin/tsuchi-portmaster setup`：`frontend-session` 每次开机在后台跑；卡上没有 PortMaster 才解压，
  否则只比对胶水文件；顺便建 `/dev/fd`（bash 的进程替换要用，BusyBox init 不建）。`status` 子命令看状态。
- 启动器：「独立游戏」（PORTS）改成独立的启动类型，不走 RetroArch 模板，直接 `bash 脚本`，
  清掉 `LD_LIBRARY_PATH`，在脚本所在目录运行。BaseOS 上总是内联等待（`launch_frontend.sh`）。
- 电源：port 运行时 `/tmp/tsuchi.ingame` 写 `<pid> port`，pid 是独立进程组的组长。
  短按电源键照常休眠（不发 RetroArch 暂停命令）；长按电源键对整个进程组发 SIGTERM，3 秒后还在就 SIGKILL，
  再回到启动器打开电源菜单。MENU 单按不再给 port 发 RetroArch 菜单命令。
- 从 port 回来时如果 `PORTS` 目录变了（PortMaster 装 / 删了游戏），启动器 re-exec 自己重新扫描。
- 手柄：PortMaster 的 `gamecontrollerdb.txt` 里没有 `ANBERNIC-keys`。`mod_TsuchiOS.txt` 照 muOS 的做法覆盖
  `get_controls`，只把本机一行映射放进环境变量；这一行由 `/usr/share/tsuchi/portmaster/pad.py`
  每次开机第一次用时生成：GUID 问镜像里的 SDL 要（不靠猜），按键编号取原厂 RetroArch autoconfig 里
  已验证的那套（b0 下 / b1 右 / b2 左 / b3 上，L1 4、R1 5、SELECT 6、START 7、L2 10、R2 11，十字键 hat 0），
  另外给旧版 SDL 输出一行不带名字 CRC 的 GUID。退出 port 用 PortMaster 默认的 SELECT+START。

### 离线测试

`tools/tests/test-portmaster.sh`：把构建出的 rootfs 直接 `docker import` 成 arm64 容器，
`--network none`、走 qemu binfmt 跑。检查 bash（数组、`[[ ]]`、进程替换）、Python（带原生部分的标准库、
CA 证书）、SDL（驱动列表里有 `mali`；dummy 驱动画一帧；没有 fb0 时 mali 驱动干净地报错）、
`tsuchi-portmaster setup`（解压、软链、胶水、可重复执行）、`harbourmaster --help`、
PortMaster 界面 pugwash 的全部 import（pysdl2 能找到 SDL2 和 ttf/image/mixer/gfx 五个库）、
port 视角的 `control.txt` + `mod_TsuchiOS.txt`、`PortMaster.sh` 能加载 tsuchi 钩子。

### 还要上机测的

1. **64 位 Mali 能不能在 fb0 上建 EGL 窗口**：这是最大的未知。32 位 RetroArch 用原厂 32 位 GL 栈能出画面，
   但 64 位 `libmali.so.0` + 这份 SDL 的 mali 后端从没在 BaseOS 上跑过（MinUI 的 mali SDL2 在 BaseOS 上崩过，
   见 `tools/baseos/System/play.sh` 的注释）。先跑 `PortMaster.sh`，看 `Roms/PORTS/PortMaster/log.txt`。
2. **手柄映射**：`tsuchi-portmaster status` 看 GUID；在 PortMaster 里按 A/B 确认方向对；MENU 当 guide（b8）没验证。
3. **`/dev/uinput`**：gptokeyb 要它把手柄转成键盘。原厂内核里没有 `uinput.ko`，只能是编进内核（`CONFIG_INPUT_UINPUT=y`）才行。
4. **音频**：SDL 走 ALSA（dlopen 原厂 libasound），没听过声音。
5. **长按电源键退出 port**：进程组 SIGTERM 后能否干净回到启动器、电源菜单是否弹出。
6. **第一次开机解压**：40 MB 解到 FAT 卡上大概要多久；期间打开「独立游戏」只会看到还没解完的状态。
7. **联网下载 port**：PortMaster 自己的下载 / 更新，以及 squashfs 运行时（`mount -o loop`）。
