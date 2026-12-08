# PortMaster 检查

**应用 → 应用列表 → PortMaster**（`osctl ui screen pmcheck`）只看三个文件在不在：

| 路径 | 为什么要它 |
|---|---|
| `/usr/bin/bash` | PortMaster 的脚本是 bash。 |
| `/usr/bin/python3` | PortMaster 的界面和下载器。 |
| `/usr/lib/libSDL2-2.0.so.0` | 端口游戏用的 Mali fbdev SDL。 |

「已找到」只表示镜像里有这个文件。「未找到」时这一页不会去安装。三项都在，也**不**表示端口游戏能画出画面：64 位 Mali 在 `fb0` 上开窗口还没在真机上证实，`uinput`、声音和用电源键退出也没有。

这一页不解压 PortMaster，不下载端口游戏，也不启动它们。
