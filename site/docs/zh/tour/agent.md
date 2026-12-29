# Agent 控制

启动器只负责显示和手柄交互，真正的系统控制面是 `osctl`。它位于根文件系统中，即便启动器崩溃、拔掉游戏卡，或者系统卡处于只读状态，依然可以通过 SSH 或 ADB 正常响应。

## 推荐操作闭环

1. **先查现状**：先执行 `osctl doctor`、`osctl info` 和 `osctl ui state`，确认硬件、网络与当前页面。
2. **统一走 `osctl` 操作**：使用 `osctl ui screen`、`osctl ui key`、`osctl ui launch`、`osctl settings` 和 `osctl power`，不要直接修改 `/etc` 或 `/usr` 下已有命令接管的配置。
3. **验证结果**：用 `osctl shot` 截屏核对画面，或重新读取 `osctl ui state`（在游戏列表页中，`"letter"` 字段表示当前选中的首字母分组）。
4. **保留审计记录**：所有会改变状态的命令都会自动写入 `/data/os/agent.log`，可随时用 `osctl logs agent` 查看。

查询类命令统一返回 JSON，退出码约定为：`0` 成功、`1` 失败、`2` 参数错误、`3` 启动器未运行。界面类命令需要启动器在线（异常时可用 `osctl frontend restart` 拉起），而 `osctl doctor` 等诊断命令随时可用。

```sh
ssh root@tsuchi.local osctl doctor
ssh root@tsuchi.local osctl agents
ssh root@tsuchi.local osctl ai
```

`osctl agents` 会打印设备内置手册，`osctl ai` 返回 JSON 格式的能力清单，`osctl help --json` 则提供完整的命令列表。

系统默认 SSH 密码为 `root`，在公共或不可信网络下使用前请务必修改——修改前 `osctl doctor` 会持续提示。

## MCP Server

仓库中的 `tools/tsuchi-mcp/tsuchi_mcp.py` 把 `osctl` 封装成了 81 个 MCP 工具，支持 SSH 与 ADB 通道，截屏会直接返回 PNG 图片。运行需要 Python 3；`paramiko` 为可选依赖，不安装时会调用系统 `ssh`，此时需先通过 `osctl ssh add-key` 配置公钥登录。

常用环境变量：`TSUCHI_HOST`、`TSUCHI_USER`、`TSUCHI_KEY`、`TSUCHI_PASS`、`TSUCHI_TRANSPORT`（`ssh` 或 `adb`）、`TSUCHI_PORT`。

## 设备内置手册

下方内容直接引用自仓库中的 `os/overlay/usr/share/os/AGENTS.md`（与设备上 `osctl agents` 的输出以及 Claude Skill 同源，编辑该文件后运行 `sh tools/os/sync-skill.sh` 即可同步；设备内原文为英文）：

--8<-- "os/overlay/usr/share/os/AGENTS.md"
