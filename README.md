# TsuchiOS

**English** | [简体中文](README.zh-CN.md)

A lightweight, fast Linux handheld OS for the Anbernic H700 — designed for everyday play and remote AI-agent control out of the box.

Created by [@aoxzh](https://x.com/aoxzh) · [Follow on X](https://x.com/aoxzh) · [Download Latest](../../releases/latest) · [User Guide](https://aoxzh.github.io/tsuchios/)

TsuchiOS combines a minimal BusyBox rootfs built on Anbernic's H700 kernel, a custom C launcher written directly against the 720×720 framebuffer, and a scriptable control plane (`osctl`) that both humans and AI agents can inspect and drive over SSH or ADB. There is no Android layer, no systemd, and no heavy desktop stack.

From cold power-on, you land in the game list in roughly two seconds, with SSH, a JSON control interface, and the device's built-in manual already up and ready.

![TsuchiOS home screen with the Material icon pack](docs/img/home-ai.png)

## Downloads

Current release: **0.5.9** ([release notes](docs/release-0.5.9.md) · [5-Minute Quickstart](https://aoxzh.github.io/tsuchios/quickstart/)). Grab the latest build from the [Releases page](../../releases/latest):

| File | Purpose |
|---|---|
| `tsuchios-rgcubexx-<version>.img.zip` | Full disk image for the system card (TF1). Flash once; includes the OS, launcher, and HUD. |
| `tsuchios-rgcubexx-<version>.bosupd` | A/B over-the-air update payload. Drop on the card root and reboot. |
| `tsuchios-rgcubexx-<version>-pack.zip` | Launcher binary and assets only, for updating an existing card without reflashing. |

Every release includes `SHA256SUMS.txt`. Hardware testing is focused on the **RG CubeXX (720×720)**; all 11 Allwinner H700 targets from BaseOS (including RG35XX Plus/H/Pro/SP, RG40XX H/V, RG34XX/SP, RG SP, and RG28XX) are adapted in code (bilinear scaling, portrait rotation, stick navigation, clamshell lid sleep/wake, RGB ring count, and Wi-Fi/BT detection) — see [H700 Multi-Device Support](docs/h700-devices.md) for the full matrix and build instructions.

## Highlights

- **Direct framebuffer UI.** The launcher renders ARGB straight to `/dev/fb0` with no X11, Wayland, or compositor overhead, keeping idle CPU usage minimal.
- **Built around the 720×720 square panel — adapted across H700 screens.** Top system rail, cover art panel, and keycap button prompts on every screen. Smaller panels (640×480, 720×480) use fixed-point bilinear downscaling with clean pillarboxing, portrait panels (480×640 on RG28XX) rotate 90° CCW automatically, and HDMI keeps a centered 720×720 canvas.
- **Organized game library.** Scans `Roms/<SYSTEM>/` across both SD slots, collapses multi-disc side files (`.m3u`, `.cue`, `.gdi`), writes a missing `.m3u` for Disc 1 / Disc 2 sets, reads EmulationStation `gamelist.xml`, and loads covers from `covers.pack` or per-ROM `Imgs/<name>.png`.
- **Fast search & browsing.** Full Chinese/English UI, pinyin initials and full-pinyin search, built-in English aliases, favorites, custom collections, recent history, play-time tracking, flexible sorting, and `L2`/`R2` A–Z jumping (with Chinese titles grouped by pinyin).
- **Customizable look & accessibility.** Color themes, four icon packs (Classic, Material, Phosphor, Lucide), 115% large text, high-contrast mode, reduced motion, and a theme manager supporting local folders, `.zip` imports, and custom catalog URLs.
- **Tuned for play.** Per-system shaders and bezels, per-game core overrides, a save-state manager with preview/delete/restore, an in-game HUD, live volume/brightness OSD, a TsuchiOS quick menu (`MENU + SELECT`), native RetroArch menu (`MENU`), video previews, and optional metadata scraping.
- **Zero-setup LAN save sharing.** Built-in HTTP server on port `:8787` lets you upload or download saves from any browser on your local network — no accounts, cloud storage, or companion apps required.
- **Everyday handheld utilities.** Wi-Fi, Bluetooth (Just Works and PIN/passkey pairing), SSH toggle and password management, battery/volume/brightness controls, network-aware standby, USB mass-storage mode, A/B updates, and one-click settings backup (`Apps → Maintenance`, or `osctl backup`).
- **Resilient remote control.** `osctl` lives in the rootfs rather than the games card, so you can still diagnose, restart, or recover the device even if the launcher crashes, TF2 is removed, or TF1 is read-only.

## Screenshots

All screenshots use a demo library with original placeholder artwork (no copyrighted ROMs or box art).

| Games | Settings |
|---|---|
| ![](docs/img/game-list-en.png) | ![](docs/img/settings-en.png) |
| About | SSH |
| ![](docs/img/about-en.png) | ![](docs/img/ssh-en.png) |

![Power menu](docs/img/power-menu.png)

## Installation

### What you'll need

- An Anbernic **RG CubeXX** (tested) or another H700 handheld.
- At least one microSD card (single-card and dual-card setups are both supported).
- A card reader and an image writer such as balenaEtcher, Raspberry Pi Imager, or `dd`.
- The release image `tsuchios-rgcubexx-<version>.img.zip`.

### First-time flash

1. Download the `.img.zip` from [Releases](../../releases/latest) and extract it.
2. Flash the `.img` to your microSD card (**this erases everything on the card**).
3. Insert it into **TF1** and power on. First boot expands the `/data` partition and launches the UI.
4. Copy your ROMs into `Roms/<SYSTEM>/` on TF2 (or on the same card if using a single card). Optional box art goes alongside ROMs in `Imgs/<name>.png`.
5. *(Optional)* Extract and copy the stock 32-bit RetroArch runtime if you want to launch emulated games (see [Stock RetroArch runtime](#stock-retroarch-runtime)).
6. Change the default SSH password (`root`) via **System → SSH** on the handheld, or edit `ssh_password=` in `baseos.conf` on TF1.

### Updating (A/B)

1. Place `tsuchios-rgcubexx-<version>.bosupd` in the root directory of your games card.
2. Reboot. The updater flashes the inactive OS slot, verifies it, and switches over on the next boot while keeping the previous slot intact as a rollback target.
3. If you are upgrading from 0.3.x (or want the latest launcher binary and assets alongside the rootfs update), copy the contents of `tsuchios-rgcubexx-<version>-pack.zip` to `/mnt/system`:
   ```sh
   osctl syscard rw
   # copy System/ and tsuchi/ into /mnt/system
   osctl syscard ro
   ```
   `.bosupd` updates the rootfs only; the launcher, translations, HUD, and themes live in the card pack.

Your settings, saves, and SSH keys live on `/data` and are preserved across updates. If the screen stays black on the first boot after an update, power-cycle the handheld — after repeated failed boots, the A/B boot counter automatically rolls back to the previous working slot.

### Stock RetroArch runtime

TsuchiOS does **not** ship RetroArch, libretro cores, BIOS files, ROMs, or vendor binaries. The tested runtime is the 32-bit RetroArch 1.22 build from the community Anbernic H700 Stock OS Modification:

- Community Stock OS Mod: <https://github.com/cbepx-me/Anbernic-H700-RG-xx-StockOS-Modification/releases>
  (RG CubeXX: `RGCUBEXX-V1.0.7-BASE-20260525-mod-v3.9.9.7z.001` and `.002`)
- Official Anbernic firmware: <https://win.anbernic.com/download/>

Mount the stock rootfs and appfs on Linux/WSL, then run:

```sh
bash tools/stock/make_runtime.sh --root /mnt/stock --appfs /mnt/appfs
```

Copy the resulting `work/stock/` folder to `/mnt/system/stock/` on TF1. If PPSSPP, Drastic, or OpenBOR exist in the stock image, the script copies them as well; the launcher only displays those apps when their binaries are present.

## AI Agent & Automation Support

TsuchiOS treats automation as a first-class feature. Every device ships with its own operating manual, a machine-readable capability manifest, and an append-only audit log so an LLM or script can inspect the system before taking action.

### Connecting & inspecting

```sh
ssh root@tsuchi.local osctl doctor   # health check & diagnostics (JSON)
ssh root@tsuchi.local osctl agents   # on-device manual (Markdown)
ssh root@tsuchi.local osctl ai       # capability manifest (JSON)
```

The default password is `root`. To set up passwordless SSH key login:

```sh
ssh root@tsuchi.local "osctl ssh add-key '$(cat ~/.ssh/id_ed25519.pub)'"
```

Over USB (even without Wi-Fi), ADB works identically: `adb shell osctl info`. The on-device manual is `os/overlay/usr/share/os/AGENTS.md`, which is the exact document printed by `osctl agents`.

Everyday commands:

```sh
osctl info
osctl doctor
osctl shot                           # capture screenshot -> JSON with file path
osctl ui state
osctl ui screen apps
osctl ui key down down a
osctl ui launch 1942
osctl settings set brightness 70
osctl power sleep                    # standby while keeping Wi-Fi/SSH online
osctl game save
osctl save on                        # start LAN save sharing on :8787
osctl update <url|file> --reboot     # apply an A/B update
osctl logs agent                     # inspect recent agent actions
```

Query subcommands output JSON and use consistent exit codes: `0` success, `1` error, `2` invalid usage, `3` launcher not running. Run `osctl help --json` for the complete command list.

### Claude Code & Agent Skill

This repository includes a ready-made skill at `.claude/skills/tsuchi-device/SKILL.md`, generated directly from `AGENTS.md` so the two stay in sync:

```sh
sh tools/os/sync-skill.sh            # regenerate after updating AGENTS.md
```

- **Inside this repo:** Claude Code discovers `.claude/skills/tsuchi-device/SKILL.md` automatically.
- **Globally (for all projects):**
  ```sh
  mkdir -p ~/.claude/skills
  cp -r .claude/skills/tsuchi-device ~/.claude/skills/
  ```
  On Windows PowerShell:
  ```powershell
  New-Item -ItemType Directory -Force "$env:USERPROFILE\.claude\skills" | Out-Null
  Copy-Item -Recurse .claude\skills\tsuchi-device "$env:USERPROFILE\.claude\skills\"
  ```
- **Other agents (Codex, Cursor, Aider, etc.):** Have them read `os/overlay/usr/share/os/AGENTS.md` or run `osctl agents` on the handheld.

### MCP Server

`tools/tsuchi-mcp/tsuchi_mcp.py` exposes the `osctl` surface as 81 MCP tools over SSH or ADB, returning screenshots directly as PNG images. It requires Python 3 (`paramiko` is optional: with it, both password and key auth work; without it, the server falls back to system `ssh`/`scp` in batch mode, which requires key login via `osctl ssh add-key`).

Add this block to `.mcp.json` (Claude Code), Claude Desktop, or any MCP client, using the absolute path to the script:

```json
{
  "mcpServers": {
    "tsuchi": {
      "command": "python3",
      "args": ["/absolute/path/to/tsuchios/tools/tsuchi-mcp/tsuchi_mcp.py"],
      "env": {
        "TSUCHI_HOST": "tsuchi.local",
        "TSUCHI_USER": "root",
        "TSUCHI_KEY": "/path/to/id_ed25519"
      }
    }
  }
}
```

Configuration environment variables:

| Variable | Description |
|---|---|
| `TSUCHI_HOST` | Hostname or IP address (default `tsuchi.local`) |
| `TSUCHI_USER` | SSH username (default `root`) |
| `TSUCHI_KEY` | Path to SSH private key |
| `TSUCHI_PASS` | SSH password (default `root`; requires `paramiko`) |
| `TSUCHI_TRANSPORT` | `ssh` (default) or `adb` |
| `TSUCHI_PORT` | SSH port (default `22`) |

### Recommended Agent Workflow

1. **Check state first:** run `osctl doctor`, `osctl info`, or `osctl ui state`.
2. **Drive through `osctl`:** use `osctl ui key`, `osctl ui screen`, `osctl ui launch`, and `osctl settings` instead of editing config files by hand.
3. **Confirm the result:** grab a frame with `osctl shot` or re-read `osctl ui state`.
4. **Audit changes:** every state-changing command is logged to `/data/os/agent.log` and readable via `osctl logs agent`.

Because the launcher uses a synchronous request/ack protocol, `osctl ui key` waits until the UI has processed the key before returning, making automated navigation reliable. If the launcher isn't running, commands exit with code `3` and `osctl frontend restart` brings it right back.

## Security & Privacy

Out of the box, SSH and ADB are enabled with the password `root` so you (or an agent) can connect immediately after flashing. Change that password before joining an untrusted Wi-Fi network — `osctl doctor` will keep reminding you until you do.

- No telemetry, no user accounts, and no cloud services.
- Outbound network requests only happen for NTP time sync, plus any metadata scraper or theme catalog URL you explicitly configure.
- LAN save sharing and the LAN status dashboard have no authentication; only turn them on over a trusted network and toggle them off when finished.
- All state-changing `osctl` invocations are recorded in `/data/os/agent.log` with timestamp, command, and caller address.

## Building from Source

### Cross-compiling the launcher

```sh
sudo apt install gcc-aarch64-linux-gnu libc6-dev-arm64-cross linux-libc-dev-arm64-cross
python3 tools/build_cross.py --smoke
```

Or compile directly on Linux:

```sh
aarch64-linux-gnu-gcc -O2 -static -Isrc -o work/cross/tsuchi src/*.c -lm -lpthread
```

### Building the card pack

```sh
python3 tools/make_dist.py --from <card-or-assets-tree>
```

This bundles `System/` (card-side scripts and launcher binary) and `tsuchi/` (fonts, icons, sounds, translations, themes, and HUD assets) — the clean boundary between the C launcher and the OS image.

### Building the full OS image & `.bosupd`

```sh
# First run downloads the public prepared bundle automatically; no vendor image needed.
# Rootfs -> QEMU smoke test -> disk image -> launcher injection -> .bosupd
TSUCHI_PACK=$PWD/work/dist/tsuchi sh os/build-tsuchios.sh rgcubexx
```

Requires Linux or WSL with Docker and QEMU/binfmt. Artifacts are written to:

```text
os/work/rgcubexx/tsuchios-rgcubexx-<version>.img.zip
os/work/rgcubexx/tsuchios-rgcubexx-<version>.bosupd
```

Builds are reproducible from the public manifests under `os/manifest/prepared/`.

## Continuous Integration

`.github/workflows/build.yml` runs automatically on GitHub Actions:

- On every push and pull request: runs repository hygiene checks, the full host test suite, and a static aarch64 launcher build.
- On tags or manual dispatch: downloads the public prepared bundle, packages the launcher assets, builds the full OS image and `.bosupd` with Docker/QEMU, and uploads all three release artifacts.
- On `v*` tags: creates and publishes the GitHub Release automatically.

The image job runs on a standard GitHub-hosted Ubuntu runner with no repository secrets needed. See [CONTRIBUTING.md](CONTRIBUTING.md) for local test commands.

## Hardware Validation Status

Verified on a physical **RG CubeXX** (720×720, dual-card) on 2026-11-28:

- Cold boot, framebuffer display, gamepad input, and screenshots
- 91 libretro cores (`osctl cores`)
- English UI and bilingual save-sharing web page
- In-game static HUD and live `SHOW_MSG` OSD
- LAN save upload/download
- Bluetooth scanning and PIN entry screen
- A/B OTA upgrades (0.3.2 → 0.3.3 → 0.4.0)

Still awaiting physical-hardware sign-off: 640×480 / 720×480 / 480×640 letterbox scaling (math covered by `tools/tests/test-scale.sh`), end-to-end Bluetooth PIN pairing with a real controller/headset, and launching PPSSPP / Drastic / OpenBOR when those stock app trees are installed (the test unit's stock image only included RetroArch).

## Documentation

Full bilingual user guide (installation, screen-by-screen tour, hotkeys, and roadmap):

**<https://aoxzh.github.io/tsuchios/>**

To preview the docs site locally from the repository root:

```sh
python3 -m pip install -r site/requirements.txt
python3 -m mkdocs serve -f site/mkdocs.yml
```

`.github/workflows/docs.yml` validates the site on pull requests and publishes `main` to GitHub Pages (set repository **Settings → Pages → Source** to **GitHub Actions**). The Agent page pulls `os/overlay/usr/share/os/AGENTS.md` directly so there is only one source of truth.

Technical docs in this repo:

- [Architecture map & source-of-truth rules](docs/architecture.md)
- [In-game menu & HUD overlay](docs/ingame.md)
- [Hardware validation checklist](docs/hardware-validation.md)
- [Release notes 0.5.9](docs/release-0.5.9.md) · [0.5.8](docs/release-0.5.8.md) · [0.5.7](docs/release-0.5.7.md) · [0.5.6](docs/release-0.5.6.md) · [0.5.5](docs/release-0.5.5.md) · [0.5.4](docs/release-0.5.4.md) · [0.5.3](docs/release-0.5.3.md) · [0.5.2](docs/release-0.5.2.md) · [0.5.1](docs/release-0.5.1.md) · [0.5.0](docs/release-0.5.0.md) · [0.4.0](docs/release-0.4.0.md)
- [Agent control design](docs/agent-control.md) · [On-device agent manual](os/overlay/usr/share/os/AGENTS.md)
- [Save sharing](docs/saveshare.md) · [Themes](docs/themes.md) · [Metadata scraper](docs/scraper.md)
- [Why 32-bit RetroArch](docs/retroarch-arch.md) · [H700 peers & save/resume notes](docs/h700-peers.md)

## Credits & Licences

- Created by [@aoxzh](https://x.com/aoxzh) ([X / Twitter](https://x.com/aoxzh)).
- OS base forked from [BaseOS](https://github.com/pvaibhav/BaseOS) by pvaibhav (`os/UPSTREAM` tracks the upstream commit).
- RetroArch is licensed under GPLv3; libretro cores and vendor apps carry their own licences and are **not** bundled in this repository or release images (`tools/stock/make_runtime.sh` extracts them from your stock firmware).
- Icon packs are built from open-source icon sets; see `tools/icons/` and the licence files shipped with each pack.
- Launcher source code licence: see [`LICENSE`](LICENSE).
