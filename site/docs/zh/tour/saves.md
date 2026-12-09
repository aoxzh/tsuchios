# 存档共享

即时存档和电池存档可以在局域网上搬走。不需要账号、云，电脑上也不需要安装软件。电脑用浏览器。

!!! warning
    没有密码。只在你信任的网络上开，用完关掉。它不是 Syncthing，也不会自己发现另一台机器。

## 在设备上

**设置 → 存档共享**、应用里的 **存档**，或 `osctl ui screen saveshare`。

**A** 在端口 **8787** 上起一个 HTTP 服务。页面会显示它在不在跑。「发到另一台掌机」把当前游戏的存档推到 `save-peer.txt` 里的那台主机。

```sh
osctl save on
osctl save status
osctl save off
osctl save peer <主机>[:端口]
osctl save pc <主机>[:端口]
osctl save send <主机>[:端口] <文件>
```

## 在电脑上

打开 `http://<设备名>:8787/`（可以先试 `tsuchi.local`）。页面做两件事：

1. 从设备下载存档。
2. 把存档上传到设备。默认直接导入存档目录；取消勾选则先放进 `Saves/incoming`。

仓库里的 `tools/save-transfer.py` 是同一套 HTTP 的命令行（`send`、`receive`、`list`、`pull`）。只用浏览器也够。

服务器只接受看起来像存档的文件名，单次上传有上限（64 MB）。它不提供你的 ROM 库。
