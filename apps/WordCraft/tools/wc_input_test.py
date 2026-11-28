"""Create a uinput ANBERNIC-like pad, feed known events, check InputManager."""
import fcntl
import glob
import os
import struct
import sys
import time

sys.path.insert(0, "/mnt/mmc/Roms/APPS/WordCraft")

UI_DEV_CREATE = 0x5501
UI_DEV_DESTROY = 0x5502
UI_SET_EVBIT = 0x40045564
UI_SET_KEYBIT = 0x40045565
UI_SET_ABSBIT = 0x40045567
EV_SYN, EV_KEY, EV_ABS = 0, 1, 3
ABS_HAT0X, ABS_HAT0Y = 16, 17

fd = os.open("/dev/uinput", os.O_WRONLY | os.O_NONBLOCK)
for ev in (EV_KEY, EV_ABS):
    fcntl.ioctl(fd, UI_SET_EVBIT, ev)
for key in (304, 305, 306, 307, 308, 309, 310, 311, 312, 314, 315):
    fcntl.ioctl(fd, UI_SET_KEYBIT, key)
for axis in (ABS_HAT0X, ABS_HAT0Y):
    fcntl.ioctl(fd, UI_SET_ABSBIT, axis)

name = b"ANBERNIC-test"
dev = struct.pack("80sHHHHI", name, 3, 1, 1, 1, 0)
dev += b"\0" * (64 * 4 * 4)
os.write(fd, dev)
fcntl.ioctl(fd, UI_DEV_CREATE)
time.sleep(0.5)

# Find the freshly created event node.
path = None
for line in open("/proc/bus/input/devices", encoding="utf-8"):
    if 'Name="ANBERNIC-test"' in line:
        path = line
    if path and line.startswith("H: Handlers="):
        for tok in line.split():
            if tok.startswith("event"):
                path = "/dev/input/" + tok
                break
        break
print("virtual device:", path)
assert path, "uinput node not found"

def send(typ, code, value):
    os.write(fd, struct.pack("llHHi", 0, 0, typ, code, value))
    os.write(fd, struct.pack("llHHi", 0, 0, EV_SYN, 0, 0))
    time.sleep(0.05)

from wordcraft.input import InputManager
os.environ["WORDCRAFT_INPUT_DEVICE"] = path
m = InputManager(1)
print("manager path:", m.path)
assert m.path == path, (m.path, path)

expected = []
for code, val, name_, sign in [
    (ABS_HAT0Y, -1, "DY", -1),
    (ABS_HAT0Y, 0, None, 0),
    (ABS_HAT0Y, 1, "DY", 1),
    (ABS_HAT0Y, 0, None, 0),
    (ABS_HAT0X, -1, "DX", -1),
    (ABS_HAT0X, 0, None, 0),
    (ABS_HAT0X, 1, "DX", 1),
    (ABS_HAT0X, 0, None, 0),
    (304, 1, "A", 1),
    (304, 0, None, 0),
    (306, 1, "X", 1),
    (306, 0, None, 0),
    (307, 1, "X", 1),
    (307, 0, None, 0),
]:
    if name_ is None:
        send(EV_ABS if code in (16, 17) else EV_KEY, code, 0)
    else:
        send(EV_ABS if code in (16, 17) else EV_KEY, code, val)
    got = m.poll()
    print("code %3d val %+d -> %s" % (code, val, got))
    if name_ is not None:
        assert (name_, sign) in got, (code, val, got)
    else:
        assert not got, (code, val, got)

# Hold down: initial +1, then a positive repeat after the hold delay.
send(EV_ABS, ABS_HAT0Y, 1)
first = m.poll()
time.sleep(0.45)
rep = m.poll()
print("hold down:", first, rep)
assert first == [("DY", 1)], first
assert ("DY", 1) in rep, rep
send(EV_ABS, ABS_HAT0Y, 0)
m.poll()

m.close()
fcntl.ioctl(fd, UI_DEV_DESTROY)
os.close(fd)
print("INPUT TEST OK")
