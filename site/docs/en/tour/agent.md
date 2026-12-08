# Agent control

The launcher is a frontend. The control plane is `osctl`, which lives in the
root filesystem and still answers when the launcher has crashed, a card is
missing, or the system card is read-only.

## The loop

1. **Look.** `osctl doctor`, then `osctl info`, then `osctl ui state`.
2. **Act through osctl.** `osctl ui screen`, `osctl ui key`, `osctl ui launch`, `osctl settings`, `osctl power`. Do not edit `/etc` or `/usr` to change a setting the command already sets.
3. **Check.** `osctl shot`, or read `osctl ui state` again. On the game list, `"letter"` is the A–Z group of the highlighted game.
4. **Leave a trail.** State-changing commands append to `/data/os/agent.log`. `osctl logs agent` reads it.

Query commands print JSON. Exit codes: `0` ok, `1` failed, `2` bad usage, `3` the launcher is not running. UI commands need the launcher. `osctl frontend restart` brings it back. `osctl doctor` does not need it.

```sh
ssh root@tsuchi.local osctl doctor
ssh root@tsuchi.local osctl agents
ssh root@tsuchi.local osctl ai
```

`osctl agents` prints the manual. `osctl ai` prints a JSON manifest of what is open. `osctl help --json` is the command table.

The default password is `root`. Change it before the device sits on a network you do not trust. `osctl doctor` nags until you do.

## MCP

`tools/tsuchi-mcp/tsuchi_mcp.py` in the repository exposes the same surface as MCP tools, including screenshots as PNG. It needs Python 3. `paramiko` is optional. Without it, the server shells out to `ssh` and needs a key (`osctl ssh add-key`).

The environment variables are `TSUCHI_HOST`, `TSUCHI_USER`, `TSUCHI_KEY`, `TSUCHI_PASS`, `TSUCHI_TRANSPORT` (`ssh` or `adb`), and `TSUCHI_PORT`.

## The manual, included

The block below is not a second copy maintained for this site. It is
`os/overlay/usr/share/os/AGENTS.md`, which is also what `osctl agents` prints
and what the Claude skill is generated from. Edit that file, then run
`sh tools/os/sync-skill.sh`.

--8<-- "os/overlay/usr/share/os/AGENTS.md"
