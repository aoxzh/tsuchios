# TsuchiOS 0.5.2

Released 2026-12-15. This is the first published image after 0.4.0.
Tag v0.5.0 still points at `35b6702` and was not moved. Tag v0.5.1 still
points at `e94cfab` and was not moved. Neither tag received a GitHub
Release.

v0.5.0's image job died because Ubuntu 22.04's Python 3.10 calls
`XML_SetHashSalt16Bytes` and the stock `libexpat` did not provide it.
v0.5.1 ships jammy `libexpat1` with that symbol, but its image job died
before the library build started: a comment inside the single-quoted
docker script contained an apostrophe (`jammy's`), which closed the
quote. `sh` then reported `Syntax error: "(" unexpected` in
`os/build-glibc-runtime.sh`. This release removes that apostrophe. The
host test suite now runs `sh -n` on that script.

This host did not flash a card or boot the handheld for 0.5.2.
The user guide is https://aoxzh.github.io/tsuchios/.

## Download

| File | Use |
|---|---|
| `tsuchios-rgcubexx-0.5.2.img.zip` | Flash once to the system card (TF1). Includes the OS, launcher and HUD. |
| `tsuchios-rgcubexx-0.5.2.bosupd` | A/B update: copy to the card root and reboot. |
| `tsuchios-rgcubexx-0.5.2-pack.zip` | Launcher and assets, for updating an existing card without reflashing. |

`SHA256SUMS.txt` is published next to the files.

## User-visible since 0.4.0

- **Backups include the real settings.** `osctl backup` archives `system.conf`, Wi-Fi, collections, the button map, and other regular files under `/data/tsuchi`, plus SSH keys. Logs and caches stay out. Apps → 维护 → 备份设置 writes that archive to the games card. 恢复备份 writes the newest `.tar.gz` in `Backup/` back, after a confirm step. It does not delete games or saves. The LAN page cannot back up or restore.
- **Firmware check.** Apps → 固件检查, or **Y** on About, lists missing BIOS files for PS, CD systems, Saturn, 3DO, PCFX, NeoCD, and NDS. It does not download a BIOS or block launch.
- **Newly added.** Apps → 最近加入 lists ROMs by file time, newest first. That is not the play-history list. **A** starts one.
- **Screenshots.** The app-list 截图 entry shows saved pictures. **A** opens one. **X** captures another. The apps-grid tile still saves immediately.
- **Factory reset** also clears per-game `game-*.txt` files and `/data/os/ssh.off` / `adb.off`. Favourites, collections, the hidden list, history, and play time stay.

The 0.5.0 notes still describe the launcher work on that tag (letter jump, the LAN page, per-game launch options, and the rest of that tree). Those notes were written for a release that never received image files. 0.5.1 has the same launcher changes as this release, and also never received image files.

## Updating from 0.4.0

The `.bosupd` payload updates the rootfs slot only. The launcher and the guide live on the system card. After the OTA, copy `tsuchios-rgcubexx-0.5.2-pack.zip` to `/mnt/system` (`osctl syscard rw`, then `osctl syscard ro`), or flash the full `.img.zip`.

Settings, saves, and SSH keys in `/data` survive the update.

## Known limits

- No live in-game battery or clock HUD.
- PortMaster on the Applications page only checks that bash, Python, and SDL2 are present. It does not install or start a port.
- RetroArch, cores, BIOS, cheats, and ROMs are not in this release.
- The new screens were not checked on the panel.
