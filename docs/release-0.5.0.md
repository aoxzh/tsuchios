# TsuchiOS 0.5.0

Released 2026-12-09. This release is the consolidated stack that was open as
pull requests #1, #2, and #4–#70. Those PRs are closed. The code that landed
is the tree of #70 (`efdac58`); #71, #72, and #74 carried it onto `main`.

Image files are attached by the release workflow, the same way as 0.4.0.
This host did not flash a card or boot the handheld for 0.5.0.

## Download

| File | Use |
|---|---|
| `tsuchios-rgcubexx-0.5.0.img.zip` | Flash once to the system card (TF1). Includes the OS, launcher and HUD. |
| `tsuchios-rgcubexx-0.5.0.bosupd` | A/B update: copy to the card root and reboot. |
| `tsuchios-rgcubexx-0.5.0-pack.zip` | Launcher and assets, for updating an existing card without reflashing. |

`SHA256SUMS.txt` is published next to the files.

## User-visible

- **User guide.** A bilingual site (Chinese and English) covers the launcher
  tour, hotkeys, install, and the agent manual.
- **Letter jump.** The game list can jump straight to a letter. Name sorting
  still groups by pinyin.
- **Maintenance.** The on-device task list can check config, clear scan and
  theme caches, report free space, and rescan. Clearing play history asks
  first. The web page cannot clear history, rescan, or start a game.
- **LAN status page.** `osctl web` serves port 8765 with no password: status,
  recent play, collections, and a folder browser under `Roms/`.
- **Library browsing.** The directory browser can open a ROM in a subfolder.
  Nested scan stays off unless `scan_nested` is set. Agents can list nested
  ROMs, play time, themes, favourite paths, ROM counts, screenshots, recently
  added files, duplicate titles, missing playlist entries, playlist tracks,
  BIOS gaps, sidecar art, core overrides, cheat files, and soft patches.
  Those reports do not download BIOS, read cheat or patch contents, enable
  cheats, or apply IPS/BPS.
- **Launcher settings.** 12-hour clock, low-battery tint, UI click sounds,
  and show-filename are launcher-only. Confirm-before-launch defaults to off,
  and the highlighted button is Cancel. `osctl launch` still starts at once.
- **Per-game launch options.** One ROM can remember a CPU mode and a set of
  RetroArch settings for the next launch: video thread, integer scale, mute,
  bilinear filter, rewind, rewind step, rewind buffer, fast-forward cap and
  frame skip, volume, aspect, rotation, run-ahead (no second core), frame
  delay, automatic frame delay, max frame latency, auto save/load, save-slot
  advance, SRAM flush interval, overscan, vertical sync, swap interval,
  swapchain size, hard sync, black frames, audio latency, sync, sample rate,
  resampler, timing skew, dynamic rate control, input poll timing, turbo
  period, and turbo mode. A missing row leaves RetroArch's own setting.
  None of these draw over the game.
- **Time zones.** `osctl zones` lists the same 22 zones as the settings page
  and does not change the current zone.
- **HDMI math.** `osctl geometry` reports the centered rectangle. It does not
  switch the output.

## Under the hood

- The web dashboard, `osctl`, and the MCP tools read the same per-game files.
- Host tests cover each new store, `play.sh` argument passing, and the
  dashboard. `lang/en.txt` is 640/640.

## Updating from 0.4.0

The `.bosupd` payload updates the rootfs slot only. The launcher and the
guide live on the system card. After the OTA, copy
`tsuchios-rgcubexx-0.5.0-pack.zip` to `/mnt/system` (`osctl syscard rw`, then
`osctl syscard ro`), or flash the full `.img.zip`.

Settings, saves, and SSH keys in `/data` survive the update. Per-game files
under `/data/tsuchi/` are included in the usual backup list.

## Known limits

- No live in-game battery or clock HUD. RetroArch still owns the GL surface
  while a game runs.
- PortMaster on the Applications page only checks that bash, Python, and
  SDL2 are present. It does not install or start a port.
- RetroArch, cores, BIOS, cheats, and ROMs are not in this release.
- HDMI geometry was not checked with a cable. The new screens were not
  checked on the panel.
