# PortMaster check

**Apps → 应用 → PortMaster** (`osctl ui screen pmcheck`) looks for three
files and nothing else:

| Path | Why it is there |
|---|---|
| `/usr/bin/bash` | PortMaster scripts are bash. |
| `/usr/bin/python3` | The PortMaster UI and downloader. |
| `/usr/lib/libSDL2-2.0.so.0` | The Mali fbdev SDL used by ports. |

Found means the file is on this image. Missing means this page will not
install it. All three present still does **not** mean a port can draw: a
64-bit Mali window on `fb0` has not been proven on a real panel, and neither
have `uinput`, audio, or quitting with the power button.

This page does not unpack PortMaster, does not download a port, and does not
start one.
