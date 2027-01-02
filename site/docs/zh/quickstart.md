# 5 分钟零折腾上手指南

> 目标：**不用一个个手动找模拟器、不用手动算分区偏移、不用手建 20 个文件夹**，三步就能从空白卡直接开玩。

## 总览：只需要三步

1. **刷入 TsuchiOS 并开机一次** — 系统会自动扩容，并在游戏卡上自动建好全套 `Roms/`、`Bios/`、`Saves/`、`Screenshots/`、`Cheats/` 目录。
2. **一次装完 91 个模拟器核心** — 不用逐个装核心，从原厂 H700 固件提取一次打包即可（一条命令全自动完成，或直接把 `stock/` 拖进游戏卡根目录，免 SSH）。
3. **拖入游戏 ROM 和 BIOS** — 插卡即玩，在掌机里 **应用 → 模拟器核心** 可一眼确认哪些机种已经就绪。

---

## 第一步：刷卡并开机一次（自动建好所有目录）

1. 从 [Releases 页面](https://github.com/aoxzh/tsuchios/releases/latest) 下载 `tsuchios-rgcubexx-<版本>.img.zip` 并解压。
2. 用 [Raspberry Pi Imager](https://www.raspberrypi.com/software/) 或 [balenaEtcher](https://etcher.balena.io/) 将 `.img` 写入 microSD 卡。
3. 将卡插进掌机 **TF1**（如果使用双卡方案，把空白 FAT32/exFAT 游戏卡同时插进 **TF2**），开机一次。
4. 首次开机会自动完成两件事：
   - 扩展存储空间到整张卡；
   - 自动在游戏卡创建好 `Roms/FC`、`Roms/SFC`、`Roms/GBA`、`Roms/PS`、`Roms/PSP`、`Roms/NDS` 等 19 个常用机种目录，以及 `Bios/`、`Saves/`、`Screenshots/`、`Cheats/`。

!!! tip "不想插卡前手动建目录？"
    哪怕你后面换了一张新游戏卡，只要进掌机 **应用 → 模拟器核心** 按 **`X`（初始化目录）**，就会一键补齐全部文件夹。

---

## 第二步：一次装完全部模拟器（三种最省事的方法）

因为开源许可限制，系统镜像本身不打包 RetroArch 和专有模拟核心。不过**你完全不需要一个个手动下载模拟器**——Anbernic H700 原厂系统修改版里已经带齐了 **RetroArch 1.22 + 91 个核心 + 700 多个滤镜 + PPSSPP + Drastic**，一次全部到位。

先准备一份 H700 原厂系统修改版镜像（`.img` / `.img.gz` / `.img.xz` / `.zip` 都可以，无需手动解压）：

- 社区修改版（推荐）：[Anbernic-H700-RG-xx-StockOS-Modification Releases](https://github.com/cbepx-me/Anbernic-H700-RG-xx-StockOS-Modification/releases)
- 官方固件：<https://win.anbernic.com/download/>

然后任选下面**最顺手的一种方式**：

### 方式 A：一条命令自动提取并无线推送到掌机（最省心，Linux / WSL）

不需要手算分区偏移，也不需要手动 `mount` 或 `osctl syscard rw`：

```sh
sudo bash tools/stock/make_runtime.sh --image <下载的镜像文件> --push tsuchi.local
```

这条命令会自动完成：识别镜像内分区 → 提取全部 91 个核心与 PPSSPP/Drastic → 解锁 TF1 → 推送到掌机 → 重新加锁 → 自动重启启动器。

### 方式 B：一条命令直接写入读卡器里的 SD 卡（不用连 Wi-Fi / SSH）

把游戏卡（TF2）或单卡插回电脑读卡器，运行：

```sh
sudo bash tools/stock/make_runtime.sh --image <下载的镜像文件> --card /media/$USER/TSUCHIOS
```

脚本会自动把 `stock/` 写进卡根目录并补齐全部 `Roms/` 与 `Bios/` 目录。

### 方式 C：免 SSH 拖拽安装（适合日常直接插拔 TF2 的用户）

如果你已经有提取好的 `stock/` 目录或 `tsuchi-runtime.tar.gz` 压缩包：

- **直接拷文件夹**：把 `stock/` 复制到**游戏卡（TF2）根目录**（即 `/mnt/sdcard/stock/`），插回掌机就能直接运行，完全不用动只读的 TF1 系统卡！
- **或拷压缩包自动装**：把 `tsuchi-runtime.tar.gz`（用 `--archive work/tsuchi-runtime.tar.gz` 生成）复制到游戏卡根目录后**重启一次**，开机会自动解压安装并把压缩包改名为 `.installed`。

!!! info "怎么确认模拟器已经装好了？"
    开机首次设置向导里的 **模拟器核心** 行，或 **应用 → 模拟器核心** 页面，都会直接显示绿色 **「已就绪 · 91 个核心」** 以及每个主流机种的就绪状态。

---

## 第三步：放入游戏 ROM、BIOS 和金手指

把卡插回电脑（或开启 **设置 → U 盘模式** 连线），把文件放进对应的文件夹即可：

| 机种 | 放 ROM 的目录 | 常见格式 | 默认核心 | 需要 BIOS？ |
|---|---|---|---|---|
| 红白机 (FC / NES) | `Roms/FC/` | `.nes` `.zip` | `fceumm` | 不需要 |
| 超级任天堂 (SFC / SNES) | `Roms/SFC/` | `.sfc` `.smc` `.zip` | `snes9x2005_plus` | 不需要 |
| GB / GBC | `Roms/GB/` `Roms/GBC/` | `.gb` `.gbc` `.zip` | `gambatte` | 不需要 |
| GBA | `Roms/GBA/` | `.gba` `.zip` | `mgba` | 不需要 |
| 世嘉 MD / 街机 | `Roms/MD/` `Roms/NEOGEO/` `Roms/FBNEO/` | `.md` `.zip` | `genesis_plus_gx` / `fbneo` | 街机需要 `neogeo.zip` 等 |
| PlayStation (PS1) | `Roms/PS/` | `.chd` `.pbp` `.cue` `.m3u` | `pcsx_rearmed` | 建议放 `scph5501.bin` 到 `Bios/` |
| PSP | `Roms/PSP/` | `.iso` `.cso` `.chd` | `ppsspp` | 不需要 |
| Nintendo DS | `Roms/NDS/` | `.nds` `.zip` | `melonds` / Drastic | `bios7.bin` `bios9.bin` `firmware.bin` 放到 `Bios/` |
| N64 | `Roms/N64/` | `.z64` `.n64` `.v64` | `mupen64plus_next` | 不需要 |
| Dreamcast / Saturn | `Roms/DREAMCAST/` `Roms/SATURN/` | `.chd` `.gdi` `.cue` | `flycast` / `yabasanshiro` | Saturn 建议放 `sega_101.bin` 到 `Bios/` |

### 几个省事的小技巧

- **BIOS 直接放 `Bios/` 就行**：不用折腾只读的 TF1 系统卡！把 BIOS 文件直接放进游戏卡根目录的 **`Bios/`**，TsuchiOS 会在启动游戏时自动与原厂固件合并生效。在 **应用 → 模拟器核心** 按 **`Y`** 可以随时自检缺哪些 BIOS。
- **多碟 PS1/Saturn 游戏一键合并**：把 `游戏 (Disc 1).chd`、`游戏 (Disc 2).chd` 放进 `Roms/PS/` 后，到 **应用 → 多碟列表** 按 **`A`** 自动生成 `.m3u`，列表里只会显示一项。
- **金手指开关**：把同名的 `<游戏名>.cht` 放到 ROM 同目录，选中游戏按 **`X` → 金手指** 即可逐项勾选开关。
- **截图与存档位置**：游戏内截图统一保存在 `Screenshots/`，可在掌机 **应用 → 截图** 和网页控制台（`8765`）直接浏览；即时存档保存在 `Saves/`，可在 **应用 → 存档管理** 预览、恢复或删除。

---

## 1 分钟常见排查

- **点游戏没反应 / 提示未找到模拟器？**
  去 **应用 → 模拟器核心** 看顶部横幅：如果显示黄色「尚未安装模拟器运行时」，说明还没拷贝 `stock/`（按上面第二步任选一种方式放进 TF1 或 TF2 即可）。
- **PS1 / NDS / Saturn 启动黑屏？**
  在 **应用 → 模拟器核心** 按 **`Y`** 打开固件检查，把标红缺失的 BIOS 放进游戏卡 `Bios/` 目录。
- **刚拷了新游戏但列表里还没看到？**
  在 **应用 → 维护** 执行 **重新扫描**，或重启一次启动器即可。
