# Agent 控制

启动器是界面。控制面是 `osctl`。它在根文件系统里，启动器崩溃、卡不在、系统卡只读时，它仍然回答。

## 循环

1. **先看。** `osctl doctor`，然后 `osctl info`，然后 `osctl ui state`。
2. **通过 osctl 动手。** `osctl ui screen`、`osctl ui key`、`osctl ui launch`、`osctl settings`、`osctl power`。已经有命令能改的设置，不要去改 `/etc` 或 `/usr`。
3. **再核对。** `osctl shot`，或再读一次 `osctl ui state`。在游戏列表上，`"letter"` 是当前游戏的字母组。
4. **留下记录。** 会改状态的命令追加到 `/data/os/agent.log`。`osctl logs agent` 读取它。

查询命令打印 JSON。退出码：`0` 成功，`1` 失败，`2` 用法错误，`3` 启动器没在跑。界面命令需要启动器。`osctl frontend restart` 把它拉起来。`osctl doctor` 不需要它。

```sh
ssh root@tsuchi.local osctl doctor
ssh root@tsuchi.local osctl agents
ssh root@tsuchi.local osctl ai
```

`osctl agents` 打印说明书。`osctl ai` 打印一份 JSON，说明现在对 agent 开放了什么。`osctl help --json` 是命令表。

默认密码是 `root`。设备放到你不信任的网络上之前先改掉。没改的话，`osctl doctor` 会一直提醒。

## MCP

仓库里的 `tools/tsuchi-mcp/tsuchi_mcp.py` 把同一套能力做成 MCP 工具，截图以 PNG 返回。需要 Python 3。`paramiko` 可选。没有它时，服务器调用系统的 `ssh`，因此需要密钥（`osctl ssh add-key`）。

环境变量：`TSUCHI_HOST`、`TSUCHI_USER`、`TSUCHI_KEY`、`TSUCHI_PASS`、`TSUCHI_TRANSPORT`（`ssh` 或 `adb`）、`TSUCHI_PORT`。

## 说明书（从设备文件包含）

下面不是本站另外维护的一份。它就是 `os/overlay/usr/share/os/AGENTS.md`，也就是 `osctl agents` 打印的内容，Claude skill 也由它生成。改那个文件，然后运行 `sh tools/os/sync-skill.sh`。设备上的这份手册是英文。

--8<-- "os/overlay/usr/share/os/AGENTS.md"
