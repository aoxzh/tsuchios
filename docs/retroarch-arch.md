# 32-bit 还是 64-bit RetroArch？—— 决策记录

> 结论：**游戏运行时用原厂 32 位 RetroArch**（`/mnt/system/stock/retroarch`），
> 不用 `retroarch64`。理由不是内存，是 **GPU 驱动只有 32 位**。

## 设备事实（2026-11-21 实测）

| 项 | 值 |
|---|---|
| SoC | Allwinner H700，4×Cortex-A53 @1.5GHz |
| 内存 | 973 MB 总，可用 ~823 MB |
| GPU | Mali-G31（Bifrost），厂商 blob **`libmali.so.0.20.0`，armhf 32 位，14.5 MB** |
| 原厂 userland | Ubuntu 22.04 multiarch：`/usr/lib/arm-linux-gnueabihf` + `/usr/lib32` + `/usr/lib/aarch64-linux-gnu` |
| 原厂 appfs 里的 RetroArch | `retroarch`（32 位 12.8 MB）**和** `retroarch64`（aarch64 14.7 MB）都在 |
| 原厂核心 | 91 个，全部是 **32 位**（`ELF 32-bit LSB ... ARM, EABI5`） |

关键一点：**aarch64 用户空间里没有 `libmali`**。`/usr/lib/aarch64-linux-gnu/libEGL.so.1`
是 Mesa 的 `libEGL_mesa`，也就是 llvmpipe 软件渲染。厂商 GPU 驱动只编了 32 位。

> **2026-11-22 更正**：上面这段只看了 `/usr/lib/aarch64-linux-gnu`，结论不对。原厂和
> BaseOS 镜像里**都有** 64 位 Mali 驱动：`/usr/lib/libmali.so.0`（aarch64，19 MB，fbdev
> winsys，外加 `libEGL.so.1` / `libGLESv2.so.2` 两个小 shim，见
> `os/manifest/harvest.list` 的 “GPU” 一节）。所以「64 位没有 GPU」不成立。
> 选 32 位 RetroArch 的结论仍然对，理由换成第 2 条：原厂 91 个核心全是 32 位。
> 这条更正对 PortMaster 很重要，见 `docs/settings-parity.md`。

BaseOS 自己的 `/usr/lib32/`（`libEGL.so.1`、`libSDL2-2.0.so.0`）正是为这些
32 位原厂程序准备的 —— 这不是巧合，是 BaseOS 的明确设计。

## 所以「为什么不用 64 位」

不是因为 1 GB 内存。1 GB 跑 aarch64 RetroArch 完全够（32 位地址空间上限 3 GB，
1 GB 机器用不到；实际 32 位还会因为指针小反而省几 MB）。

真正的三个原因：

1. **没有 aarch64 的 GPU 驱动。** aarch64 下只能走 Mesa llvmpipe（纯 CPU 软件
   光栅化）。720×720@60 的 GLSL 滤镜在 4×A53 上会把帧率打到个位数 —— 滤镜和
   遮罩全部失去意义。
2. **原厂 91 个核心全是 32 位。** 64 位要用 muOS 的 aarch64 核心集，两套核心
   二进制、两套配置、两倍维护量。
3. **要保住滤镜/遮罩就必须有真 GL。** 见下。

## 滤镜和遮罩：两套、来源不同、都不丢

TF1（卡一）上现在有两套：

| 目录 | 格式 | 谁读 | 保住的方式 |
|---|---|---|---|
| `/mnt/system/Shaders/` + `/mnt/system/Overlays/` | NextUI/MinUI 的 `minarch_nrofshaders=…` `.cfg` + `.glsl`（59 MB + 2.9 MB，来自 `dl/NextUI-base.zip`） | minarch | **原样留在卡一**。minarch 在 BaseOS 上段错误（SDL2 mali-fbdev 建窗口失败），所以这套现在用不上，但不删 —— 谁哪天启动 NextUI 就还是全的 |
| `/mnt/appfs/deep/retro/shaders/` + `overlays/` | RetroArch 的 `.glslp/.slangp` 预设（51 个目录、31 套遮罩） | 原厂 RetroArch | **随 32 位运行时一起部署**到卡一 `stock/`，RetroArch 直接认 |

也就是说：用 32 位 RetroArch 不会丢任何滤镜 —— 它用的是原厂 appfs 里
RetroArch 自己那套（更全：CRT、LCD、抗锯齿、边框遮罩）。NextUI 那套留在原地
不占额外空间。

> 附带结论：GLSL 滤镜必须走 GL。如果哪天被迫用 aarch64 + llvmpipe，
> 滤镜只能保留"能编译"，帧率不可用 —— 这是不能用 64 位的硬理由。

## 如果 32 位这条路走不通（备选顺序）

1. **32 位 RetroArch + `video_driver=gl`（首选）** — 真 GPU，滤镜可用。
2. **32 位 RetroArch + `video_driver=fbdev`（软件）** — 一定能出画面，但 GPU 不用，
   滤镜不可用；轻核心（FC/GBA/MD）够用，PSP/N64 不行。
3. **`retroarch64` + Mesa llvmpipe** — 能跑，全软件，只适合轻核心；作为
   "32 位栈彻底崩了" 的兜底，不作为默认。
4. 自研 libretro 宿主 —— **不做**。原厂栈已经验证可用，重写没有收益。

## 复现方式（GitHub 分发）

二进制不進仓库（RetroArch 是 GPLv3，核心各自有许可证）。仓库里只有
`tools/stock/make_runtime.sh`：在一台能挂载原厂镜像的机器上跑一次，从
`RGCUBEXX-…-mod-v3.9.9.img` 的 rootfs + appfs 里抽出运行时目录，再
`scp` 到卡一。具体见 `tools/stock/README.md`。
