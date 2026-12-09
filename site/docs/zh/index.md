# TsuchiOS

TsuchiOS 是给全志 H700 掌机用的一个小系统，在 **RG CubeXX**（720×720）上验证过。
开机大约两秒进启动器。没有 Android，没有桌面，也不需要账号。

它同时给两种用法：

- **你在机器上用。** 游戏列表、封面、合集、主题、Wi-Fi、待机、暂停菜单。
- **Agent 通过 SSH 用。** 设备自己带说明书。第一条命令是 `osctl doctor`。
  按键能做的事，`osctl ui key` 也能做。

作者 [@aoxzh](https://x.com/aoxzh)。当前版本：**0.4.0**。

## 下载

最新文件在
[GitHub Releases](https://github.com/aoxzh/tsuchios/releases/latest)。

| 文件 | 用途 |
|---|---|
| `tsuchios-rgcubexx-<version>.img.zip` | 刷一次到系统卡（TF1）。 |
| `tsuchios-rgcubexx-<version>.bosupd` | A/B 更新。拷到卡根目录再重启。 |
| `tsuchios-rgcubexx-<version>-pack.zip` | 只更新启动器和资源，不重刷系统。 |

旁边有 `SHA256SUMS.txt`。刷之前对一下。

发布镜像里**没有** RetroArch、核心、ROM 和原厂固件。要这些的话，看
[安装与更新](install.md)。

## 从这里开始

1. [安装与更新](install.md) — 刷卡，以及之后怎么更新还不丢存档。
2. [界面导览](tour/index.md) — 每个界面是干什么的。
3. [导览地图](tour/map.md) — 所有页面，以及怎么打开。
4. [热键](hotkeys.md) — 启动器里和游戏里的按键。
5. [Agent 控制](tour/agent.md) — 先看、再动、再核对。

## 和 MustardOS 不一样、而且要留着的

MustardOS（muOS）是「完整掌机系统」的参照。TsuchiOS 不是它的移植。这些是故意留下的：

- 大约两秒开机，A/B 槽失败可以退回。
- 中文和拼音是找游戏的一种方式，不是后贴的翻译。
- 一个静态启动器，直接画到 framebuffer，不依赖 SDL。
- 启动器崩了，agent 仍然能通过 `osctl` 操作设备。

还比 muOS 薄的地方在[路线图](roadmap.md)，按仓库里的对照表写，不按愿望写。
