#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Print SDL GameController mappings for the built-in pad ("ANBERNIC-keys").

PortMaster's gamecontrollerdb.txt has no line for the H700 pad as the vendor
kernel exposes it, and an SDL mapping is keyed by a GUID that SDL derives at
run time (bus, vendor, product, version and, since SDL 2.26, a CRC of the
name). So ask this image's SDL for the GUID instead of guessing it, and print:

    <guid>,ANBERNIC-keys,<mapping>          for SDL >= 2.26 (ours)
    <guid without CRC>,ANBERNIC-keys,...    for older SDLs some ports bundle
    # analogsticks=<n>                      for PortMaster's ANALOGSTICKS

Button numbers are computed from the pad's own evdev key list, the way SDL
numbers them, never hard-coded:

    this image's SDL (SDL-malifbdev-rot)   every key code in ascending order
    upstream SDL (bundled by some ports)   codes from BTN_JOYSTICK up, then
                                           the codes below it

The pad reports ESC and the volume keys (1, 114, 115) as well, so on this
image BTN_SOUTH is button 3, not 0: a table copied from RetroArch's
autoconfig (which counts like upstream SDL) put every button three off.

Buttons are mapped by their printed labels, as the launcher and RetroArch do
(NextUI's H700 table agrees): A 304, B 305, X 307, Y 306, L1 308, R1 309,
SELECT 310, START 311, MENU 312, L3 313, L2 314, R2 315, R3 316. SDL's "a"
is the button printed A. D-pad on hat 0.

Exit status 1 when SDL or the pad is missing (nothing is printed then).
"""
import ctypes
import os
import sys

NAME = os.environ.get("TSUCHI_PAD_NAME", "ANBERNIC-keys")
SDL_INIT_JOYSTICK = 0x00000200

# SDL name -> evdev code of the printed button
BUTTON_CODES = [
    ("a", 304), ("b", 305), ("x", 307), ("y", 306),
    ("leftshoulder", 308), ("rightshoulder", 309), ("back", 310), ("start", 311),
    ("guide", 312), ("leftstick", 313), ("lefttrigger", 314), ("righttrigger", 315),
    ("rightstick", 316),
]
BTN_JOYSTICK = 0x120
EV_KEY = 0x01
KEY_MAX = 0x2FF
DPAD_HAT = "dpup:h0.1,dpright:h0.2,dpdown:h0.4,dpleft:h0.8"
STICK_L = "leftx:a0,lefty:a1"
STICK_R = "rightx:a2,righty:a3"


class GUID(ctypes.Structure):
    _fields_ = [("data", ctypes.c_uint8 * 16)]


def key_codes(name):
    """Key codes the evdev node called `name` reports (EVIOCGBIT(EV_KEY))."""
    import fcntl
    import glob
    for sysname in sorted(glob.glob("/sys/class/input/event*/device/name")):
        try:
            with open(sysname) as f:
                if f.read().strip() != name:
                    continue
        except OSError:
            continue
        node = "/dev/input/" + sysname.split("/")[4]
        nbytes = KEY_MAX // 8 + 1
        buf = bytearray(nbytes)
        req = (2 << 30) | (nbytes << 16) | (ord("E") << 8) | (0x20 + EV_KEY)
        try:
            with open(node, "rb") as f:
                fcntl.ioctl(f, req, buf)
        except OSError:
            continue
        return [c for c in range(KEY_MAX + 1) if buf[c // 8] >> (c % 8) & 1]
    return []


def buttons(codes, upstream):
    """SDL mapping of the face/shoulder buttons for one SDL numbering."""
    order = sorted(codes)
    if upstream:
        order = [c for c in order if c >= BTN_JOYSTICK] + [c for c in order if c < BTN_JOYSTICK]
    index = {c: i for i, c in enumerate(order)}
    return ",".join(f"{n}:b{index[c]}" for n, c in BUTTON_CODES if c in index)


def load_sdl():
    path = os.environ.get("PYSDL2_DLL_PATH", "/usr/lib")
    for name in ("libSDL2-2.0.so.0", "libSDL2.so"):
        for cand in (os.path.join(path, name), name):
            try:
                return ctypes.CDLL(cand)
            except OSError:
                pass
    return None


def guid_string(sdl, guid):
    buf = ctypes.create_string_buffer(33)
    sdl.SDL_JoystickGetGUIDString(guid, buf, 33)
    return buf.value.decode()


def main():
    # No window, no sound: only the joystick subsystem is needed.
    os.environ.setdefault("SDL_VIDEODRIVER", "dummy")
    os.environ.setdefault("SDL_AUDIODRIVER", "dummy")
    sdl = load_sdl()
    if sdl is None:
        print("pad: no libSDL2", file=sys.stderr)
        return 1
    sdl.SDL_JoystickNameForIndex.restype = ctypes.c_char_p
    sdl.SDL_JoystickNameForIndex.argtypes = [ctypes.c_int]
    sdl.SDL_JoystickGetDeviceGUID.restype = GUID
    sdl.SDL_JoystickGetDeviceGUID.argtypes = [ctypes.c_int]
    sdl.SDL_JoystickGetGUIDString.argtypes = [GUID, ctypes.c_char_p, ctypes.c_int]
    sdl.SDL_JoystickOpen.restype = ctypes.c_void_p
    sdl.SDL_JoystickOpen.argtypes = [ctypes.c_int]
    for fn in ("SDL_JoystickNumAxes", "SDL_JoystickNumHats", "SDL_JoystickNumButtons"):
        getattr(sdl, fn).argtypes = [ctypes.c_void_p]
    sdl.SDL_JoystickClose.argtypes = [ctypes.c_void_p]

    if sdl.SDL_Init(SDL_INIT_JOYSTICK) != 0:
        print("pad: SDL_Init failed", file=sys.stderr)
        return 1
    try:
        for i in range(sdl.SDL_NumJoysticks()):
            name = (sdl.SDL_JoystickNameForIndex(i) or b"").decode(errors="replace")
            if name != NAME:
                continue
            guid = sdl.SDL_JoystickGetDeviceGUID(i)
            js = sdl.SDL_JoystickOpen(i)
            axes = sdl.SDL_JoystickNumAxes(js) if js else 0
            hats = sdl.SDL_JoystickNumHats(js) if js else 0
            if js:
                sdl.SDL_JoystickClose(js)

            codes = key_codes(NAME)
            if not codes:
                print(f"pad: cannot read the key list of {NAME}", file=sys.stderr)
                return 1
            parts = []
            if hats > 0:
                parts.append(DPAD_HAT)
            sticks = 0
            if axes >= 2:
                parts.append(STICK_L)
                sticks = 1
            if axes >= 4:
                parts.append(STICK_R)
                sticks = 2
            mapping = ",".join([buttons(codes, False)] + parts) + ",platform:Linux,"
            legacy_mapping = ",".join([buttons(codes, True)] + parts) + ",platform:Linux,"

            exact = guid_string(sdl, guid)
            print(f"{exact},{NAME},{mapping}")
            # Bytes 2-3 hold the name CRC since SDL 2.26; older SDLs zero them.
            old = GUID()
            ctypes.memmove(old.data, guid.data, 16)
            old.data[2] = old.data[3] = 0
            legacy = guid_string(sdl, old)
            if legacy != exact:
                print(f"{legacy},{NAME},{legacy_mapping}")
            print(f"# analogsticks={sticks}")
            return 0
    finally:
        sdl.SDL_Quit()
    print(f"pad: no joystick named {NAME}", file=sys.stderr)
    return 1


if __name__ == "__main__":
    sys.exit(main())
