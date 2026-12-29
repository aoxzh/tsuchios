# Allwinner H700 Multi-Device Support

TsuchiOS is built on top of [BaseOS](../os/) (`os/devices.json`), which already maintains kernel, DTB, boot blobs, init, and rootfs profiles for **11 Anbernic Allwinner H700 handhelds**. Rather than hard-coding per-device quirks, the launcher and power daemon read the BaseOS device contract at `/etc/baseos-release` and adapt display scaling, panel rotation, input, clamshell lid events, RGB rings, and network UI automatically.

> **Hardware verification status:** Physical device testing has been carried out on the **Anbernic RG CubeXX (720×720)**. Adaptation for the other 10 H700 models is grounded in upstream BaseOS device manifests (`os/devices.json`, `os/manifest/prepared/*.json`) and community H700 conventions (muOS), and verified with host unit tests and framebuffer simulations — physical on-device sign-off is still needed for those models.

## Device Matrix

| Target (`os/devices.json`) | Model | Native Panel | Rotation | Wi-Fi / BT | Analog Sticks | Clamshell Lid | RGB Stick Rings |
|---|---|---|---|---|---|---|---|
| `rgcubexx` | Anbernic RG CubeXX | 720×720 (1:1) | 0° | Yes / Yes | Dual | No | 2 (`/dev/ttyS5`) |
| `rg35xxplus` | Anbernic RG35XX Plus / 2024 | 640×480 (4:3) | 0° | Yes / Yes | None | No | 0 |
| `rg35xxh` | Anbernic RG35XX H | 640×480 (4:3) | 0° | Yes / Yes | Dual | No | 0 |
| `rg35xxpro` | Anbernic RG35XX Pro | 640×480 (4:3) | 0° | Yes / Yes | Dual | No | 0 |
| `rg35xxsp` | Anbernic RG35XX SP | 640×480 (4:3) | 0° | Yes / Yes | None | **Yes** | 0 |
| `rg40xxh` | Anbernic RG40XX H | 640×480 (4:3) | 0° | Yes / Yes | Dual | No | 2 (`/dev/ttyS5`) |
| `rg40xxv` | Anbernic RG40XX V | 640×480 (4:3) | 0° | Yes / Yes | Single (left) | No | 1 (`/dev/ttyS5`) |
| `rg34xx` | Anbernic RG34XX | 720×480 (3:2) | 0° | Yes / Yes | None | No | 0 |
| `rg34xxsp` | Anbernic RG34XX SP | 720×480 (3:2) | 0° | Yes / Yes | Dual | **Yes** | 0 |
| `rgsp` | Anbernic RG SP | 720×480 (3:2) | 0° | Yes / Yes | None | **Yes** | 0 |
| `rg28xx` | Anbernic RG28XX | 480×640 (portrait) | **90° CCW** | No / No (USB dongle ok) | None | No | 0 |

## How Adaptation Works

### 1. Single Source of Truth (`/etc/baseos-release`)
BaseOS writes `BASEOS_TARGET`, `BASEOS_DEVICE`, `BASEOS_MODEL`, `BASEOS_PANEL_ROTATION_CCW`, `BASEOS_WIFI`, and `BASEOS_BLUETOOTH` into `/etc/baseos-release` during rootfs assembly (`os/build-rootfs.sh`). `src/device.c` parses this file once at startup (falling back to RG CubeXX defaults if absent, and overrideable via `TSUCHI_BASEOS_RELEASE` in host tests) and exposes a canonical `DeviceProfile` struct across the codebase.

### 2. Bilinear Scaling & Portrait Panel Rotation (`src/scale.c`, `src/disp.c`)
- **720×720 (RG CubeXX) and 1280×720 HDMI:** Zero-overhead 1:1 row copy (`memcpy`), centered on HDMI.
- **640×480 (RG35XX / RG40XX) and 720×480 (RG34XX / RG SP):** Fixed-point center-sampled **bilinear downscale** from the 720×720 UI canvas to 480×480 with clean side pillarboxes, keeping CJK glyphs and keycap hints sharp without nearest-neighbor stair-stepping.
- **480×640 portrait panels (RG28XX):** Applies the exact 90°/180°/270° CCW rotation convention used by BaseOS `os/src/fbsplash.c` (`disp_rotate_point`) directly inside the blit loop, automatically resetting to `0°` when HDMI output is active.

### 3. Analog Stick Navigation (`src/input.c`)
On models with one or two analog sticks (`rgcubexx`, `rg35xxh`, `rg35xxpro`, `rg34xxsp`, `rg40xxh`, `rg40xxv`), `src/input.c` probes each `/dev/input/event*` device's `EVIOCGABS(ABS_X / ABS_Y)` ranges at startup and translates left-stick deflections into menu `UP/DOWN/LEFT/RIGHT` navigation with a hysteresis deadzone (55% engage / 35% release) to avoid drift or bounce.

### 4. Clamshell Hall Lid Sleep & Wake (`src/power.c`)
On clamshell models (`rg35xxsp`, `rg34xxsp`, `rgsp`), `src/power.c` monitors both evdev `EV_SW` (`SW_LID`) events and a 500 ms sysfs polling fallback (`/sys/class/power_supply/axp2202-battery/hallkey` and `/sys/class/switch/hall/state`):
- Closing the lid triggers the configured sleep action (networked standby or deep `mem` suspend).
- Opening the lid while in networked standby wakes the screen immediately. (In deep `mem` suspend, BaseOS sets `os_sleep=16` on SP kernels so the POWER button wakes the handheld cleanly.)

### 5. Single-Ring vs. Dual-Ring RGB LEDs (`src/hw.c`)
- **Dual ring (`rgcubexx`, `rg40xxh`):** Drives all 16 RGB LEDs across both stick rings over `/dev/ttyS5`.
- **Single ring (`rg40xxv`):** Drives the 8 LEDs on the single stick ring cleanly without sending unused second-ring frames.
- **No RGB (`rg28xx`, `rg34xx*`, `rg35xx*`, `rgsp`):** Hides RGB controls cleanly and skips `/dev/ttyS5` probing.

### 6. Wi-Fi / Bluetooth-Less Models (`src/ui_net.c`, `src/ui_bt.c`, `src/ui_draw.c`, `src/ui.c`)
On models without built-in wireless radios (`rg28xx`), the status bar omits the crossed-out Wi-Fi icon when offline, **System** and **First setup** show **Not built-in** instead of a broken connection state, and **Network** / **Bluetooth** show clear empty states (while still supporting USB Wi-Fi adapters when plugged in).

## Building an Image for Another H700 Target

Locally on Linux (requires the cross toolchain and BaseOS host prerequisites):

```sh
./os/build-image.sh rg35xxsp      # or rg28xx, rg34xx, rg40xxh, rg40xxv, etc.
```

Or trigger the **build** workflow manually in GitHub Actions (**Actions → build → Run workflow**) and pick any of the 11 targets from the `target` dropdown.
