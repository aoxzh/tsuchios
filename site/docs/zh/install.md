# 安装与更新

## 准备工作

- 一台 Anbernic **RG CubeXX**（项目实机验证机型），或其他愿意自行测试的 H700 掌机。
- 一张 microSD 卡（单卡即可使用；也可以准备第二张卡专门放游戏）。
- 读卡器以及写盘工具（balenaEtcher、Raspberry Pi Imager 或 `dd`）。
- 从 [Releases](https://github.com/aoxzh/tsuchios/releases/latest) 下载的 `tsuchios-rgcubexx-<version>.img.zip`。

## 首次刷机

!!! warning
    刷写镜像会清空整张 microSD 卡上的原有数据，请提前备份。

1. 下载 `.img.zip` 并解压，对照 `SHA256SUMS.txt` 核对校验值。
2. 将 `.img` 文件写入 microSD 卡。
3. 将卡插入 **TF1**（系统卡槽）后开机。首次启动会自动扩展 `/data` 分区，完成后进入启动器。
4. 把游戏 ROM 放进游戏卡（TF2）的 `Roms/<机种>/` 目录；单卡用户直接放在同一张卡上即可。如需显示自定义封面，请放到同级的 `Imgs/<游戏名>.png`。
5. 接入公共或不信任的 Wi-Fi 前，请先修改默认 SSH 密码（`root`）：可以在掌机上进入 **系统 → SSH** 修改，或者直接编辑 TF1 系统卡上的 `baseos.conf` 中的 `ssh_password=`。

单卡方案下，这张卡会同时承担系统卡和游戏卡的角色：`/mnt/sdcard` 挂载为可写用于存放游戏和存档，`/mnt/system` 默认保持只读以防误改。

## A/B 系统更新

TsuchiOS 采用双槽位设计：每次升级都会写入当前未运行的备用槽位。如果新系统无法正常启动，连续失败后会自动退回之前的可用槽位。

1. 将 `tsuchios-rgcubexx-<version>.bosupd` 复制到游戏卡的**根目录**。
2. 重启掌机。更新程序会自动刷写备用槽位并完成校验，下一次重启即切换至新系统。
3. 如果需要同步更新启动器、翻译词表、HUD 和主题（从 0.3.x 升级时必须执行），请将 `tsuchios-rgcubexx-<version>-pack.zip` 中的内容复制到 `/mnt/system`：

```sh
osctl syscard rw
# 将 pack 里的 System/ 和 tsuchi/ 复制到 /mnt/system
osctl syscard ro
```

`.bosupd` 只负责更新根文件系统，启动器程序与前端资源都存放在卡包（pack）中。

系统设置、游戏存档和 SSH 公钥全部保存在 `/data`，升级过程中不会被清除。如果更新后首次开机一直黑屏，重新开关机即可——连续启动失败后，A/B 保护机制会自动回滚到旧槽位。

如果习惯通过 SSH 或 Agent 远程操作，也可以一行命令完成更新：

```sh
osctl update <网址或本地路径> --reboot
```

## 仅更新启动器与资源

当底层系统已是最新版本、只想替换新版启动器或主题资源时，直接使用 `-pack.zip` 即可：依次执行 `osctl syscard rw`、覆盖文件到 `/mnt/system`、`osctl syscard ro`，最后运行 `osctl frontend restart` 生效。

## 提取原厂游戏运行时

出于许可合规考虑，发布镜像不包含 RetroArch、libretro 核心、ROM 或原厂专有程序。当前已验证的运行时来自社区 Anbernic H700 原厂系统修改版中的 32 位 RetroArch：

- [Anbernic-H700-RG-xx-StockOS-Modification 发布页](https://github.com/cbepx-me/Anbernic-H700-RG-xx-StockOS-Modification/releases)
- Anbernic 官方固件：<https://win.anbernic.com/download/>

在 Linux 或 WSL 电脑上挂载原厂镜像的 rootfs 和 appfs，运行提取脚本：

```sh
bash tools/stock/make_runtime.sh --root /mnt/stock --appfs /mnt/appfs
```

将生成的 `work/stock/` 目录复制到 TF1 的 `/mnt/system/stock/`。PPSSPP、Drastic 等原厂应用只有在检测到对应可执行文件时才会出现在应用列表中。

## 目录结构一览

| 路径 | 用途 |
|---|---|
| `/mnt/system` | 系统卡：存放启动器、界面资源及可选的原厂运行时，执行 `osctl syscard rw` 前默认只读。 |
| `/mnt/sdcard` | 游戏卡：存放 `Roms/`、`Saves/`、截图和设置备份。 |
| `/data` | 持久化数据分区：系统设置、游玩记录、合集、SSH 密钥与运行日志，系统更新后保留。 |
| `/data/os/boot.log` | 启动日志：遇到开机异常时，建议先查看此文件再决定是否重启。 |
