# 局域网存档共享（电脑 / 游戏机）

在 设置 → **存档共享**（应用列表也有，`osctl ui screen saveshare`）里：

- **开启共享**：启动一个只读/可写的 HTTP 服务，端口 **8787**。
- **电脑不用装任何软件**：浏览器打开 `http://<本机IP>:8787/` 就有两个区：
  - ① **从游戏机下载到电脑**：点文件名保存；
  - ② **从电脑发送到游戏机**：选择存档文件 → 发送，浏览器直接 POST 过来。
- 网页上传默认 **自动导入** 到存档目录；取消勾选则先进入 `<Saves>/incoming/`
  （网页标「待导入」），在游戏机本页选 **导入已接收**。两种方式同名都自动加 `(1)`。
- **发送到游戏机**：把当前游戏存档推给另一台 TsuchiOS（`save-peer.txt`）。
- **电脑网页互传**：确保共享已开，并提示电脑浏览器地址。
- 关闭共享会结束服务；重启设备也会结束。

## 两种模式（电脑只用浏览器）

| 方向 | 游戏机端 | 电脑端 |
|---|---|---|
| 游戏机 → 电脑 | 存档共享页 **开启共享**（或 `osctl save on`） | 浏览器打开地址，① 点文件下载 |
| 电脑 → 游戏机 | 同上 | 浏览器打开地址，② 选文件发送 |
| 游戏机之间 | 发送到游戏机 / 开启共享 | 另一台游戏机同样操作 |

网页的上传用 `fetch('/upload?name=...')` 直接发文件，不依赖表单插件；服务端只
接受存档扩展名、限制 64 MB。下载就是普通的 `GET /f/<名字>`，任何浏览器都行。

## 可选：命令行工具

`tools/save-transfer.py` 仍在，但**只是给脚本/高级用户的可选工具**，不是电脑端
必需：`send` / `receive` / `list` / `pull`（纯 Python 标准库）。普通使用直接开
浏览器即可。

## 收/发什么

只接受这些扩展名（大小写不敏感）：

- 即时存档：`*.state`、`*.state0` … `*.state9`、`*.state.auto`
- 电池存档：`.srm .sav .dsv .eep .fla .sra .mpk .nv .rtc .ss`

文件名不能以 `.` 开头，不能含 `/`、`\`、`..`；上传上限 **64 MB**。其它文件
（ROM、截图、音乐）不会被列出或接受。

“发送到游戏机”按当前游戏名匹配 `<stem>.state*`、`<stem>.srm` 等，发到
`save-peer.txt` 里的另一台游戏机。电脑方向用网页上传/下载，不需要地址文件。

## 对方游戏机地址

`/data/tsuchi/save-peer.txt` 一行一个 `IP[:端口]`：

```
<handheld-ip>:8787
```

也可以用：

```
osctl save peer <handheld-ip>:8787     # 另一台游戏机
osctl save status
osctl save on [端口]
osctl save off
osctl save send <handheld-ip>:8787 /mnt/sdcard/Saves/game.state2

# 可选：电脑装了 Python 时的命令行方式
osctl save pc <pc-ip>:8787       # 电脑接收端（save-transfer.py receive）
```

MCP 对应 `tsuchi_saves`。

## HTTP 协议（够用就好）

```
GET  /                     HTML 页面（下载列表 + 上传表单）
GET  /api/list             JSON 文件列表（含 incoming 标记）
GET  /f/<文件名>           下载（saves 或 incoming）
POST /upload?name=<文件名>  请求体就是文件（Content-Length 必填）
```

网页的上传按钮用 `fetch` 发原始文件体，所以服务端不需要 multipart 解析。
服务端是启动器的独立子进程（`--saveserve <dir> <incoming> <port> [秒]`）；
`--savesend` 仍可用于脚本。

## 安全与限制

- **没有账号/密码**，只适合可信的家庭局域网；共享时不要暴露到公网。
- HTTP 明文；同一 Wi-Fi 下的人都能读取/上传存档。
- 只能共享存档扩展名；不会被当成通用文件服务器。
- 需要两台设备在同一网段；没有自动发现，需要知道对方 IP（`osctl info` 里有）。
- 接收目录与存档目录同一分区；跨分区导入会退化为复制。

## 测试

`tools/tests/test-saveshare.sh`：

- 主机：文件名过滤、按游戏列存档、真实 loopback HTTP 服务（页面含上传表单和
  `fetch('/upload?name=')`、列表/下载/上传、自动导入）、同名去重、`待导入` 列表、导入；
- qemu：打开存档共享页，断言
  `saveshare page: running=0 incoming=1`，截图 `work/saveshare.png`；
- 可选命令行工具：`tools/tests/test-save-transfer.sh` 跑电脑 `receive` +
  `send/list/pull`，再用真正的 aarch64 `--saveserve` 验证双向。
