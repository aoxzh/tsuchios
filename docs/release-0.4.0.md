# TsuchiOS 0.4.0

Released 2026-11-28. Hardware-validated on an RG CubeXX (720×720, two cards).

## Download

| File | Use |
|---|---|
| `tsuchios-rgcubexx-0.4.0.img.zip` | Flash once to the system card (TF1). Includes the OS, launcher and HUD. |
| `tsuchios-rgcubexx-0.4.0.bosupd` | A/B update: copy to the card root and reboot. |
| `tsuchios-rgcubexx-0.4.0-pack.zip` | Launcher and assets, for updating an existing card without reflashing. |

`SHA256SUMS.txt` is published next to the files.

## User-visible

- **English UI is complete**: every string drawn by the launcher now has an
  English entry; the save-sharing web page is bilingual.
- **In-game HUD**: `play.sh` composites a transparent TsuchiOS HUD over games
  that have no per-system bezel overlay. Disable with `overlay=off` in
  `System/shaders.conf` or `TSUCHI_HUD=0`.
- **Live OSD**: volume and brightness changes in a game show a RetroArch
  `SHOW_MSG` overlay, so the hotkeys have immediate feedback.
- **Correct core list**: the settings action and `osctl cores` now both read
  the stock runtime's `cores/` directory.
- **Panel scaling**: the 720×720 logical canvas is letterboxed on 640×480,
  720×480 and 480×640 panels; geometry is covered by `test-scale.sh`.
- **Packaging**: `System/shaders.conf` and `System/stock-input.sh` now travel
  with the card pack, so fresh installs get the shader/bezel defaults and the
  vendor pad mapping.
- **Game exit**: `osctl game exit` saves and then ends the game's process
  group if RetroArch drops the network `QUIT` datagram (a known RetroArch
  polling bug).
- **Bluetooth PIN** and PSP/NDS stock-app support remain best-effort and need
  hardware validation.

## Under the hood

- `ui.c` split into `ui_draw.c`, `ui_books.c`, `ui_ssh.c`, `ui_bt.c`,
  `ui_net.c`, `ui_ai.c`, `ui_info.c` under a private `ui_internal.h`.
- `src/util.c`, `src/paths.h` and `src/screens.c` are the single sources for
  path helpers, control paths and screen names.
- `osctl` owns power/apps/cores; `tsuchi-ctl` delegates on TsuchiOS.
- One host test entry point (`tools/tests/run_all.py`) and a repository
  hygiene gate covering canonical files, private paths, model IDs, release
  version, app/core roots, screen registry, translations and the generated
  Claude skill.

## Updating from 0.3.x

The `.bosupd` payload updates the rootfs slot only. The launcher, assets,
English table and HUD live on the system card's FAT partition. After the OTA,
copy the contents of `tsuchios-rgcubexx-0.4.0-pack.zip` to `/mnt/system`
(make it writable with `osctl syscard rw`, then `osctl syscard ro`), or flash
the full `.img.zip`.

Settings, saves and SSH keys live in `/data` and survive updates. If the first
boot after an update stays black, power-cycle once; the A/B trial falls back
after repeated failed boots.

## Known limits

- Hardware validation of the smaller panels, a full Bluetooth PIN pairing,
  PSP/NDS launch and OpenBOR still needs the physical handheld; see
  `docs/hardware-validation.md`.
- The HUD is static (wordmark + hotkeys). Battery/time/notifications need a
  compositor or RetroArch's native OSD/menu.
- RetroArch, cores, ROMs and vendor binaries are not part of the release; see
  the README for the stock runtime extraction step.
