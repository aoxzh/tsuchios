# TsuchiOS

TsuchiOS is a small operating system for Anbernic H700 handhelds, tested on the
**RG CubeXX** (720×720). Power on and the launcher is on screen in about two
seconds. There is no Android, no desktop, and no app store account.

It is built for two kinds of use at once:

- **You, on the device.** A game list, covers, collections, themes, Wi-Fi,
  standby, and a pause menu.
- **An agent, over SSH.** The device carries its own manual. `osctl doctor`
  is the first command. The same controls exist as buttons and as
  `osctl ui key`.

By [@aoxzh](https://x.com/aoxzh). Current release: **0.5.0**.

## Download

Get the latest files from the
[GitHub Releases page](https://github.com/aoxzh/tsuchios/releases/latest).

| File | Use |
|---|---|
| `tsuchios-rgcubexx-<version>.img.zip` | Flash once to the system card (TF1). |
| `tsuchios-rgcubexx-<version>.bosupd` | A/B update. Copy to the card and reboot. |
| `tsuchios-rgcubexx-<version>-pack.zip` | Launcher and assets only, without reflashing the OS. |

`SHA256SUMS.txt` is published next to the files. Check it before you flash.

TsuchiOS does **not** include RetroArch, cores, ROMs, or vendor firmware.
[Install and update](install.md) says where those come from if you want them.

## Start here

1. [Install and update](install.md) — flash the card, then update without losing saves.
2. [Grand Tour](tour/index.md) — what each screen is for.
3. [Tour map](tour/map.md) — every page, and how to open it.
4. [Hotkeys](hotkeys.md) — the buttons, in the launcher and in a game.
5. [Agent control](tour/agent.md) — the discovery loop (`osctl doctor`, then act, then look again).

## What stays different from MustardOS

MustardOS (muOS) is the reference for “a complete handheld CFW”. TsuchiOS is
not a port of it. The parts we keep on purpose:

- Boot in about two seconds, with an A/B slot that can roll back.
- Chinese and pinyin as a first-class way to find games, not a translation pasted on later.
- One static launcher. It draws straight to the framebuffer. It does not need SDL.
- An agent can drive the device from the first boot, including when the launcher has crashed.

The [roadmap](roadmap.md) is the honest list of what is still thinner than muOS.
