# Tools

Host-side tooling. Nothing here is shipped in the OS image or read by the
launcher at runtime.

The release path is `os/build-tsuchios.sh` (image + update payload) plus
`tools/make_dist.py` (launcher pack). Everything else is development help.

## Build and deploy

| Tool | Purpose |
|---|---|
| `build_cross.py` | Build the static 32-bit ARM launcher with the cross toolchain. |
| `build_tsuchi.py` | Snapshot `src/`, build on the handheld, run offscreen screenshot smoke tests. |
| `deploy_tsuchi.py` | Legacy dev layout: deploy a built binary and assets to `/mnt/data/tsuchi` under `tsuchi_guard.sh`. Prefer `make_dist.py` + the OS image for release work. |
| `install_tsuchi.sh`, `restore_stock.sh` | Switch the stock `dmenu_ln` to the legacy guard and back. |
| `tsuchi_guard.sh` | Legacy watchdog for the `/mnt/data/tsuchi` layout. |
| `devssh.py` | Paramiko SSH/SCP helper used by the build/deploy scripts and `tsuchi-push.py`. |

## Release and devices

| Tool | Purpose |
|---|---|
| `make_dist.py` | Build the card pack (`System/` + `tsuchi/` assets) from the canonical card scripts. |
| `tsuchi-push.py` | Copy games/BIOS/assets/updates to a device over SFTP (shares `devssh.py`). |
| `tsuchi-discover.py` | Resolve `tsuchi.local` and `tsuchi-2..9.local`. |
| `tsuchi-mcp/` | MCP server exposing `osctl` (25 tools) to MCP-only clients. |
| `save-transfer.py` | Optional PC client for the LAN save-sharing HTTP endpoint. |

## Generated data and assets

These generators own files that are checked in. Re-run them instead of editing
the output by hand.

| Tool | Output |
|---|---|
| `gen_pinyin_table.py` | `src/pinyin_tbl.h` (CJK to pinyin table; the launcher builds its search index from the live ROM list). |
| `gen_assets.py` | `games.bin` cover cache and related launcher data from a card. |
| `gen_sfx.py` | `assets/sfx/*.wav` UI sounds. |
| `gen_ui_icons.py` | `assets/appicons/*.png` app/status icons. |
| `icons/build_icon_packs.py` | Icon packs under `work/`. |
| `themes/make_sakura_bg.py` | `themes/sakura-bg.png`. |
| `os/sync-skill.sh` | Regenerate `.claude/skills/tsuchi-device/SKILL.md` from the device manual; `--check` fails when stale. |
| `scrape_covers.py` | Updates cover art inside `work/games.bin`. |
| `title_aliases.json` | Shared alias table for pinyin and cover matching. |

The old pre-generated `search.bin` pipeline is gone: the launcher builds its
search index at runtime from the ROM list and `pinyin_tbl.h`.

## Verification

| Tool | Purpose |
|---|---|
| `tests/run_all.py` | One entry point for the host suite; `--quick` skips Docker/rootfs tests, `--filter` selects by name, and `TSUCHI_BIN`/`TSUCHI_ASSETS`/`QEMU` are forwarded into WSL. |
| `tests/test-repo-hygiene.py` | Repository and architecture guard (debris, canonical files, control paths, duplicate helpers). |
| `tests/test-*.sh` | Host C tests and device-package tests. Each script skips itself when Docker, qemu or a built launcher is missing. `test-screens-smoke.sh` renders all 30 pages. |
| `wifi_selftest.sh` | `src/wifi.c` against fake wpa tools. |
| `wifi_up_selftest.sh` | Card-side `wifi-up.sh` against fake tools. |
| `verify_launch.py` | Check every path needed to launch the games in `games.bin`. |
| `e2e_input.sh` | On-device input/screenshot E2E; run on the H700. |
| `validate-hardware.sh` | On-device panel/radio/stock-app/update checklist (see `docs/hardware-validation.md`). |
| `apps/WordCraft/tests/`, `apps/WordCraft/tools/` | App-local tests and device harnesses; they are not part of the OS toolchain. |

## Conventions

- Environment for SSH tools: `TSUCHI_HOST`, `TSUCHI_USER`, `TSUCHI_PASS`,
  `TSUCHI_PORT`, `TSUCHI_KEY`. `devssh.py` also accepts the older `H700_*`
  names for existing build scripts.
- Do not add a new ad-hoc probe script to this directory. Put a repeatable
  check in `tests/`, or write the finding into `docs/`; see
  `docs/adr/0001-delete-instead-of-archive.md`.
