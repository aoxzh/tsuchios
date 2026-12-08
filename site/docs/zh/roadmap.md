# 路线图

真正在改的清单是仓库里的
[`docs/muos-gap.md`](https://github.com/aoxzh/tsuchios/blob/main/docs/muos-gap.md)
（中文，muOS 的一项一行）。
[`docs/settings-parity.md`](https://github.com/aoxzh/tsuchios/blob/main/docs/settings-parity.md)
是设置和电源对照，并写了每一项照着哪份代码。这一页是短的。两边不一致时，以仓库里的那两份为准。

相对 MustardOS Andromeda，大约 **60%**。作为能玩的掌机，主路径（开机、选游戏、玩、回来）是通的。开机时间、A/B 更新、拼音搜索和 agent 控制是故意走在前面的。不会为了「更像一个通用系统」把这些换成更慢的一层。

## 已经在这棵树里

- 游戏列表字母跳转：**L2 / R2**。按名称排序时，中文按拼音分组。
- 最近、收藏、最多 8 个合集、三种排序、游戏时长。
- 单游戏核心和存档槽预览。
- 主题（颜色、背景、图标包、字体、音效），以及文件夹、zip、你自己配置的目录地址。
- 可选刮削、视频预览、8787 端口的局域网存档共享。
- 游戏内暂停菜单（MENU+SELECT）和一张静态 HUD。
- 无障碍：大字、高对比、减少动画。
- 英文界面。PortMaster 用的 bash、Python 和 Mali fbdev SDL 已经在镜像里，还没在屏幕上证实。

## 还开着

下面是接下来值得做的。必须有一台 H700 才能知道成不成的，写成「还要实机」，不写成「已经完成」。

| 缺口 | 为什么还开着 |
|---|---|
| Task Toolkit 式维护 | 已有 `osctl doctor`、`frontend restart`、`syscard`。没有设备上的任务列表和进度（重建游戏库、清缓存），muOS 的 Task Toolkit 有。 |
| 局域网状态页 | Agent 有 osctl 和 MCP。局域网里的人没有一个小网页看状态、游戏库，以及几个安全按钮。存档共享是另一台服务器，只搬存档。 |
| 游戏中的实时 HUD | 电量和时钟不能画在一张静态 PNG 上。GL 屏幕归 RetroArch。`SHOW_MSG` 只覆盖音量和亮度。 |
| 真机上的 PortMaster | 镜像里有用户态组件，也有离线 qemu 测试。未知的是 `fb0` 上的 64 位 Mali 窗口，加上 `uinput`、声音，以及电源键退出。离线测试通过不等于实机能画出来。 |
| 按目录浏览 | 游戏库是机种、合集和最近。没有「打开这个文件夹」。原厂文件管理器只有二进制被拷进来时才出现在应用里。 |
| 我们自己的金手指、联机、成就界面 | 它们在 RetroArch 菜单里。不是启动器页面。 |
| Syncthing | 存档共享是手动的，而且只在局域网。 |
| HDMI、灯的颜色、休眠后的 Wi-Fi | 按 muOS 的设备树做了。还没有实机签字。 |

## 不会装成已经做好

- 仓库和发布镜像里不放 RetroArch、核心、ROM 或厂商二进制。
- 不另写一个 SDL 启动器。界面仍然是画 framebuffer 的那个 C 程序。
- 不会因为桌面演示看起来对，就在 `docs/muos-gap.md` 里标成完成。
