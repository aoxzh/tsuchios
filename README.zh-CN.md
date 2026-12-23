# TsuchiOS

[English](README.md) | **简体中文**

**为 Anbernic H700 打造的小巧、快速、对 AI agent 友好的掌机系统。**

作者 [@aoxzh](https://x.com/aoxzh) · [在 X 关注](https://x.com/aoxzh) ·
[下载最新版](../../releases/latest)

TsuchiOS 是一套完整的掌机系统：基于 Anbernic H700 内核的 BusyBox 系统、
从零编写的 720×720 C 启动器，以及一套 AI agent 从第一次开机就能发现、
驱动和审计的控制面。没有 Android，没有 systemd，没有桌面栈。

开机约两秒进入启动器；此时 SSH、JSON API 和设备自带的 agent 手册已经可用。

![TsuchiOS 主界面（Material 图标包）](docs/img/home-ai.png)

## 下载

当前版本：**0.5.3**。从 [Releases](../../releases/latest) 下载最新版。每个版本包含：

| 文件 | 用途 |
|---|---|
| `tsuchios-rgcubexx-<版本>.img.zip` | 刷入系统卡（TF1）一次，包含系统、启动器和 HUD。 |
| `tsuchios-rgcubexx-<版本>.bosupd` | A/B 更新：放到卡根目录后重启。 |
| `tsuchios-rgcubexx-<版本>-pack.zip` | 仅启动器/资源包，用于不重刷卡直接更新现有卡。 |

发布页同时提供 `SHA256SUMS.txt`。实测目标为 **RG CubeXX（720×720）**；
其他 H700 型号继承 BaseOS 的构建矩阵，但本项目尚未逐台实机验证。

## 它是什么

- **快速、直接。** 启动器直接向 `/dev/fb0` 绘制 ARGB，没有 X、Wayland 或
  合成器；空闲 CPU 占用保持在个位数低位。
- **为方屏设计。** 720×720 布局，顶部系统栏、封面流和始终显示按键说明的
  底栏。小屏（640×480、720×480、480×640）等比缩放留黑边；HDMI 保持居中
  720×720。
- **真正的游戏库。** 扫描两张卡的 `Roms/<SYSTEM>/`，隐藏多碟伴随文件，读取
  EmulationStation `gamelist.xml`，封面来自 `covers.pack` 或 ROM 旁的
  `Imgs/<名字>.png`。
- **找得到东西。** 中英双语、拼音首字母/全拼搜索、英文别名、收藏、命名合集、
  最近游玩、游戏时长、按名称/最近/时长排序，以及 L2/R2 字母跳转（中文按拼音分组）。
- **可以改成自己的。** 多套配色、图标包、115% 大字、高对比、减少动画，以及
  支持文件夹/zip 导入的主题管理器。
- **玩游戏。** 按机种默认滤镜和遮罩、按游戏覆盖核心、带预览的即时存档、
  游戏内 TsuchiOS HUD、音量/亮度实时 OSD、`MENU + SELECT` 快捷菜单、
  `MENU` 的 RetroArch 原生实时菜单、视频预览和可选元数据刮削。
- **分享存档。** 局域网 HTTP :8787，电脑只需浏览器；不需要账号、云服务或
  客户端。
- **系统功能。** Wi-Fi、蓝牙（Just Works，以及 PIN/确认码输入）、SSH 开关和
  改密码、电池/音量/亮度、保持联网的待机、U 盘模式、A/B 更新，以及把设置
  备份到游戏卡（应用 → 维护，或 `osctl backup`）。
- **agent 控制。** `osctl` 在 rootfs 里，不在游戏卡上；启动器崩溃、卡缺失或
  系统卡只读时它仍然可用。

## 截图

截图使用演示游戏库和原创占位图，不含 ROM。

| 游戏 | 设置 |
|---|---|
| ![](docs/img/game-list-en.png) | ![](docs/img/settings-en.png) |
| 关于 | SSH |
| ![](docs/img/about-en.png) | ![](docs/img/ssh-en.png) |

![电源菜单](docs/img/power-menu.png)

## 安装

### 需要

- 一台 Anbernic RG CubeXX（已实测）或其他 H700 掌机。
- 一张 microSD 卡（单卡即可，支持双卡）。
- 读卡器和刷写工具：balenaEtcher、Raspberry Pi Imager 或 `dd`。
- 发布镜像 `tsuchios-rgcubexx-<版本>.img.zip`。

### 刷写

1. 从 [Releases](../../releases/latest) 下载并解压镜像。
2. 把 `.img` 刷入卡。**这会清空整张卡。**
3. 插入 TF1 并开机。首次启动会扩展数据分区，然后进入启动器。
4. 把游戏放到游戏卡（TF2）或同一张卡的 `Roms/<SYSTEM>/` 下；可选封面放在
   ROM 旁的 `Imgs/<名字>.png`。
5. 可选：安装原厂 32 位 RetroArch 运行时（见
   [原厂游戏运行时](#原厂游戏运行时)）。
6. 在 **系统 → SSH** 改密码，或编辑系统卡上的 `baseos.conf` 里的
   `ssh_password=`。默认是 `root`。

### 更新（A/B）

1. 把 `tsuchios-rgcubexx-<版本>.bosupd` 放到游戏卡根目录。
2. 重启。更新器写入非活动 slot、校验，并在下次启动切换；旧 slot 保留用于
   回滚。
3. 从 0.3.x 升级时，还要把 `tsuchios-rgcubexx-<版本>-pack.zip` 的内容复制到
   `/mnt/system`（先用 `osctl syscard rw`，完成后 `osctl syscard ro`）。
   `.bosupd` 只更新 rootfs；启动器、HUD、英文表和资源在卡上的 pack 里。

设置、存档和 SSH key 在 `/data`，升级后保留。如果升级后第一次启动黑屏，
断电再开一次；A/B trial 会在连续失败后回滚。

### 原厂游戏运行时

TsuchiOS **不**重新分发 RetroArch、核心、ROM 或厂商二进制。实测运行时来自
社区 Anbernic H700 Stock OS Modification：

- <https://github.com/cbepx-me/Anbernic-H700-RG-xx-StockOS-Modification/releases>
  （RG CubeXX：`RGCUBEXX-V1.0.7-BASE-20260525-mod-v3.9.9.7z.001` 和 `.002`）
- Anbernic 官方固件：<https://win.anbernic.com/download/>

挂载原厂 rootfs 和 appfs 后运行：

```sh
bash tools/stock/make_runtime.sh --root /mnt/stock --appfs /mnt/appfs
```

把 `work/stock/` 复制到系统卡的 `/mnt/system/stock/`。脚本也会在存在时复制
原厂 PPSSPP、Drastic 和 OpenBOR app 树；启动器只在二进制存在时显示这些应用。

## Agent 与 LLM

TsuchiOS 是交给 agent 用的：设备自带操作手册、JSON 能力清单和审计日志，
LLM 可以先发现能做什么，再动手。

### 连接与发现

```sh
ssh root@tsuchi.local osctl doctor   # 健康检查 + 证据（JSON）
ssh root@tsuchi.local osctl agents   # 设备上的操作手册（Markdown）
ssh root@tsuchi.local osctl ai       # 能力清单（JSON）
```

默认密码是 `root`。配置免密公钥登录：

```sh
ssh root@tsuchi.local "osctl ssh add-key '$(cat ~/.ssh/id_ed25519.pub)'"
```

只有 USB 时也能用：`adb shell osctl info`。设备手册在
`os/overlay/usr/share/os/AGENTS.md`，内容和 `osctl agents` 打印的一致。

常用操作：

```sh
osctl info
osctl doctor
osctl shot                           # 截图 -> 带路径的 JSON
osctl ui state
osctl ui screen apps
osctl ui key down down a
osctl ui launch 1942
osctl settings set brightness 70
osctl power sleep                    # 待机时保持 Wi-Fi/SSH
osctl game save
osctl save on                        # 局域网存档共享 :8787
osctl update <url|file> --reboot     # A/B 更新
osctl logs agent                     # 之前的 agent 做了什么
```

查询命令输出 JSON，退出码固定：`0` 成功、`1` 失败、`2` 用法错误、
`3` 启动器未运行。`osctl help --json` 列出全部命令。

### 安装 Claude Code skill

仓库自带 `.claude/skills/tsuchi-device/SKILL.md`。它由设备手册生成，两者不会
漂移：

```sh
sh tools/os/sync-skill.sh            # 修改 AGENTS.md 后重新生成
```

不需要从市场下载，skill 就是一个 Markdown 文件。

- **项目内：** 在 Claude Code 中打开本仓库，会自动加载
  `.claude/skills/tsuchi-device/SKILL.md`。
- **用户级（所有项目）：**

  ```sh
  mkdir -p ~/.claude/skills
  cp -r .claude/skills/tsuchi-device ~/.claude/skills/
  ```

  PowerShell：

  ```powershell
  New-Item -ItemType Directory -Force "$env:USERPROFILE\.claude\skills" | Out-Null
  Copy-Item -Recurse .claude\skills\tsuchi-device "$env:USERPROFILE\.claude\skills\"
  ```

- **其他 agent：** 让它们读 `os/overlay/usr/share/os/AGENTS.md`，或在设备上
  运行 `osctl agents`。Codex、Cursor、Aider 或普通 shell agent 都能用同一份
  手册。

### MCP server

`tools/tsuchi-mcp/tsuchi_mcp.py` 把同一套能力暴露为 25 个 MCP 工具，支持
SSH/ADB，截图返回 PNG。需要 Python 3。`paramiko` 是可选的：装了它可以用密码
或公钥；不装则回退到系统的 `ssh`/`scp` 批处理模式，需要先配置公钥登录
（`osctl ssh add-key`）。

把下面这段加入 Claude Code（`.mcp.json`）、Claude Desktop 或任意 MCP 客户端的
配置。脚本路径要用绝对路径：

```json
{
  "mcpServers": {
    "tsuchi": {
      "command": "python3",
      "args": ["/absolute/path/to/tsuchi/tools/tsuchi-mcp/tsuchi_mcp.py"],
      "env": {
        "TSUCHI_HOST": "tsuchi.local",
        "TSUCHI_USER": "root",
        "TSUCHI_KEY": "/path/to/id_ed25519"
      }
    }
  }
}
```

常用环境变量：

| 变量 | 含义 |
|---|---|
| `TSUCHI_HOST` | 主机名或 IP（默认 `tsuchi.local`） |
| `TSUCHI_USER` | SSH 用户（默认 `root`） |
| `TSUCHI_KEY` | 私钥文件 |
| `TSUCHI_PASS` | 密码（默认 `root`；需要 `paramiko`） |
| `TSUCHI_TRANSPORT` | `ssh`（默认）或 `adb` |
| `TSUCHI_PORT` | SSH 端口（默认 `22`） |

### 安全的 agent 循环

1. **先看：** `osctl doctor`、`osctl info`、`osctl ui state`。
2. **通过控制面操作：** `osctl ui key`、`osctl ui screen`、
   `osctl ui launch`、`osctl settings`。
3. **验证：** 用 `osctl shot` 截图，或读 `osctl ui state`。
4. **留下记录：** 改变状态的命令会写入 `/data/os/agent.log`，用
   `osctl logs agent` 查看。

启动器使用请求/确认协议，`osctl ui key` 只在 UI 处理完输入后返回，所以脚本
导航是确定的。启动器没运行时退出码是 `3`，用 `osctl frontend restart` 恢复。

## 安全与隐私## 安全与隐私

默认姿态是刻意开放的，方便 agent 接管新设备：SSH 和 ADB 默认开启，初始密码
是 `root`。在不可信网络上使用前请先改密码；`osctl doctor` 会持续提示，直到
密码被修改。

- 没有遥测、账号或云服务。
- 网络访问只限 NTP、元数据刮削和你配置的主题目录。
- 存档共享仅限局域网、没有认证；只在可信网络使用，用完关闭。
- 每个改变状态的 `osctl` 命令都会写入 `/data/os/agent.log`，包含时间、命令
  和来源地址。

## 构建

### 启动器（交叉编译）

```sh
sudo apt install gcc-aarch64-linux-gnu libc6-dev-arm64-cross linux-libc-dev-arm64-cross
python tools/build_cross.py --smoke
```

或在 Linux 上直接编译：

```sh
aarch64-linux-gnu-gcc -O2 -static -Isrc -o work/cross/tsuchi src/*.c -lm -lpthread
```

### 卡上 pack

```sh
python tools/make_dist.py --from <卡或资源目录>
```

pack 包含 `System/`（卡上脚本和启动器）和 `tsuchi/`（字体、图标、音效、翻译、
主题和 HUD）。它是 C 启动器和 OS 镜像之间唯一的接口。

### OS 镜像和更新包

```sh
# 首次运行会自动下载公共 prepared bundle，不需要厂商镜像。
# rootfs -> QEMU smoke test -> image -> 注入启动器 -> .bosupd
TSUCHI_PACK=$PWD/work/dist/tsuchi sh os/build-tsuchios.sh rgcubexx
```

需要 Linux 或 WSL、Docker 和 QEMU/binfmt。输出：

```text
os/work/rgcubexx/tsuchios-rgcubexx-<版本>.img.zip
os/work/rgcubexx/tsuchios-rgcubexx-<版本>.bosupd
```

构建可复现：`os/manifest/prepared/` 指向公共 prepared bundle，不需要厂商原始
镜像。

## CI

GitHub Actions 可以测试并构建发布产物。`.github/workflows/build.yml` 会：

- 每次 push/PR 运行仓库 hygiene 和主机测试；
- 构建静态 aarch64 启动器；
- 在 tag 或手动触发时，下载公共 prepared bundle、构建 pack、用 Docker/QEMU
  构建镜像和更新包，并上传三个发布文件；
- 在 `v*` tag 上自动附加到 GitHub Release。

镜像 job 使用标准 Ubuntu runner（Docker、QEMU，约 15 GB 临时磁盘），不需要
secret。本地测试命令见 [CONTRIBUTING.md](CONTRIBUTING.md)。

## 实机状态

2026-11-28 在真实 **RG CubeXX**（720×720，双卡）上验证：

- 启动、显示、按键、截图；
- 91 个核心（`osctl cores`）；
- 英文 UI 和双语存档共享页；
- 游戏内静态 HUD 和实时 `SHOW_MSG` OSD；
- 局域网存档上传；
- 蓝牙扫描和 PIN 输入页；
- OTA 0.3.2 → 0.3.3 → 0.4.0。

仍需实机：640×480 / 720×480 / 480×640 黑边布局（算术已由
`tools/tests/test-scale.sh` 覆盖）、真实外设的完整蓝牙 PIN 配对，以及原厂
app 树存在时的 PSP/NDS/OpenBOR 启动。验证用的 RG CubeXX 原厂树只有
RetroArch。

## 文档

用户向导（安装、每个界面、热键），中文和 English：

**<https://aoxzh.github.io/tsuchios/>**

在仓库根目录本地预览：

```sh
python -m pip install -r site/requirements.txt
python -m mkdocs serve -f site/mkdocs.yml
```

`.github/workflows/docs.yml` 在每个 pull request 上构建站点，并在 `main`
上用 GitHub Pages 发布。仓库的 Pages 来源要选 **GitHub Actions**
（Settings → Pages）。设备手册（`os/overlay/usr/share/os/AGENTS.md`，
也就是 `osctl agents` 打印的那份）被包含进 Agent 页，没有第二份拷贝。

- [架构地图与单一事实来源规则](docs/architecture.md)
- [游戏内菜单与 HUD 叠加层](docs/ingame.md)
- [实机验证清单](docs/hardware-validation.md)
- [0.5.3 发布说明](docs/release-0.5.3.md)
- [0.5.2 发布说明](docs/release-0.5.2.md)
- [0.5.1 发布说明](docs/release-0.5.1.md)
- [0.5.0 发布说明](docs/release-0.5.0.md)
- [0.4.0 发布说明](docs/release-0.4.0.md)
- [Agent 控制设计](docs/agent-control.md)
- [设备上打印的 agent 手册](os/overlay/usr/share/os/AGENTS.md)
- [存档共享](docs/saveshare.md)
- [主题](docs/themes.md)
- [元数据刮削](docs/scraper.md)
- [为什么用 32 位 RetroArch](docs/retroarch-arch.md)
- [H700 同类系统与自动存档/恢复](docs/h700-peers.md)

## 致谢与许可

- 作者：[@aoxzh](https://x.com/aoxzh)。欢迎在 X 关注：
  <https://x.com/aoxzh>。
- Fork 自 [BaseOS](https://github.com/pvaibhav/BaseOS)，作者 pvaibhav；
  `os/` 目录从上游导入，`os/UPSTREAM` 记录 commit。
- RetroArch 是 GPLv3；libretro 核心和厂商二进制有各自许可。它们**不在**本
  仓库和发布镜像里，`tools/stock/make_runtime.sh` 从原厂 mod 镜像中提取。
- 图标由开放图标集生成；见 `tools/icons/` 和各 pack 随附的许可文件。
- 启动器源码许可：见 [`LICENSE`](LICENSE)。
