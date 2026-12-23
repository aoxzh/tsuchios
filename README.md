# TsuchiOS

**English** | [简体中文](README.zh-CN.md)

**A small, fast, AI-agent-friendly operating system for the Anbernic H700.**

By [@aoxzh](https://x.com/aoxzh) · [Follow on X](https://x.com/aoxzh) ·
[Download](../../releases/latest)

TsuchiOS is a complete handheld system: a BusyBox OS on Anbernic's H700
kernel, a launcher written from scratch in C for the 720×720 panel, and a
control surface that an AI agent can discover, drive and audit from the first
boot. No Android, no systemd, no desktop stack.

Power on and the launcher is on screen in about two seconds. SSH, a JSON API
and the device's own operating manual are already running.

![TsuchiOS home screen with the Material icon pack](docs/img/home-ai.png)

## Download

Current release: **0.5.3**. Get the latest from the
[Releases page](../../releases/latest). Every release contains:

| File | Use |
|---|---|
| `tsuchios-rgcubexx-<version>.img.zip` | Flash once to the system card (TF1). Includes the OS, launcher and HUD. |
| `tsuchios-rgcubexx-<version>.bosupd` | A/B update: copy to the card root and reboot. |
| `tsuchios-rgcubexx-<version>-pack.zip` | Launcher/assets only, for updating an existing card without reflashing. |

`SHA256SUMS.txt` is published next to the files. The tested target is the
**RG CubeXX (720×720)**. The OS build matrix inherits the other H700 models
from BaseOS, but they have not been validated on physical units by this
project.

## What it is

- **Fast and direct.** The launcher draws ARGB into `/dev/fb0`; there is no X,
  Wayland or compositor. Idle CPU stays in the low single digits.
- **Made for the square screen.** A 720×720 layout with a system rail, cover
  flow and a footer that always says what the buttons do. Smaller panels
  (640×480, 720×480, 480×640) are letterboxed; HDMI keeps a centred 720×720
  picture.
- **A real library.** Scans `Roms/<SYSTEM>/` on both cards, hides multi-disc
  side files, reads EmulationStation `gamelist.xml`, and uses `covers.pack`
  plus per-ROM `Imgs/<name>.png` for covers.
- **Finding things.** Chinese/English UI, pinyin initials and full-pinyin
  search, English aliases, favourites, named collections, recently played,
  play time, name/recent/most-played sorting, and L2/R2 letter jump (Chinese
  titles group by pinyin).
- **Making it yours.** Colour themes, icon packs, 115% large text, high
  contrast, reduced motion, and a theme manager that imports a folder or zip.
- **Playing.** Per-system shaders and bezels, per-game core overrides, save
  states with previews, a TsuchiOS HUD over the game, live volume/brightness
  OSD, a quick menu (`MENU + SELECT`), RetroArch's native menu (`MENU`), video
  previews and optional metadata scraping.
- **Sharing.** Save sharing over the LAN on HTTP :8787. A computer needs only a
  browser; no account, no cloud, no client software.
- **System things.** Wi-Fi, Bluetooth (Just Works plus PIN / confirmation-code
  entry), SSH toggle and password change, battery/volume/brightness, standby
  that keeps the network alive, USB storage, A/B updates, and a settings
  backup onto the games card (Apps → 维护, or `osctl backup`).
- **Agent control.** `osctl` lives in the rootfs, not on the games card. It
  still answers when the launcher has crashed, a card is missing or the system
  card is read-only.

## Screenshots

Screenshots use a demo library with original placeholder art, not ROMs.

| Games | Settings |
|---|---|
| ![](docs/img/game-list-en.png) | ![](docs/img/settings-en.png) |
| About | SSH |
| ![](docs/img/about-en.png) | ![](docs/img/ssh-en.png) |

![Power menu](docs/img/power-menu.png)

## Install

### You need

- An Anbernic RG CubeXX (tested) or another H700 handheld.
- A microSD card (one card is enough; two cards are supported).
- A card reader and a flashing tool: balenaEtcher, Raspberry Pi Imager or
  `dd`.
- The release image `tsuchios-rgcubexx-<version>.img.zip`.

### Flash

1. Download the image from [Releases](../../releases/latest) and unzip it.
2. Flash the `.img` to the card. **This erases the card.**
3. Insert it as TF1 and power on. The first boot expands the data partition,
   then starts the launcher.
4. Add games under `Roms/<SYSTEM>/` on the games card (TF2), or on the same
   card. Optional covers go next to a ROM as `Imgs/<name>.png`.
5. Optional: install the stock 32-bit RetroArch runtime (see
   [Stock games runtime](#stock-games-runtime)).
6. Change the SSH password in **System → SSH**, or edit `ssh_password=` in
   `baseos.conf` on the system card. The default is `root`.

### Update (A/B)

1. Copy `tsuchios-rgcubexx-<version>.bosupd` to the root of the games card.
2. Reboot. The updater writes the inactive slot, verifies it and switches on
   the next boot. The previous slot stays available for rollback.
3. If you are updating from 0.3.x, also copy the contents of
   `tsuchios-rgcubexx-<version>-pack.zip` to `/mnt/system` (make it writable
   with `osctl syscard rw`, then `osctl syscard ro`). The `.bosupd` updates
   the rootfs only; the launcher, HUD, English table and assets live in the
   card pack.

Settings, saves and SSH keys live in `/data` and survive updates. If the first
boot after an update stays black, power-cycle once; the A/B trial is designed
to fall back after repeated failed boots.

### Stock games runtime

TsuchiOS does **not** redistribute RetroArch, cores, ROMs or vendor binaries.
The tested runtime is the 32-bit RetroArch 1.22 in the community Anbernic H700
Stock OS Modification:

- <https://github.com/cbepx-me/Anbernic-H700-RG-xx-StockOS-Modification/releases>
  (RG CubeXX: `RGCUBEXX-V1.0.7-BASE-20260525-mod-v3.9.9.7z.001` and `.002`)
- Official firmware: <https://win.anbernic.com/download/>

Mount the stock rootfs and appfs, then run:

```sh
bash tools/stock/make_runtime.sh --root /mnt/stock --appfs /mnt/appfs
```

Copy `work/stock/` to `/mnt/system/stock/` on the system card. The same script
copies the stock PPSSPP, Drastic and OpenBOR app trees when they are present;
the launcher shows those apps only when their binaries exist.

## Agents and LLMs

TsuchiOS is meant to be handed to an agent, not just a person. The device
carries its own operating manual, a JSON capability manifest and an audit log,
so an LLM can discover what it can do before it does it.

### Connect and discover

```sh
ssh root@tsuchi.local osctl doctor   # health + evidence (JSON)
ssh root@tsuchi.local osctl agents   # the operating manual (Markdown)
ssh root@tsuchi.local osctl ai       # capability manifest (JSON)
```

The default password is `root`. For prompt-free key login:

```sh
ssh root@tsuchi.local "osctl ssh add-key '$(cat ~/.ssh/id_ed25519.pub)'"
```

USB-only recovery works too: `adb shell osctl info`. The device manual is
`os/overlay/usr/share/os/AGENTS.md`; it is the same text `osctl agents` prints.

Common operations:

```sh
osctl info
osctl doctor
osctl shot                           # screenshot -> JSON with a path
osctl ui state
osctl ui screen apps
osctl ui key down down a
osctl ui launch 1942
osctl settings set brightness 70
osctl power sleep                    # standby keeps Wi-Fi/SSH alive
osctl game save
osctl save on                        # LAN save sharing on :8787
osctl update <url|file> --reboot     # A/B update
osctl logs agent                     # what earlier agents did
```

Query commands print JSON; exit codes are stable: `0` ok, `1` failed, `2`
usage, `3` launcher not running. `osctl help --json` lists every command.

### Install the Claude Code skill

The repository contains a ready-to-use skill at
`.claude/skills/tsuchi-device/SKILL.md`. It is generated from the device manual,
so the two cannot drift:

```sh
sh tools/os/sync-skill.sh            # regenerate after editing AGENTS.md
```

There is nothing to download from a marketplace; the skill is a plain Markdown
file.

- **Project-local:** open this repository in Claude Code. It loads
  `.claude/skills/tsuchi-device/SKILL.md` automatically.
- **User-wide (all projects):**

  ```sh
  mkdir -p ~/.claude/skills
  cp -r .claude/skills/tsuchi-device ~/.claude/skills/
  ```

  PowerShell:

  ```powershell
  New-Item -ItemType Directory -Force "$env:USERPROFILE\.claude\skills" | Out-Null
  Copy-Item -Recurse .claude\skills\tsuchi-device "$env:USERPROFILE\.claude\skills\"
  ```

- **Other agents:** point them at `os/overlay/usr/share/os/AGENTS.md`, or have
  them run `osctl agents` on the device. The same manual works for Codex,
  Cursor, Aider or a plain shell agent.

### MCP server

`tools/tsuchi-mcp/tsuchi_mcp.py` exposes the same surface as 27 MCP tools over
SSH or ADB, including screenshots as PNG. It needs Python 3. `paramiko` is
optional: with it, password or key auth works; without it the server uses the
system `ssh`/`scp` in batch mode, which needs key login (`osctl ssh add-key`).

Add this to the MCP configuration of Claude Code (`.mcp.json`), Claude Desktop
or any MCP client. Use an absolute path to the script:

```json
{
  "mcpServers": {
    "tsuchi": {
      "command": "python3",
      "args": ["/absolute/path/to/tsuchi/tools/tsuchi-mcp/tsuchi_mcp.py"],
      "env": {
        "TSUCHI_HOST": "tsuchi.local",
        "TSUCHI_USER": "root",
        "TSUCHI_KEY": "/path/to/id_ed25519"
      }
    }
  }
}
```

Useful environment variables:

| Variable | Meaning |
|---|---|
| `TSUCHI_HOST` | hostname or IP (default `tsuchi.local`) |
| `TSUCHI_USER` | SSH user (default `root`) |
| `TSUCHI_KEY` | private key file |
| `TSUCHI_PASS` | password (default `root`; requires `paramiko`) |
| `TSUCHI_TRANSPORT` | `ssh` (default) or `adb` |
| `TSUCHI_PORT` | SSH port (default `22`) |

### A safe agent loop

1. **Look first:** `osctl doctor`, `osctl info`, `osctl ui state`.
2. **Act through the control plane:** `osctl ui key`, `osctl ui screen`,
   `osctl ui launch`, `osctl settings`.
3. **Verify:** take a screenshot with `osctl shot`, or read `osctl ui state`.
4. **Leave a trail:** state-changing commands are appended to
   `/data/os/agent.log`; read it with `osctl logs agent`.

The launcher speaks a request/ack protocol, so `osctl ui key` returns only after
the UI handled the input. That makes scripted navigation deterministic. If the
launcher is down, exit code `3` says so and `osctl frontend restart` brings it
back.

## Security and privacy

The default posture is deliberately open so an agent can take over a fresh
device: SSH and ADB are enabled and the initial password is `root`. Change it
before using the device on a network you do not trust. `osctl doctor` keeps
warning until the password is changed.

- No telemetry, no account, no cloud service.
- Network calls are limited to NTP, the metadata scraper and theme catalogs
  that **you** configure.
- Save sharing is LAN-only and has no authentication. Use it on a trusted
  network and turn it off when done.
- Every state-changing `osctl` command is appended to `/data/os/agent.log` with
  the time, command and source address.

## Build

### Launcher (cross)

```sh
sudo apt install gcc-aarch64-linux-gnu libc6-dev-arm64-cross linux-libc-dev-arm64-cross
python tools/build_cross.py --smoke
```

Or compile directly on Linux:

```sh
aarch64-linux-gnu-gcc -O2 -static -Isrc -o work/cross/tsuchi src/*.c -lm -lpthread
```

### Card pack

```sh
python tools/make_dist.py --from <card-or-assets-tree>
```

The pack contains `System/` (card-side scripts and the launcher) and `tsuchi/`
(fonts, icons, sounds, translations, themes and the HUD). It is the only
interface between the C launcher and the OS image.

### OS image and update

```sh
# The first run downloads the public prepared bundle; no vendor image needed.
# Rootfs -> QEMU smoke test -> image -> launcher injection -> .bosupd
TSUCHI_PACK=$PWD/work/dist/tsuchi sh os/build-tsuchios.sh rgcubexx
```

Requirements: Linux or WSL with Docker and QEMU/binfmt. Output:

```text
os/work/rgcubexx/tsuchios-rgcubexx-<version>.img.zip
os/work/rgcubexx/tsuchios-rgcubexx-<version>.bosupd
```

The build is reproducible from the public prepared bundle in
`os/manifest/prepared/`; vendor images are not required.

## CI

GitHub Actions can test and build the release artifacts. The workflow in
`.github/workflows/build.yml`:

- runs the repository hygiene gate and the host test suite on every push/PR;
- builds the static aarch64 launcher;
- on a tag or manual dispatch, downloads the public prepared bundle, builds the
  launcher pack, builds the image and update payload with Docker/QEMU, and
  uploads the three release files;
- on a `v*` tag, attaches them to the GitHub Release.

The image job needs the standard GitHub-hosted Ubuntu runner (Docker, QEMU and
about 15 GB of temporary disk); no secrets are required. See
[CONTRIBUTING.md](CONTRIBUTING.md) for the local test commands.

## Hardware status

Validated on a real **RG CubeXX** (720×720, two cards) on 2026-11-28:

- boot, display, input, screenshots;
- 91 cores (`osctl cores`);
- English UI and bilingual save-sharing page;
- in-game static HUD and live `SHOW_MSG` OSD;
- LAN save-sharing upload;
- Bluetooth scan and PIN entry page;
- OTA 0.3.2 → 0.3.3 → 0.4.0.

Still needs hardware: the 640×480 / 720×480 / 480×640 letterbox layouts (math
covered by `tools/tests/test-scale.sh`), a full Bluetooth PIN pairing with a
real peripheral, and PSP/NDS/OpenBOR launches when the stock app tree is
present. The RG CubeXX stock tree used for validation contained only
RetroArch.

## Docs

User guide (install, every screen, hotkeys), in English and 简体中文:

**<https://aoxzh.github.io/tsuchios/>**

Preview it from a checkout (repository root):

```sh
python -m pip install -r site/requirements.txt
python -m mkdocs serve -f site/mkdocs.yml
```

`.github/workflows/docs.yml` builds the site on every pull request and
publishes it from `main` with GitHub Pages. The Pages source has to be
**GitHub Actions** (repository Settings → Pages). The device manual
(`os/overlay/usr/share/os/AGENTS.md`, also `osctl agents`) is included into
the Agent page, so that page is not a second copy.

- [Architecture map and source-of-truth rules](docs/architecture.md)
- [In-game menu and HUD overlay](docs/ingame.md)
- [Hardware validation](docs/hardware-validation.md)
- [Release notes 0.5.3](docs/release-0.5.3.md)
- [Release notes 0.5.2](docs/release-0.5.2.md)
- [Release notes 0.5.1](docs/release-0.5.1.md)
- [Release notes 0.5.0](docs/release-0.5.0.md)
- [Release notes 0.4.0](docs/release-0.4.0.md)
- [Agent control design](docs/agent-control.md)
- [Agent manual, as printed on the device](os/overlay/usr/share/os/AGENTS.md)
- [Save sharing](docs/saveshare.md)
- [Themes](docs/themes.md)
- [Metadata scraper](docs/scraper.md)
- [32-bit RetroArch decision](docs/retroarch-arch.md)
- [H700 peers and save/resume](docs/h700-peers.md)

## Credits and licences

- Created by [@aoxzh](https://x.com/aoxzh). Follow on X:
  <https://x.com/aoxzh>.
- Forked from [BaseOS](https://github.com/pvaibhav/BaseOS) by pvaibhav. The
  `os/` directory starts as an import; `os/UPSTREAM` records the commit.
- RetroArch is GPLv3; libretro cores and vendor binaries have their own
  licences. They are **not** in this repository or in the release image.
  `tools/stock/make_runtime.sh` extracts them from the stock mod image.
- Icons are generated from open icon sets; see `tools/icons/` and the licence
  files shipped with each pack.
- Launcher source: see [`LICENSE`](LICENSE).
