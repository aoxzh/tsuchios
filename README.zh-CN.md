# TsuchiOS

[English](README.md) | **简体中文**

专为 Anbernic H700 掌机打造的轻量级 Linux 系统：开机快、无冗余依赖，开箱即支持 AI Agent 远程操控。

作者 [@aoxzh](https://x.com/aoxzh) · [在 X 关注](https://x.com/aoxzh) · [下载最新版](../../releases/latest) · [在线文档](https://aoxzh.github.io/tsuchios/zh/)

TsuchiOS 是一套完整的掌机操作系统，由三部分组成：基于 Anbernic H700 内核的精简 BusyBox 系统、直接绘制到 720×720 帧缓冲（framebuffer）的纯 C 启动器，以及一套供人和 AI Agent 共同使用的命令行控制面 `osctl`。整个系统没有 Android、没有 systemd，也没有臃肿的桌面环境。

按下电源键，大约两秒就能进入游戏列表；此时 SSH、JSON 控制接口以及设备内置的操作手册都已经就绪。

![TsuchiOS 主界面（Material 图标包）](docs/img/home-ai.png)

## 下载

当前最新版本：**0.5.9**（[更新日志](docs/release-0.5.9.md) · [5 分钟快速上手](https://aoxzh.github.io/tsuchios/zh/quickstart/)）。请前往 [Releases 页面](../../releases/latest) 获取：

| 文件 | 说明 |
|---|---|
| `tsuchios-rgcubexx-<版本>.img.zip` | 完整系统镜像，首次使用刷入 TF1 系统卡，包含系统、启动器和游戏内 HUD。 |
| `tsuchios-rgcubexx-<版本>.bosupd` | A/B 升级包，放到游戏卡根目录后重启即可自动更新。 |
| `tsuchios-rgcubexx-<版本>-pack.zip` | 仅包含启动器和界面资源，适合已有系统的卡无损更新前端。 |

发布页附带 `SHA256SUMS.txt` 校验文件。当前已实机验证的机型为 **RG CubeXX（720×720）**；基于上游 BaseOS 的设备定义，代码已完成对全部 11 款全志 H700 机型（含 RG35XX Plus/H/Pro/SP、RG40XX H/V、RG34XX/SP、RG SP、RG28XX）的屏幕双线性缩放/旋转、摇杆导航、翻盖霍尔休眠、单/双环 RGB 及无无线模块适配（详见 [H700 多机型适配说明](docs/h700-devices.md)），除 RG CubeXX 外其余机型仍有待实机验证。

## 主要特性

- **直接绘制，轻量流畅**：启动器直接向 `/dev/fb0` 写入 ARGB 画面，不经过 X11、Wayland 或合成器，待机时 CPU 占用率极低。
- **为 720×720 方屏打造，并适配全系 H700 屏幕**：顶部机种栏、右侧封面预览、全页面统一的实体按键胶囊提示。640×480、720×480 屏幕自动启用定点双线性缩放与黑边居中，RG28XX（480×640 竖屏）自动逆时针旋转 90° 输出，HDMI 则保持居中的 720×720 画面。
- **省心的游戏库管理**：同时扫描 TF1/TF2 两张卡上的 `Roms/<机种>/`，自动折叠 `.m3u`/`.cue`/`.gdi` 多碟关联文件，还能为尚未建列表的 Disc 1 / Disc 2 组合生成 `.m3u`，兼容 EmulationStation 的 `gamelist.xml`，封面优先读取 `covers.pack` 或同目录的 `Imgs/<游戏名>.png`。
- **中文友好的搜索与浏览**：原生中英双语界面，支持拼音首字母、全拼及内置英文别名搜索；支持收藏、最多 8 个自定义合集、最近游玩、游玩时长统计、按名称/最近/时长排序，以及 `L2`/`R2` 字母快速跳转（中文标题按拼音首字母分组）。
- **外观定制与无障碍**：内置多套主题配色和四套图标包（Classic、Material、Phosphor、Lucide），支持 115% 大字模式、高对比度、减少动画，并可通过主题管理器导入本地目录、`.zip` 主题包或自定义在线目录。
- **顺手的游玩体验**：支持按机种配置滤镜和遮罩、按单游戏指定核心、带预览/删除/恢复的即时存档管理、游戏内 HUD、音量/亮度实时提示、`MENU + SELECT` 快捷菜单、`MENU` 原生 RetroArch 菜单、视频预览及可选元数据刮削。
- **免客户端局域网传存档**：开启后在局域网 `:8787` 端口提供网页服务，电脑或手机打开浏览器即可收发存档，不需要账号、云盘或额外软件。
- **完整的系统工具**：支持 Wi-Fi、蓝牙（含 Just Works 及 PIN/配对码输入）、SSH 开关与改密、电量/音量/亮度调节、保持联网的待机模式、U 盘导出模式、A/B 系统升级，以及一键将配置备份到游戏卡（**应用 → 维护** 或 `osctl backup`）。
- **可靠的远程控制面**：`osctl` 位于系统 rootfs 中而非游戏卡上，即使启动器崩溃、拔掉游戏卡或系统卡处于只读状态，依然可以通过 SSH/ADB 排查和恢复。

## 界面预览

以下截图均使用原创占位图和演示游戏库生成，不包含任何商业 ROM 或封面素材。

| 游戏列表 | 系统设置 |
|---|---|
| ![](docs/img/game-list-en.png) | ![](docs/img/settings-en.png) |
| 关于本机 | SSH 远程控制 |
| ![](docs/img/about-en.png) | ![](docs/img/ssh-en.png) |

![电源菜单](docs/img/power-menu.png)

## 安装与升级

### 准备工作

- 一台 Anbernic **RG CubeXX**（已实测）或其他 H700 掌机。
- 至少一张 microSD 卡（单卡、双卡方案均支持）。
- 读卡器及写盘工具（balenaEtcher、Raspberry Pi Imager 或 `dd`）。
- 发布包中的 `tsuchios-rgcubexx-<版本>.img.zip`。

### 首次刷机

1. 从 [Releases](../../releases/latest) 下载 `.img.zip` 并解压。
2. 将 `.img` 写入 microSD 卡（**会清空卡上原有数据**）。
3. 插入 **TF1** 卡槽开机。首次启动会自动扩展 `/data` 数据分区，随后进入启动器。
4. 将游戏放入 TF2（单卡用户放入同一张卡）的 `Roms/<机种>/` 目录；如需自定义封面，放在同级 `Imgs/<游戏名>.png`。
5. *（可选）* 如需运行模拟游戏，请按下方[原厂游戏运行时](#原厂游戏运行时)说明提取并放入 32 位 RetroArch 运行时。
6. 建议及时修改默认 SSH 密码（初始为 `root`）：可在掌机上进入 **系统 → SSH** 修改，或直接编辑 TF1 系统卡上的 `baseos.conf` 中的 `ssh_password=`。

### A/B 系统升级

1. 将 `tsuchios-rgcubexx-<版本>.bosupd` 复制到游戏卡**根目录**。
2. 重启掌机。系统会自动把更新写入当前未使用的分区槽位，校验通过后在下次启动切换生效，同时保留旧槽位用于回滚。
3. 若从 0.3.x 升级，或希望同步更新启动器与界面资源，还需把 `tsuchios-rgcubexx-<版本>-pack.zip` 解压复制到 `/mnt/system`：
   ```sh
   osctl syscard rw
   # 将 pack 中的 System/ 和 tsuchi/ 复制到 /mnt/system
   osctl syscard ro
   ```
   `.bosupd` 仅更新系统 rootfs，启动器程序、双语词表、HUD 与主题资源都放在卡上的 pack 里。

你的系统设置、游戏存档和 SSH 公钥全部保存在 `/data` 分区，升级不会丢失。如果升级后首次开机黑屏，重新开关机即可——连续启动失败后，A/B 保护机制会自动回滚到上一个正常槽位。

### 原厂游戏运行时

出于版权与许可考虑，TsuchiOS **不会**在仓库或镜像中附带 RetroArch、模拟核心、BIOS、ROM 或厂商专有程序。当前测试使用的是社区 Anbernic H700 Stock OS Modification 中的 32 位 RetroArch 1.22：

- 社区原厂修改版：<https://github.com/cbepx-me/Anbernic-H700-RG-xx-StockOS-Modification/releases>
  （RG CubeXX 对应文件：`RGCUBEXX-V1.0.7-BASE-20260525-mod-v3.9.9.7z.001` 与 `.002`）
- Anbernic 官方固件：<https://win.anbernic.com/download/>

在 Linux 或 WSL 下挂载原厂镜像的 rootfs 和 appfs，运行提取脚本：

```sh
bash tools/stock/make_runtime.sh --root /mnt/stock --appfs /mnt/appfs
```

将生成的 `work/stock/` 目录复制到 TF1 的 `/mnt/system/stock/`。如果原厂镜像里包含 PPSSPP、Drastic 或 OpenBOR，脚本会一并提取；启动器只在检测到对应可执行文件时才显示这些入口。

## AI Agent 与自动化控制

TsuchiOS 从设计之初就面向 AI Agent 协作：设备自带操作手册、JSON 格式的能力清单以及操作审计日志，大模型连上设备后可以先自查能力与状态，再安全执行操作。

### 连接与自检

```sh
ssh root@tsuchi.local osctl doctor   # 系统健康检查与诊断信息（JSON）
ssh root@tsuchi.local osctl agents   # 查看设备自带的 Agent 手册（Markdown）
ssh root@tsuchi.local osctl ai       # 获取能力清单（JSON）
```

默认 SSH 密码为 `root`，推荐先配置公钥免密登录：

```sh
ssh root@tsuchi.local "osctl ssh add-key '$(cat ~/.ssh/id_ed25519.pub)'"
```

没有 Wi-Fi 时，插上 USB 同样可以通过 ADB 操作：`adb shell osctl info`。设备上的手册源文件位于 `os/overlay/usr/share/os/AGENTS.md`，与 `osctl agents` 输出完全一致。

常用命令示例：

```sh
osctl info
osctl doctor
osctl shot                           # 截屏，返回包含文件路径的 JSON
osctl ui state
osctl ui screen apps
osctl ui key down down a
osctl ui launch 1942
osctl settings set brightness 70
osctl power sleep                    # 待机但保持 Wi-Fi/SSH 在线
osctl game save
osctl save on                        # 启动局域网存档共享（:8787）
osctl update <url|file> --reboot     # 执行 A/B 更新
osctl logs agent                     # 查看历史 Agent 操作日志
```

所有查询类命令均输出标准 JSON，退出码约定清晰：`0` 成功、`1` 执行失败、`2` 参数错误、`3` 启动器未运行。执行 `osctl help --json` 可列出完整命令表。

### Claude Code Skill

仓库已内置 `.claude/skills/tsuchi-device/SKILL.md`，直接由设备手册生成，避免文档和实机脱节：

```sh
sh tools/os/sync-skill.sh            # 修改 AGENTS.md 后重新同步
```

- **当前仓库内使用**：用 Claude Code 打开本仓库即可自动加载 `.claude/skills/tsuchi-device/SKILL.md`。
- **全局安装（所有项目生效）**：
  ```sh
  mkdir -p ~/.claude/skills
  cp -r .claude/skills/tsuchi-device ~/.claude/skills/
  ```
  Windows PowerShell：
  ```powershell
  New-Item -ItemType Directory -Force "$env:USERPROFILE\.claude\skills" | Out-Null
  Copy-Item -Recurse .claude\skills\tsuchi-device "$env:USERPROFILE\.claude\skills\"
  ```
- **其他 Agent（Codex、Cursor、Aider 等）**：直接让它们阅读 `os/overlay/usr/share/os/AGENTS.md`，或在设备上运行 `osctl agents`。

### MCP Server

`tools/tsuchi-mcp/tsuchi_mcp.py` 将 `osctl` 的能力封装为 81 个 MCP 工具，支持 SSH 与 ADB 两种通道，截图会直接返回 PNG 图片。需要 Python 3 环境；`paramiko` 为可选依赖——安装后支持密码和密钥登录，未安装时自动回退到系统 `ssh`/`scp` 批处理模式（需先通过 `osctl ssh add-key` 配置公钥）。

将以下配置添加到 Claude Code（`.mcp.json`）、Claude Desktop 或其他 MCP 客户端中（注意替换为脚本的绝对路径）：

```json
{
  "mcpServers": {
    "tsuchi": {
      "command": "python3",
      "args": ["/absolute/path/to/tsuchios/tools/tsuchi-mcp/tsuchi_mcp.py"],
      "env": {
        "TSUCHI_HOST": "tsuchi.local",
        "TSUCHI_USER": "root",
        "TSUCHI_KEY": "/path/to/id_ed25519"
      }
    }
  }
}
```

支持的环境变量：

| 变量 | 说明 |
|---|---|
| `TSUCHI_HOST` | 主机名或 IP（默认 `tsuchi.local`） |
| `TSUCHI_USER` | SSH 用户名（默认 `root`） |
| `TSUCHI_KEY` | SSH 私钥路径 |
| `TSUCHI_PASS` | SSH 密码（默认 `root`，需安装 `paramiko`） |
| `TSUCHI_TRANSPORT` | 传输方式：`ssh`（默认）或 `adb` |
| `TSUCHI_PORT` | SSH 端口（默认 `22`） |

### 推荐的 Agent 工作流

1. **先查状态**：运行 `osctl doctor`、`osctl info` 或 `osctl ui state` 确认设备现状。
2. **通过控制面操作**：优先使用 `osctl ui key`、`osctl ui screen`、`osctl ui launch` 和 `osctl settings`，不要直接手改配置文件。
3. **核对结果**：用 `osctl shot` 截屏确认画面，或再次读取 `osctl ui state`。
4. **可追溯**：所有修改系统状态的命令都会自动追加到 `/data/os/agent.log`，可随时用 `osctl logs agent` 回看。

启动器采用同步请求/确认协议，`osctl ui key` 会等到界面真正处理完按键后才返回，确保脚本化操作稳定可复现。如果启动器异常退出，命令会返回退出码 `3`，执行 `osctl frontend restart` 即可拉起。

## 安全与隐私

为了让你或 Agent 刷完卡就能直接连上设备，系统默认开启了 SSH 和 ADB，且初始密码为 `root`。接入公共或不可信网络之前请务必修改密码——在修改之前，`osctl doctor` 会持续给出提醒。

- 无遥测上报、无账号体系、无云端依赖。
- 联网请求仅限于 NTP 对时，以及你自己配置的元数据刮削器和主题目录地址。
- 局域网存档共享与网页状态页均不设密码，请仅在可信局域网内使用，用完及时关闭。
- 每条修改状态的 `osctl` 命令都会连同时间、命令内容和来源地址一起写入 `/data/os/agent.log`。

## 从源码构建

### 交叉编译启动器

```sh
sudo apt install gcc-aarch64-linux-gnu libc6-dev-arm64-cross linux-libc-dev-arm64-cross
python3 tools/build_cross.py --smoke
```

也可以在 Linux 上直接用交叉编译器编译：

```sh
aarch64-linux-gnu-gcc -O2 -static -Isrc -o work/cross/tsuchi src/*.c -lm -lpthread
```

### 打包前端资源（pack）

```sh
python3 tools/make_dist.py --from <卡或资源目录>
```

输出目录包含 `System/`（卡侧脚本与启动器程序）和 `tsuchi/`（字体、图标、音效、翻译、主题与 HUD），它是 C 启动器与底层 OS 镜像之间的唯一接口。

### 构建完整 OS 镜像与 `.bosupd`

```sh
# 首次运行会自动下载公共 prepared bundle，不需要准备原厂镜像
# rootfs -> QEMU 冒烟测试 -> 磁盘镜像 -> 注入启动器 -> .bosupd
TSUCHI_PACK=$PWD/work/dist/tsuchi sh os/build-tsuchios.sh rgcubexx
```

构建环境需要 Linux 或 WSL，并安装 Docker 与 QEMU/binfmt。产物输出位置：

```text
os/work/rgcubexx/tsuchios-rgcubexx-<版本>.img.zip
os/work/rgcubexx/tsuchios-rgcubexx-<版本>.bosupd
```

`os/manifest/prepared/` 锁定了公开的 prepared bundle 清单，整个镜像构建过程可复现。

## CI 自动构建

仓库中的 `.github/workflows/build.yml` 负责自动化测试与发版：

- 每次 push 或 PR 自动执行仓库规范检查、主机端测试套件以及静态 aarch64 启动器交叉编译；
- 推送 tag 或手动触发时，拉取公共 prepared bundle，打包前端资源，通过 Docker/QEMU 构建完整镜像与 `.bosupd` 更新包，并上传全部三个产物；
- 推送 `v*` 标签时自动创建并发布 GitHub Release。

整个镜像构建流程只需标准 GitHub Ubuntu runner，无需配置额外 Secret。本地测试方法详见 [CONTRIBUTING.md](CONTRIBUTING.md)。

## 实机验证记录

已于 2026-11-28 在真实 **RG CubeXX**（720×720，双卡）上完成以下验证：

- 冷启动、framebuffer 显示、手柄按键输入与截屏
- 91 个 libretro 核心（`osctl cores`）
- 英文界面与双语存档共享页面
- 游戏内静态 HUD 与音量/亮度实时 `SHOW_MSG` 提示
- 局域网存档上传与下载
- 蓝牙扫描及 PIN 配对码输入页
- A/B OTA 升级（0.3.2 → 0.3.3 → 0.4.0）

待实机进一步确认的项目：640×480 / 720×480 / 480×640 黑边缩放（坐标计算已由 `tools/tests/test-scale.sh` 覆盖）、真实蓝牙手柄/耳机的完整 PIN 配对流程，以及放入原厂应用目录后的 PPSSPP / Drastic / OpenBOR 启动（本次实机验证用的原厂镜像仅包含 RetroArch）。

## 文档站点与技术资料

完整双语用户手册（刷机教程、界面逐页介绍、热键速查与路线图）：

**<https://aoxzh.github.io/tsuchios/zh/>**

在仓库根目录本地预览文档站点：

```sh
python3 -m pip install -r site/requirements.txt
python3 -m mkdocs serve -f site/mkdocs.yml
```

`.github/workflows/docs.yml` 会在每次 PR 时校验文档构建，并在合入 `main` 后自动部署到 GitHub Pages（仓库 **Settings → Pages** 来源需选择 **GitHub Actions**）。其中 Agent 页面直接引用 `os/overlay/usr/share/os/AGENTS.md`，避免维护两份内容。

仓库内技术文档：

- [架构地图与单一事实来源规则](docs/architecture.md)
- [游戏内菜单与 HUD 叠加层](docs/ingame.md)
- [实机验证清单](docs/hardware-validation.md)
- 发布说明：[0.5.9](docs/release-0.5.9.md) · [0.5.8](docs/release-0.5.8.md) · [0.5.7](docs/release-0.5.7.md) · [0.5.6](docs/release-0.5.6.md) · [0.5.5](docs/release-0.5.5.md) · [0.5.4](docs/release-0.5.4.md) · [0.5.3](docs/release-0.5.3.md) · [0.5.2](docs/release-0.5.2.md) · [0.5.1](docs/release-0.5.1.md) · [0.5.0](docs/release-0.5.0.md) · [0.4.0](docs/release-0.4.0.md)
- [Agent 控制面设计](docs/agent-control.md) · [设备内置 Agent 手册](os/overlay/usr/share/os/AGENTS.md)
- [存档共享](docs/saveshare.md) · [主题系统](docs/themes.md) · [元数据刮削](docs/scraper.md)
- [为什么选用 32 位 RetroArch](docs/retroarch-arch.md) · [H700 同类系统与存档/续玩调研](docs/h700-peers.md)

## 致谢与许可

- 作者：[@aoxzh](https://x.com/aoxzh)（[X / Twitter](https://x.com/aoxzh)）。
- 底层系统 Fork 自 pvaibhav 的 [BaseOS](https://github.com/pvaibhav/BaseOS)，上游提交记录见 `os/UPSTREAM`。
- RetroArch 采用 GPLv3 协议，各 libretro 核心及厂商应用遵循各自许可，均**不包含**在本仓库或发布镜像内，需通过 `tools/stock/make_runtime.sh` 从原厂镜像自行提取。
- 图标包基于开源图标集构建，详见 `tools/icons/` 及各图标包附带的许可文件。
- 启动器源码许可协议见 [`LICENSE`](LICENSE)。
