# TsuchiOS 0.5.3

Released 2026-12-23. This release is the launcher and runtime work since
0.5.2. Tags v0.5.0, v0.5.1, and v0.5.2 were not moved.

A local ARM64 QEMU pass, ASan/UBSan, and the host suite were run on the
tree before this version bump. This note does not claim a flash of a
physical card. The user guide is https://aoxzh.github.io/tsuchios/.

## Download

| File | Use |
|---|---|
| `tsuchios-rgcubexx-0.5.3.img.zip` | Flash once to the system card (TF1). Includes the OS, launcher and HUD. |
| `tsuchios-rgcubexx-0.5.3.bosupd` | A/B update: copy to the card root and reboot. |
| `tsuchios-rgcubexx-0.5.3-pack.zip` | Launcher and assets, for updating an existing card without reflashing. |

`SHA256SUMS.txt` is published next to the files.

## User-visible since 0.5.2

- **Hide and unhide on the panel.** Game options → 隐藏 takes a ROM off the home list, Recent, collections, and search. Apps → 已隐藏 lists those ROMs. **A** puts one back. The file stays. The folder browser can still open it.
- **Open the last game at boot.** Settings → 游戏 → 开机进入上次游戏 (`boot_last`) is off by default. When it is on, the first launcher start after a reboot opens the last played ROM. A hidden or missing ROM is skipped. Leaving the game returns to the launcher until the next reboot. With 启动前确认 also on, that boot launch no longer stops on the confirm dialog.
- **Library check.** Apps → 游戏库检查 has three lists, switched with **L/R**. 同名 is the same list as `osctl dupes`. 缺文件 is `osctl missing`. 失效记录 is `osctl stale`: history, favourites, the hidden list, or a collection still names a ROM that is gone. **A** drops that one list row. No ROM file is deleted.
- **Missing favourites stay.** `fav.txt` is the favourite path list. A favourite whose ROM is gone stays in the file across a launcher restart, so the library check can still show it. Putting the ROM back restores the star.
- **Search follows the list.** A hidden game is left out of search. With 只显示收藏 on, search returns favourites only.
- **Confirm once.** Launching a library ROM from 最近加入 or 目录 asks once when 启动前确认 is on. It used to ask twice.

## Runtime fixes

- `save_bmp` writes the BMP header as bytes. The old `int` stores were misaligned and UBSan rejected them.
- The launcher closes the `/dev/fb0` descriptor when the display shuts down. Returning from a game no longer leaks that descriptor.
- `tsuchi-sleep` reads `TSUCHI_SLEEP_LOCK`, default `/run/tsuchi-sleep.lock`, so a non-root test can use a temp lock file.

## Tests

- `tools/tests/run_all.py` counts a skip only when the last line starts with `SKIP`. `PASS test-ffskip` is a pass. The name contains `skip`, which used to count as skipped.
- The osctl ack test builds its fake launcher in the test temp directory, so a leftover `/tmp/tsuchi` directory does not break the suite.

## Updating from 0.5.2

The `.bosupd` payload updates the rootfs slot only. The launcher and the guide live on the system card. After the OTA, copy `tsuchios-rgcubexx-0.5.3-pack.zip` to `/mnt/system` (`osctl syscard rw`, then `osctl syscard ro`), or flash the full `.img.zip`.

Settings, saves, and SSH keys in `/data` survive the update.

## Known limits

- No live in-game battery or clock HUD.
- PortMaster on the Applications page only checks that bash, Python, and SDL2 are present. It does not install or start a port.
- RetroArch, cores, BIOS, cheats, and ROMs are not in this release.
- This release note does not replace a check on the physical panel.
