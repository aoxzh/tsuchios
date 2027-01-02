# TsuchiOS

TsuchiOS is a fast, lightweight Linux operating system for Anbernic H700 handhelds, tested on the **RG CubeXX** (720×720). Cold boot to the game list takes roughly two seconds — no Android, no heavy desktop stack, and no accounts.

It is designed to work equally well in two ways:

- **In your hands:** a clean game library with box art, collections, themes, Wi-Fi, standby, and an in-game pause menu.
- **Driven remotely by an AI agent:** every device carries its own manual and exposes a full CLI (`osctl`) over SSH and ADB. Start with `osctl doctor`; everything you can do with physical buttons can also be driven via `osctl ui key`.

Created by [@aoxzh](https://x.com/aoxzh). Current release: **0.5.9** · [5-Minute Quickstart](quickstart.md).

## Downloads

Get the latest release from [GitHub Releases](https://github.com/aoxzh/tsuchios/releases/latest):

| File | Purpose |
|---|---|
| `tsuchios-rgcubexx-<version>.img.zip` | Full system image for TF1. Flash once for a fresh install. |
| `tsuchios-rgcubexx-<version>.bosupd` | A/B update package. Copy to the card root and reboot. |
| `tsuchios-rgcubexx-<version>-pack.zip` | Launcher binary and UI assets only, for updating without reflashing. |

`SHA256SUMS.txt` is published alongside every release so you can verify downloads before flashing.

TsuchiOS does **not** bundle RetroArch, libretro cores, ROMs, or vendor firmware. See [Install and update](install.md) for how to extract the stock runtime.

## Where to start

1. [Install and update](install.md) — flash your SD card and update later without losing saves.
2. [Grand Tour](tour/index.md) — walk through the launcher screens and features.
3. [Tour map](tour/map.md) — quick index of every screen and how to reach it.
4. [Hotkeys](hotkeys.md) — button bindings in the launcher and inside games.
5. [Agent control](tour/agent.md) — connect over SSH/MCP and run the check → act → verify workflow.

## How it differs from MustardOS

MustardOS (muOS) is the gold standard for a full-featured H700 CFW, and TsuchiOS does not try to clone it. Instead, TsuchiOS optimizes deliberately for a few priorities:

- **Two-second boot with A/B rollback** so system updates stay safe and recoverable.
- **First-class Chinese & pinyin browsing** built directly into search and A–Z letter jumps.
- **A single static C framebuffer launcher** with no SDL or compositor overhead.
- **Out-of-the-box agent control** via `osctl` in the rootfs, even if the launcher crashes.

Check the [Roadmap](roadmap.md) for a candid breakdown of what is implemented and where muOS still goes further.
