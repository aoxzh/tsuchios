---
name: tsuchi-device
description: Operate a TsuchiOS handheld (Anbernic H700) over SSH or ADB - check its health, read logs, take screenshots, drive the launcher UI, start games, copy ROMs, join Wi-Fi, update the launcher. Use whenever the task involves the physical handheld, tsuchi.local, osctl, or "the device".
---

# Tsuchi device

## Connecting from this computer

Try these in order and stop at the first that answers:

1. **SSH by name:** `ssh root@tsuchi.local osctl info` (mDNS; a second device on
   the same network is `tsuchi-2.local`).
2. **SSH by address:** if the owner gave an IP, `ssh root@<ip> osctl info`.
3. **USB:** `adb devices`, then `adb shell osctl info` (the cable must be in
   before the handheld powers on).

The default password is `root`. For key login without prompts, once:
`ssh root@tsuchi.local "osctl ssh add-key '$(cat ~/.ssh/id_ed25519.pub)'"`
(or put the key in `System/authorized_keys` on the system card).

Run every device command through `ssh root@<host> '<command>'` (or
`adb shell '<command>'`); copy files with `scp` / `adb push` / `adb pull`.
On Windows, `ssh` and `scp` are the built-in OpenSSH client.

If the MCP server `tsuchi` is configured (tools/tsuchi-mcp), its tools wrap the
same `osctl` commands and return screenshots as images.

## On the device

The rest of this file is the manual the device itself prints with
`osctl agents` (source: `os/overlay/usr/share/os/AGENTS.md`).

