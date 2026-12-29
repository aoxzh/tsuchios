# Agent control

While the C launcher handles the screen, `osctl` is the system's control plane. It lives inside the root filesystem, which means it keeps responding over SSH or ADB even if the launcher crashes, TF2 is ejected, or `/mnt/system` is mounted read-only.

## Recommended workflow

1. **Inspect first:** run `osctl doctor`, `osctl info`, and `osctl ui state` to see what is running.
2. **Drive via `osctl`:** use `osctl ui screen`, `osctl ui key`, `osctl ui launch`, `osctl settings`, and `osctl power` rather than editing files under `/etc` or `/usr` directly.
3. **Verify visually or via state:** capture a screenshot with `osctl shot` or re-check `osctl ui state` (on the game list, `"letter"` reports the current A–Z group).
4. **Review the audit trail:** every state-changing command is appended to `/data/os/agent.log` and readable with `osctl logs agent`.

Query commands emit JSON and follow a predictable exit-code contract: `0` ok, `1` failure, `2` invalid usage, `3` launcher not running. UI subcommands require the launcher to be up (`osctl frontend restart` restores it); diagnostic commands like `osctl doctor` work either way.

```sh
ssh root@tsuchi.local osctl doctor
ssh root@tsuchi.local osctl agents
ssh root@tsuchi.local osctl ai
```

`osctl agents` prints the on-device operating manual, `osctl ai` outputs a JSON capability manifest, and `osctl help --json` returns the complete command catalog.

The default SSH password is `root`. Remember to change it before connecting the handheld to an untrusted network — `osctl doctor` will keep flagging it until you do.

## MCP server

`tools/tsuchi-mcp/tsuchi_mcp.py` wraps `osctl` as 81 MCP tools over SSH or ADB, returning screenshots directly as PNG images. It requires Python 3 (`paramiko` is optional; without it, the server shells out to system `ssh` and requires SSH key login via `osctl ssh add-key`).

Supported environment variables: `TSUCHI_HOST`, `TSUCHI_USER`, `TSUCHI_KEY`, `TSUCHI_PASS`, `TSUCHI_TRANSPORT` (`ssh` or `adb`), and `TSUCHI_PORT`.

## On-device manual

The manual below is pulled directly from `os/overlay/usr/share/os/AGENTS.md` — the exact same file printed by `osctl agents` and compiled into the Claude Code skill (`sh tools/os/sync-skill.sh`).

--8<-- "os/overlay/usr/share/os/AGENTS.md"
