# TsuchiOS 0.5.5

Released 2026-12-29. This release adds multi-device support across all 11 Allwinner H700 handhelds defined in upstream BaseOS (`os/devices.json`), upgrades non-720×720 panel output with bilinear downscaling and automatic portrait rotation, polishes the remaining secondary launcher screens, and fixes a first-run setup time initialization bug. Earlier tags (`v0.5.0`–`v0.5.4`) are unchanged.

Verified locally with static ARM64 cross-compilation, multi-panel framebuffer simulations (`640×480`, `720×480`, and RG28XX `480×640` rotated 90° CCW), the full host test suite (92/92 tests passing), repository hygiene checks, and strict MkDocs builds. Physical hardware validation remains focused on the **RG CubeXX**; the other 10 H700 models have not been signed off on physical units yet. User guide: <https://aoxzh.github.io/tsuchios/> · Multi-device guide: [docs/h700-devices.md](h700-devices.md).

## Downloads

| File | Purpose |
|---|---|
| `tsuchios-rgcubexx-0.5.5.img.zip` | Full disk image for the system card (TF1). Flash once; includes the OS, launcher, and HUD. |
| `tsuchios-rgcubexx-0.5.5.bosupd` | A/B update package: copy to the games card root and reboot. |
| `tsuchios-rgcubexx-0.5.5-pack.zip` | Launcher binary and UI assets only, for updating an existing card without reflashing. |

`SHA256SUMS.txt` is published alongside the release files. To build an image for another H700 model, run `./os/build-image.sh <target>` or use the `target` dropdown in GitHub Actions (**Actions → build → Run workflow**).

## Multi-device Allwinner H700 support

- **Canonical device profile (`src/device.c`).** Reads BaseOS's `/etc/baseos-release` once at startup (overrideable via `TSUCHI_BASEOS_RELEASE` in host tests) to determine model name, panel rotation, Wi-Fi/Bluetooth presence, analog stick count, clamshell lid switch support, and RGB stick ring count across all 11 targets: `rgcubexx`, `rg35xxplus`, `rg35xxh`, `rg35xxpro`, `rg35xxsp`, `rg40xxh`, `rg40xxv`, `rg34xx`, `rg34xxsp`, `rgsp`, and `rg28xx`.
- **Fixed-point bilinear scaling & portrait panel rotation (`src/scale.c`, `src/disp.c`).**
  - Keeps zero-overhead 1:1 `memcpy` on 720×720 panels and 1280×720 HDMI.
  - Uses center-sampled bilinear downscaling with clean pillarboxing on 640×480 (RG35XX / RG40XX) and 720×480 (RG34XX / RG SP) displays so CJK text and button caps remain crisp.
  - Rotates 480×640 portrait panels (RG28XX) 90° CCW using the exact coordinate convention from BaseOS `fbsplash.c`, automatically returning to 0° when HDMI is active.
- **Analog stick menu navigation (`src/input.c`).** Probes per-device `EVIOCGABS(ABS_X / ABS_Y)` ranges and maps left-stick deflections to directional menu navigation with a 55% / 35% hysteresis deadzone.
- **Clamshell Hall lid sleep & wake (`src/power.c`).** Monitors `EV_SW` (`SW_LID`) plus a 500 ms sysfs polling fallback (`hallkey` / `hall/state`) on `rg35xxsp`, `rg34xxsp`, and `rgsp` for close-to-sleep and open-to-wake-from-standby.
- **Single- vs. dual-ring RGB LEDs (`src/hw.c`).** Supports dual rings (`rgcubexx`, `rg40xxh`), single ring (`rg40xxv`), and non-RGB models cleanly.
- **Wireless-less device handling (`src/ui_draw.c`, `src/ui_net.c`, `src/ui_bt.c`, `src/ui_info.c`).** Displays real model names and upright logical resolutions on About, omits the offline Wi-Fi icon on models without built-in Wi-Fi (such as RG28XX), and shows clear `"Not built-in"` states while still supporting USB Wi-Fi adapters.
- **CI target matrix & documentation.** Expanded `.github/workflows/build.yml` `workflow_dispatch` into an 11-model target dropdown and added [docs/h700-devices.md](h700-devices.md).

## Secondary UI polish & bug fixes

- **System (`draw_system`):** Removed redundant selection dots, added inline mini-sliders for brightness and volume, added `›` subpage chevrons, and surfaced `"Not built-in"` for missing Wi-Fi/Bluetooth radios.
- **Save sharing (`draw_saveshare`):** Added status card border and status indicator dot, refined row spacing, and replaced the plain-text footer with unified keycap hints.
- **Power modal (`draw_power`):** Added an accent title underline, improved padding, and replaced the plain-text footer with compact keycap hints.
- **Date & time (`draw_time`):** Added `-` and `:` separators between year/month/day and hour/minute boxes.
- **AI control (`ui_draw_ai`):** Added a 4-page indicator pill bar and moved the page-1 `"SSH settings"` shortcut into the keycap footer.
- **First setup (`ui_draw_setup`, `ui_setup_key`):** Styled checklist rows with `ui_sel_row` cards and chevrons while separating the `"Done / Start using it"` CTA; fixed a bug where opening **Time** from First setup left `time_v` uninitialized (`0000-00-00 00:00`) instead of loading the current system time.
- **Firmware check, PortMaster & Newly added (`draw_bios`, `draw_pm`, `draw_added`):** Added subtle card borders, semantic green `"Found"` pills, and tinted console tag pills.
- **Translations & tests:** Synced `lang/en.txt` (688/688 translated, 0 missing, 0 stale), added `tools/tests/test-device.sh`, and expanded `tools/tests/scale_test.c` for bilinear and 90° CCW rotation coverage.

## Updating from 0.5.4

`.bosupd` updates the rootfs slot only; launcher binaries, translations, and assets live on `/mnt/system`. After applying the OTA, copy `tsuchios-rgcubexx-0.5.5-pack.zip` onto `/mnt/system` (`osctl syscard rw`, copy, `osctl syscard ro`), or flash the full `.img.zip`. Settings, saves, and SSH keys in `/data` are preserved.

## Known limits

- No live in-game battery or clock HUD.
- PortMaster on the Apps page checks that bash, Python, and SDL2 are present, without installing or launching ports yet.
- RetroArch, cores, BIOS, cheats, and ROMs are not included in this release.
- Physical hardware testing outside the RG CubeXX (other 10 H700 models) is still pending.
