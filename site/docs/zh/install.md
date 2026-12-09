# 安装与更新

## 需要

- 一台 Anbernic **RG CubeXX**，或其他你愿意自己验证的 H700 掌机。本项目实机验证过的是 CubeXX。
- 一张 microSD。一张就够。第二张可以只放游戏。
- 读卡器，以及 balenaEtcher、Raspberry Pi Imager 或 `dd`。
- [Releases](https://github.com/aoxzh/tsuchios/releases/latest) 里的 `tsuchios-rgcubexx-<version>.img.zip`。

## 刷机

!!! warning
    刷写会清空这张卡。

1. 下载 `.img.zip` 并解压。和 `SHA256SUMS.txt` 对一下校验。
2. 把 `.img` 刷到卡上。
3. 插到 **TF1**（系统卡槽）开机。第一次会扩展数据分区，然后进入启动器。
4. 游戏放在游戏卡（TF2）的 `Roms/<机种>/`，只有一张卡时就放在同一张卡上。封面可以放在 ROM 旁边的 `Imgs/<名字>.png`。
5. 改掉 SSH 密码。默认是 `root`。在设备上：**系统 → SSH**。或者在入网之前改系统卡上 `baseos.conf` 的 `ssh_password=`。

只有一张卡时，它既是系统卡也是游戏卡：`/mnt/sdcard` 可写，`/mnt/system` 只读。

## 更新（A/B）

系统有两个槽。更新写进你现在没在跑的那个槽。新槽如果一直起不来，后面的开机还会退回旧槽。

1. 把 `tsuchios-rgcubexx-<version>.bosupd` 拷到游戏卡的**根目录**。
2. 重启。更新程序写入空闲槽、校验，下一次开机切换过去。旧槽还在。
3. 从 0.3.x 升上来还需要 pack。把 `tsuchios-rgcubexx-<version>-pack.zip` 里的内容拷到 `/mnt/system`。先让卡可写：

```sh
osctl syscard rw
# 把 pack 里的 System/ 和 tsuchi/ 拷到 /mnt/system
osctl syscard ro
```

`.bosupd` 只更新根文件系统。启动器、英文字符串、HUD 和主题在卡包里。

设置、存档和 SSH 密钥在 `/data`，更新不会动。更新后第一次开机如果黑屏，再按一次电源。连续失败是 A/B 判定「新槽不行」并退回的方式。

Agent 可以：

```sh
osctl update <网址或文件> --reboot
```

## 只更新启动器

系统已经是当前版本、只想换启动器或资源时，用 `-pack.zip`。同样是 `osctl syscard rw`、拷贝、`osctl syscard ro`、`osctl frontend restart`。

## 游戏运行时

发布镜像不附带 RetroArch、libretro 核心、ROM 或原厂应用。本项目测过的运行时是社区版全志 H700 原厂系统修改里的 32 位 RetroArch：

- [Anbernic-H700-RG-xx-StockOS-Modification](https://github.com/cbepx-me/Anbernic-H700-RG-xx-StockOS-Modification/releases)
- 官方固件：<https://win.anbernic.com/download/>

在电脑上挂载那份 rootfs 和 appfs，然后：

```sh
bash tools/stock/make_runtime.sh --root /mnt/stock --appfs /mnt/appfs
```

把 `work/stock/` 拷到系统卡的 `/mnt/system/stock/`。PPSSPP、Drastic 和其他原厂应用只有二进制真的在卡上时，才会出现在应用页。

## 东西放在哪

| 路径 | 内容 |
|---|---|
| `/mnt/system` | 系统卡。启动器、资源、可选的原厂运行时。`osctl syscard rw` 之前是只读。 |
| `/mnt/sdcard` | 游戏卡。`Roms/`、`Saves/`、截图。 |
| `/data` | 设置、历史、合集、SSH 密钥、日志。更新后还在。 |
| `/data/os/boot.log` | 开机记录。设备起不来时，先读这个，再决定要不要重启。 |
