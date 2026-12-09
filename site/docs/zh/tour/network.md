# 网络与 SSH

**应用 → 系统** 是一份短列表：网络、蓝牙、显示、声音、时间、存储、关于、SSH、重启、关机。

在 **显示** 和 **声音** 上按左右，可以直接改亮度和音量。**时间** 上按 **A** 请求 NTP 对时。**存储** 或 **关于** 打开关于页（剩余空间、总游戏时长、玩得最多的六款）。

## Wi-Fi

**系统 → 网络** 扫描。选一个网络，在屏幕键盘上输入密码，**A** 连接。

```sh
osctl wifi status
osctl wifi connect "<ssid>" "<密码>"
```

密码存在设备上的 supplicant 配置里。没有云账号。SSH 密码还是默认的 `root` 时，`osctl doctor` 会一直提醒。

## 蓝牙

**系统 → 蓝牙** 扫描、配对、连接。对方要 PIN 或确认码时，按 **SELECT** 打开同一套键盘，**A** 提交。

Just Works 配对不需要这一步。**Y** 再扫一次。

## SSH

SSH 默认开着，这样 agent 能接管一台新设备。名字是 `tsuchi.local`（mDNS）。同一网络上的第二台是 `tsuchi-2.local`。

SSH 页（系统 → SSH，或应用列表里的 SSH 服务）：

- **A** 开关服务。
- **X** 改密码。

不要从远程会话里关掉 SSH 或 Wi-Fi，否则你会失去这台设备。如果开机前已经插着数据线，USB 仍然可用：`adb shell osctl info`。

密钥登录，做一次：

```sh
ssh root@tsuchi.local "osctl ssh add-key '$(cat ~/.ssh/id_ed25519.pub)'"
```

## 时间

系统页可以请求 NTP。**设置 → 日期与时间** 手动设时钟；设了之后会关掉网络对时，直到你再同步一次。时区是另一行，22 个。

## 关于

关于页是设备身份、存储和游戏时长。`osctl ui screen about` 打开同一页。`osctl activity` 按玩得最久的顺序打印同一份 `playtime.txt`，不改文件。这两条都不改设置。
