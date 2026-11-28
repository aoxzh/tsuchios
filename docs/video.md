# 游戏视频预览

游戏详情页（`osctl ui screen gameinfo`）按 **L** 播放当前游戏的视频。视频来源：

1. `gamelist.xml` 里的 `<video>`：
   - `http://` / `https://` 流地址（在线刮削写入）直接交给播放器；
   - 相对路径（`./media/videos/x.mp4`）或绝对路径，文件存在才认；
2. 没有 `<video>` 时，自动找 ROM 同目录的：
   - `media/videos/<游戏名>.mp4|webm|mkv|m4v`
   - `media/video/...`、`videos/...`、`media/...`、ROM 目录本身
   - 也认 Knulli/Batocera 常见的 `media/videos` 结构。

视频不会下载到本地：`scraper.c` 只把 URL 写进 `gamelist.xml`，避免一次刮削拖走
几十 MB。

## 播放器

启动器不链接任何解码库，调用系统里的外部播放器，按顺序找：

```
/usr/bin/mpv, /usr/local/bin/mpv, /mnt/system/usr/bin/mpv
/usr/bin/ffplay, /usr/local/bin/ffplay
/usr/bin/mplayer, /usr/bin/gst-play-1.0
```

- `mpv --fs --no-osc --really-quiet --no-input-terminal <file|url>`
- `ffplay -fs -autoexit -loglevel error -nostdin <file|url>`
- 都没有时提示「未安装视频播放器（mpv / ffplay）」，不影响游戏和详情页。
- `TSUCHI_VIDEO_PLAYER=/path/to/player extra-flags` 可以覆盖（测试和自定义镜像用）；
  设为 `none` 可强制关闭。

播放是同步的：播放器退出后回到详情页，期间不接收手柄输入（和启动游戏时一样）。

## 测试

`tools/tests/test-video.sh`：假播放器记录 argv，验证带空格/单引号的路径、URL、
缺播放器提示、空路径；`test-metadata.sh` 覆盖 `media/videos` 自动发现和
`https://` 视频；`test-gameinfo.sh` 在 qemu 里断言 `video=1` 并截图
（`work/video_info.png`）。
