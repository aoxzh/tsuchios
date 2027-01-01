# TsuchiOS architecture

This document is the map of the repository: what owns each concern, which
direction dependencies are allowed to point, and where a change should land.
It is deliberately short enough to read before changing code.

The decisions behind the current shape live in [`adr/`](adr/).

## System layers

```
 hardware
    │
    ▼
 os/                   boot chain, kernel, rootfs, A/B updates, image build
    │  injects the launcher pack into the system partition (p7)
    ▼
 tools/baseos/System/  card-side entry scripts (launch_frontend.sh, play.sh,
    │                  wifi-up.sh, ssh-ctl.sh, tsuchi-ctl, stock-app.sh)
    ▼
 src/                  the Tsuchi launcher (static aarch64 C binary `tsuchi`)
    │
    ├── /dev/fb0, evdev, ALSA, sysfs      platform modules
    ├── /mnt/system, /mnt/sdcard, /data   storage and content
    └── /tmp/tsuchi.state, /tmp/tsuchi.input   control surface for osctl
    ▲
    │ JSON / ACK protocol
 os/overlay/usr/bin/osctl   system control plane (rootfs, survives a bad UI)
    ▲
    ├── SSH / ADB
    └── tools/tsuchi-mcp/tsuchi_mcp.py, tools/tsuchi-push.py
```

`tools/` is host-side development tooling. It may read anything, but no
runtime component may depend on it. See [`../tools/README.md`](../tools/README.md)
for the tool categories and the generators that own checked-in assets.

`apps/WordCraft/` is a bundled sample application, not part of the OS image or launcher.

## Source of truth

| Concern | Authority | Notes |
|---|---|---|
| TsuchiOS version | `os/TSUCHIOS_VERSION` | Written into `/etc/os-release`, the `.bosupd` manifest, artifact names. |
| Upstream BaseOS version | `os/VERSION` | Never the TsuchiOS version. |
| Device matrix | `os/devices.json` | Validated by `os/tools/device_profile.py`; drives image build and manifests. |
| Launcher behaviour | `src/` | Single C binary; no generated copy of the launcher exists elsewhere. |
| Launcher source assets | `assets/` | Fonts, app icons, UI sounds and the RetroArch HUD. `work/` is build output only. |
| Card-side scripts | `tools/baseos/System/` | Copied into a `make_dist.py` pack, then into p7 by `os/inject-launcher.sh`. |
| Rootfs scripts and units | `os/overlay/` | Copied into the rootfs by `os/build-rootfs.sh`. |
| UI translations | `lang/<code>.txt` | Keys are extracted from C by `tools/lang/extract.py`. |
| Device settings keys | `src/sysconf.c` (`keys[]`) | Shell callers go through `tsuchi --get`; `osctl settings` wraps it. |
| Runtime control paths | `src/paths.h` | FIFO/state/ack endpoints are checked against `osctl` and `tsuchi-ctl` by the hygiene test. |
| Launcher page names | `src/screens.c` | State JSON, FIFO navigation and the `osctl` help page list; the hygiene test compares the remote names. |
| Installed core locations | `src/data.c` (`cores_installed_count`) | Same four trees as `osctl cores` and `play.sh`; the hygiene test compares the C and shell lists. |
| System control commands | `os/overlay/usr/bin/osctl` | The only supported shell control plane. |
| Stock runtime layout | `tools/stock/make_runtime.sh` | Inputs are user-supplied stock images, never committed. |
| Release artifacts | `os/build-tsuchios.sh` | One command produces the `.img.zip` and `.bosupd` pair. |

When two files appear to define the same thing, the table above decides which
one is canonical. The other must be deleted or generated, not edited in
parallel.

## Launcher modules (`src/`)

Dependencies point downwards. A module may use `util` and `tsuchi.h`; domain
modules must not call UI code.

| Layer | Modules | Responsibility |
|---|---|---|
| Entry | `main.c` | Argument parsing, asset/config discovery, process modes (`--powerd`, `--get/--set`, screenshot, tests). |
| Composition | `ui.c` | Event loop, navigation, redraw policy, shared screen state. The composition root. |
| UI pages | `ui_draw.c`, `ui_books.c`, `ui_ssh.c`, `ui_bt.c`, `ui_net.c`, `ui_ai.c`, `ui_info.c`, `ui_cheats.c`, `ui_cheevos.c`, `ui_netplay.c`, `ui_savemgr.c`, `ui_m3u.c`, `ui_pick.c` | Shared drawing vocabulary and self-contained pages extracted from `ui.c`; `ui_internal.h` is the subsystem-private contract. |
| Domain | `data.c`, `alpha.c`, `browse.c`, `tasks.c`, `webdash.c`, `pmcheck.c`, `metadata.c`, `scraper.c`, `themepack.c`, `collections.c`, `quickmenu.c`, `saveshare.c`, `video.c`, `savemgr.c`, `m3u.c`, `pick.c` | ROM library, folder browse, pinyin letter-jump keys, maintenance tasks, LAN status page, PortMaster file check, offline/online metadata, themes, collections, RetroArch control, LAN save sharing, video playback, save-state delete/copy, multi-disc playlist helper, random picker. Headless and host-testable. |
| Platform | `disp.c`, `gfx.c`, `input.c`, `hw.c`, `power.c`, `sfx.c`, `wifi.c`, `bt.c`, `sysconf.c` | Framebuffer and scaling, drawing/text, evdev, hardware knobs, power daemon, audio, Wi-Fi, Bluetooth, settings file. |
| Shared | `util.c`, `screens.c` | Small string/path/file helpers; the single page-name registry used by state JSON, FIFO and `osctl`. |

Rules:

1. `ui.c` may depend on domain and platform modules; the reverse is forbidden.
2. Domain modules stay free of display, input and UI dependencies so the host
   tests in `tools/tests/` can compile them alone.
3. New cross-cutting helpers go in `util.c` once, not as a private copy in each
   module. A helper stays private when its semantics are genuinely local.
4. Filesystem roots and candidate search paths belong in one place, not
   repeated string literals (see the backlog for the remaining work).

## Runtime state ownership

| State | Path | Owner | Lifetime |
|---|---|---|---|
| Device settings | `/data/tsuchi/system.conf` | `sysconf.c`; shell reads through `tsuchi --get` | Survives updates |
| Launcher state / input FIFOs | `/tmp/tsuchi.state`, `/tmp/tsuchi.input` | `ui.c`; consumed by `osctl` | Boot |
| Agent audit log | `/data/os/agent.log` | `osctl` | Persistent |
| History, collections, play time | `/data/tsuchi/*.txt` | `data.c`, `collections.c` | Persistent |
| SSH keys | `/data/ssh/` | `os/overlay/usr/sbin/*`, `osctl` | Persistent |
| Wi-Fi config | `/data/` (wpa_supplicant) | `os/overlay/usr/sbin/*` | Persistent |
| Game library and saves | `/mnt/sdcard/` | user / launcher | User card |
| System card content | `/mnt/system/` | image + `inject-launcher.sh` | Replaced by update |

## Build and packaging

```
os/build-tsuchios.sh <target>
  ├─ fetch-prepared.sh / prepare-stock.sh     vendor inputs (not committed)
  ├─ build-rootfs.sh                          BusyBox rootfs + os/overlay
  ├─ test-boot-qemu.sh                        userspace smoke test
  ├─ build-image.sh                           GPT image, p5 rootfs, p7 system
  ├─ inject-launcher.sh <pack>                optional TSUCHI_PACK
  ├─ build-update.sh                          .bosupd for slot A/B
  └─ zip                                      tsuchios-<target>-<version>.img.zip
```

The launcher pack itself is built by `tools/make_dist.py` from
`tools/baseos/System/` plus the assets in `assets/` (fonts, icons, sounds, HUD). The
pack is the only interface between the C project and the OS image.

## Enforceable checks

- `python tools/tests/run_all.py --quick` runs the host suite (C modules,
  shell contracts, repository hygiene); tests that need Docker, qemu or a
  built launcher skip themselves. `run_all.py` runs all of them, including the
  image-level integration tests.
- `python tools/tests/test-repo-hygiene.py` rejects tracked build debris,
  duplicate vendored headers, forbidden internal documents and private paths.
- C modules are compiled on the host by the tests in `tools/tests/`; the full
  launcher is cross-compiled by `tools/build_tsuchi.py` / CI.
- `os/tests/` covers the boot, update, storage and control-plane contracts.

Add a check to the hygiene test whenever a rule in this document can be
verified mechanically.
