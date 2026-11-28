# Hardware validation

The panel, Bluetooth and stock-app checks need a physical handheld. Run:

```sh
ssh root@tsuchi.local 'sh -s' < tools/validate-hardware.sh
```

or copy the script to the card and run it locally. It checks what software can
see (framebuffer mode, UI acknowledgement, radios, stock app paths, cores,
curl/wget, update usage) and prints the remaining human checks.

## Expected geometry

`disp.c` keeps a 720×720 logical canvas and letterboxes a centred square when
the panel rejects 720×720:

| Panel | Drawn canvas | Offset |
|---|---|---|
| 720×720 | 720×720 | 0,0 |
| 640×480 | 480×480 | x=80 |
| 720×480 | 480×480 | x=120 |
| 480×640 | 480×480 | y=80 |
| HDMI 1280×720 | 720×720 | x=280 |

The arithmetic is covered by `tools/tests/test-scale.sh`; the panel check is
whether that square is readable and correctly oriented in the hand.

## Human checklist

1. **Panel**: text is readable, nothing is clipped, the UI is upright in the
   orientation the device is held. Check Home, Settings, About and the game
   list at 640×480 / 720×480 / 480×640.
2. **Bluetooth PIN**: pair a device that asks for a code. Bluetooth page →
   `SELECT` → type the PIN/confirmation → `A`. Record the device model.
3. **PSP / NDS / OpenBOR**: with the stock app tree on card 1, launch one game
   from each app and return with `MENU+SELECT`; confirm the save-state path.
4. **OTA**: copy a `.bosupd` to the card root (or run `osctl update <url>`),
   reboot, confirm the new version in About, then confirm the A/B slot.
5. **Screenshots**: compare `/tmp/hw-home.bmp` with `docs/img/home-ai.png`.

## 2026-11-28 — RG CubeXX, 0.4.0

Checked on a real RG CubeXX (720×720, two cards):

- framebuffer `U:720x720p-59`, UI/screenshot/keys pass;
- 91 cores visible in `osctl cores`;
- OTA 0.3.2 → 0.3.3 wrote slot A and confirmed 0.3.3 after one power cycle
  (the first boot after that update did not come up; a second boot did).
  OTA 0.3.3 → 0.4.0 then booted on the first attempt;
- static HUD visible over a running FC game; `SHOW_MSG` OSD visible for
  volume;
- English UI renders; save-sharing upload works (18-byte test file);
- Bluetooth powered, scan and the PIN entry page work; no peripheral was
  available for a full PIN pairing;
- the stock app tree on this card has only RetroArch, so PSP/NDS/OpenBOR
  launches could not be checked;
- `osctl game exit` now saves and falls back to the process group because
  this RetroArch build drops some `QUIT` datagrams (libretro#4718).

