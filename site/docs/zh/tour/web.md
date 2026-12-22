# 局域网状态

给同一网络上的人看的一页。它不是第二个启动器，也不是存档共享（存档共享仍在 8787）。

!!! warning
    没有密码。只在你信任的网络上打开，用完关掉。

## 开关

在设备上：**应用 → 应用列表 → 网页状态**。再按一次就关掉。

```sh
osctl web on          # 端口 8765
osctl web on 8765
osctl web status
osctl web off
```

然后在局域网的浏览器里打开 `http://tsuchi.local:8765/`。

## 这一页能做什么

- 显示有没有扫描缓存、设置和游玩记录；内核导出了电量就显示百分比；从 `/etc/os-release` 读系统名。
- 显示启动器最近一行状态（和 `osctl ui state` 同一份 JSON）、最近八条游玩记录、合集名字、收藏的 ROM 路径、隐藏的 ROM 路径，以及最多六条 `played`（来自 `playtime.txt`：秒、次数、ROM，玩得最久的在前）。
- 跑四项维护：检查配置、清除扫描缓存、清除主题目录缓存、查看剩余空间。和[维护](apps.md)是同一套代码。不删除 ROM、存档或游玩记录。

`backup`、会重启启动器的 `rescan`、重启、关机和 shell 都不在这一页。那些用 `osctl`。备份会把设置写到游戏卡上。

`GET /api/status` 是同一份信息的 JSON，另外带 `hour12`、`clock`、`low_bat`、`battery_low`、`ui_sound`、`show_file`、`confirm_launch` 和 `boot_last`。`clock` 跟启动器设置走：24 小时，或带 AM/PM 的 12 小时。`low_bat` 是启动器电量图标变红的百分比。`battery_low` 在读数不高于这个百分比时为 true。`ui_sound` 是启动器按键音开关。`show_file` 为 1 时列表显示文件名。`confirm_launch` 为 1 时，从界面启动前会先问。`boot_last` 为 1 时，重新开机后启动器第一次起来会打开上次玩的 ROM。它们不会画在游戏画面上。`POST /api/task/check`、`POST /api/task/clear-scan`、`POST /api/task/clear-catalog`、`POST /api/task/space` 执行任务。包括 `backup`、`rescan` 和 `clear-history` 在内的其他任务会被拒绝。

`GET /api/saves?stem=Zelda` 列出这个名字的存档槽。0 是 `.state`，10 是自动存档。名字里有 `..` 或斜杠会被拒绝。响应里没有存档内容。

`GET /api/dupes` 列出 ROM 根下面折成同一个名字的文件。比较时忽略大小写和 `(USA)` 这类标记，中文用拼音。它不删文件。只有一份的名字不会出现。

`GET /api/missing` 列出 `.m3u`、`.cue`、`.gdi` 点到的、同目录里没有的文件。名字里的 `..` 会被忽略。它不删文件。

`GET /api/geometry?w=1280&h=720` 返回这种分辨率下界面居中方块（`draw_w`、`draw_h`、`ox`、`oy`）。它不切换 HDMI。宽或高不在 1 到 8192 会被拒绝。

`GET /api/iscale?rom=` 读取单款游戏的整数缩放（`mode` 为 0、1 或 null）。它不改设置，也不在画面上画东西。没有 `rom` 会被拒绝。

`GET /api/amute?rom=` 读取单款游戏的静音（`mode` 为 0 有声、1 静音或 null）。它不改设置，也不在画面上画东西。没有 `rom` 会被拒绝。

`GET /api/vsmooth?rom=` 读取单款游戏的双线性过滤（`mode` 为 0 锐利、1 平滑或 null）。它不改设置，也不在画面上画东西。没有 `rom` 会被拒绝。

`GET /api/rewind?rom=` 读取单款游戏的回溯（`mode` 为 0 关、1 开或 null）。它不改设置，也不在画面上画东西。没有 `rom` 会被拒绝。

`GET /api/ffwd?rom=` 读取单款游戏的快进上限（`mode` 为 0 不限、2–5 倍或 null）。它不改设置，开局不会自动加速，也不在画面上画东西。没有 `rom` 会被拒绝。

`GET /api/gvol?rom=` 读取单款游戏的音量偏移（`db` 为 -12 到 12，或 null）。0 是记下的偏移，不是没设置。它不改启动器音量，也不在画面上画东西。没有 `rom` 会被拒绝。

`GET /api/aspect?rom=` 读取单款游戏的画面比例（`mode` 为 0、1、5、22 或 null）。0 是 4:3，1 是 16:9，5 是 1:1，22 是核心自己的比例。它不改整数缩放，也不在画面上画东西。没有 `rom` 会被拒绝。

`GET /api/rotate?rom=` 读取单款游戏的画面旋转（`mode` 为 0、1、2、3 或 null）。0 不转，1 是顺时针 90 度，2 是 180 度，3 是 270 度。它不改画面比例，也不在画面上画东西。没有 `rom` 会被拒绝。

`GET /api/ahead?rom=` 读取单款游戏的提前运行（`mode` 为 0–4 或 null）。0 是关闭，1–4 是提前几帧。它不开启第二核心实例，也不在画面上画东西。没有 `rom` 会被拒绝。

`GET /api/fdelay?rom=` 读取单款游戏的帧延迟（`mode` 为 0–8 毫秒，或 null）。0 是记下的延迟，不是没设置。它不改提前运行，也不在画面上画东西。没有 `rom` 会被拒绝。

`GET /api/asave?rom=` 读取单款游戏的自动存档覆盖（`mode` 为 0、1、2、3 或 null）。0 都关，1 只存，2 只读，3 都开。null 表示沿用全局开关。它不删存档。没有 `rom` 会被拒绝。

`GET /api/crop?rom=` 读取单款游戏的过扫描（`mode` 为 0 保留整幅、1 裁边或 null）。它不改画面比例，也不在画面上画东西。没有 `rom` 会被拒绝。

`GET /api/latency?rom=` 读取单款游戏的音频延迟（`mode` 为 32、64、96、128 毫秒或 null）。它不改音量和静音，也不在画面上画东西。没有 `rom` 会被拒绝。

`GET /api/vsync?rom=` 读取单款游戏的垂直同步（`mode` 为 0 关、1 开或 null）。它不改过扫描和音频延迟，也不在画面上画东西。没有 `rom` 会被拒绝。

`GET /api/audsync?rom=` 读取单款游戏的音频同步（`mode` 为 0 关、1 开或 null）。它不改音频延迟和垂直同步，也不在画面上画东西。没有 `rom` 会被拒绝。

`GET /api/bfi?rom=` 读取单款游戏的黑帧插入（`mode` 为 0 关、1 开或 null）。它不改垂直同步和音频同步，也不在画面上画东西。没有 `rom` 会被拒绝。

`GET /api/rstep?rom=` 读取单款游戏的回溯步长（`mode` 为 1、2、4、6、8 帧或 null）。它不改回溯开关，也不在画面上画东西。没有 `rom` 会被拒绝。

`GET /api/ffskip?rom=` 读取单款游戏的快进跳帧（`mode` 为 0 不跳、1 跳帧或 null）。它不改快进倍数，也不在画面上画东西。没有 `rom` 会被拒绝。

`GET /api/hsync?rom=` 读取单款游戏的硬同步（`mode` 为 0 关、1–3 帧或 null）。它不改垂直同步，也不在画面上画东西。没有 `rom` 会被拒绝。

`GET /api/arate?rom=` 读取单款游戏的采样率（`mode` 为 44100、48000 或 null）。它不改延迟、音量、静音和音频同步，也不在画面上画东西。没有 `rom` 会被拒绝。

`GET /api/chain?rom=` 读取单款游戏的交换链张数（`mode` 为 2、3 或 null）。2 延迟更低，3 更顺。它不改垂直同步和硬同步，也不在画面上画东西。没有 `rom` 会被拒绝。

`GET /api/sindex?rom=` 读取单款游戏的存档槽递增（`mode` 为 0 停在当前槽、1 进下一槽或 null）。它不改自动存档和启动续玩，也不删存档。没有 `rom` 会被拒绝。

`GET /api/skew?rom=` 读取单款游戏的时序容差（`mode` 为 0、2、5、10 或 null）。5 表示 0.05。它不改延迟、采样率和音频同步，也不在画面上画东西。没有 `rom` 会被拒绝。

`GET /api/sram?rom=` 读取单款游戏的记忆体自动保存间隔（`mode` 为 0、10、30、60、300 或 null，单位秒）。0 表示不按定时器写入。它不改即时存档，也不删存档。没有 `rom` 会被拒绝。

`GET /api/vswap?rom=` 读取单款游戏的交换间隔（`mode` 为 1、2、3、4 或 null）。1 表示每次刷新换一帧。它不改垂直同步、硬同步和交换链张数，也不在画面上画东西。没有 `rom` 会被拒绝。

`GET /api/ipoll?rom=` 读取单款游戏的输入轮询（`mode` 为 0 提前、1 正常、2 延后或 null）。它不改帧延迟、提前运行和硬同步，也不在画面上画东西。没有 `rom` 会被拒绝。

`GET /api/rbuf?rom=` 读取单款游戏的回溯缓冲（`mode` 为 10、20、50、100 或 null，单位兆字节）。它不改回溯开关和步长，也不在画面上画东西。没有 `rom` 会被拒绝。

`GET /api/resamp?rom=` 读取单款游戏的重采样（`mode` 为 0 sinc、1 nearest 或 null）。它不改延迟、采样率、音频同步、音量和静音，也不在画面上画东西。没有 `rom` 会被拒绝。

`GET /api/mlat?rom=` 读取单款游戏的最大帧延迟（`mode` 为 1、2、3 或 null）。1 表示队列最短。它不改垂直同步、硬同步、交换间隔、交换链和帧延迟，也不在画面上画东西。没有 `rom` 会被拒绝。

`GET /api/tper?rom=` 读取单款游戏的连发间隔（`mode` 为 2、4、6、8、10 或 null，单位帧）。它不改连发模式，不绑定连发键，也不在画面上画东西。没有 `rom` 会被拒绝。

`GET /api/rctl?rom=` 读取单款游戏的动态码率（`mode` 为 0 关、1 开或 null）。它不改音频同步、延迟、采样率、重采样、时序容差、音量和静音，也不在画面上画东西。没有 `rom` 会被拒绝。

`GET /api/fdauto?rom=` 读取单款游戏的自动帧延迟（`mode` 为 0 关、1 开或 null）。它不改手动帧延迟、最大帧延迟、提前运行和硬同步，也不在画面上画东西。没有 `rom` 会被拒绝。

`GET /api/tmode?rom=` 读取单款游戏的连发模式（`mode` 为 0 按住、1 单键、2 切换或 null）。它不改连发间隔，不绑定连发键，也不在画面上画东西。没有 `rom` 会被拒绝。

`GET /api/zones` 按设置页的顺序列出 22 个时区。`current` 是 `TSUCHI_TZ` 或 `/data/timezone` 的序号；对不上时是 -1。它不改时区。

`GET /api/bios` 列出需要 BIOS 的机种。每行有 `id` 和 `status`（`ok` 或 `missing`）。NDS 还会写出缺的 `file`。它不下载 BIOS，也不启动游戏。

`GET /api/sidecar` 列出旁边没有 `Imgs/<名字>.png` 的 ROM 路径。它不读 `covers.pack`，也不下载图片。

`GET /api/added` 按文件修改时间列出 ROM，新的在前。每行有 `mtime`（秒）和 `path`。这是文件时间，不是游玩记录。它不删除文件。

`GET /api/overrides` 从 `game-cores.txt` 列出单游戏核心。每行有 `core` 和 `rom`。核心名必须是普通名字。路径里有 `..` 的行会丢掉。它不启动游戏。

`GET /api/patches` 列出旁边有同名 `.ips` 或 `.bps` 的 ROM。每行有 `kind`（`ips` 或 `bps`）和 `path`。补丁内容不读取，也不应用。

`GET /api/cheats` 列出旁边有同名 `.cht` 的 ROM 路径。作弊文件内容不读取，也不启用。

`GET /api/tracks?path=GBA/set.m3u` 列出这个播放列表里的每一项。每行有 `name` 和 `present`。`present` 为 true 表示同目录里有这个非空文件。路径里的 `..` 会被拒绝。它不删除文件。

`GET /api/shots` 列出启动器截图目录里的 png、jpg、bmp，新的在前。每行有 `mtime` 和 `name`。它不返回图片内容。

`GET /api/counts` 按机种文件夹汇总 ROM 数量。每行有 `system` 和 `count`。两张卡上的同名目录加在一起。它不启动游戏。

## 游戏库

`/library` 列出 ROM 根目录（`/mnt/sdcard/Roms` 和 `/mnt/mmc/Roms`，或 `TSUCHI_ROMS`）下面的文件夹。点进机种，再进子文件夹。页顶的框按名字过滤当前这一层（不区分大小写）。游戏文件标 **game**，其他文件标 **not a game**。两种都不是链接：这一页不下载 ROM，也不启动游戏。

`GET /api/library` 和 `GET /api/library?path=GBA` 是同一份 JSON。加上 `q=zelda` 就只留下名字里含这段字的条目。每个文件是 `{"name","rom"}`。路径里有 `..` 会被拒绝。`q` 只是名字过滤，不是路径。
