"""End-to-end run of WordCraft on the H700 with a virtual ANBERNIC pad.

It starts the real SDL app, drives the UI through uinput, saves every rendered
frame to /tmp/wc_frames, then shuts the app down.
"""
import fcntl
import os
import shutil
import signal
import struct
import subprocess
import sys
import time

APP = "/mnt/data/wc_test"
FRAMES = "/tmp/wc_frames"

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
os.write(fd, struct.pack("80sHHHHI", b"ANBERNIC-test", 3, 1, 1, 1, 0) + b"\0" * (64 * 4 * 4))
fcntl.ioctl(fd, UI_DEV_CREATE)
time.sleep(0.5)

path = None
seen = False
for line in open("/proc/bus/input/devices", encoding="utf-8"):
    if 'Name="ANBERNIC-test"' in line:
        seen = True
    if seen and line.startswith("H: Handlers="):
        for tok in line.split():
            if tok.startswith("event"):
                path = "/dev/input/" + tok
                break
        break
print("virtual pad", path, flush=True)
assert path, "uinput node not found"


def send(typ, code, value):
    os.write(fd, struct.pack("llHHi", 0, 0, typ, code, value))
    os.write(fd, struct.pack("llHHi", 0, 0, EV_SYN, 0, 0))
    time.sleep(0.08)


def tap_key(code):
    send(EV_KEY, code, 1)
    send(EV_KEY, code, 0)


def tap_hat(code, value):
    send(EV_ABS, code, value)
    time.sleep(0.12)
    send(EV_ABS, code, 0)


shutil.rmtree(FRAMES, ignore_errors=True)
os.makedirs(FRAMES, exist_ok=True)
log = open("/tmp/wc_app.log", "wb")
env = os.environ.copy()
env["WORDCRAFT_INPUT_DEVICE"] = path
env["WORDCRAFT_FRAME_DIR"] = FRAMES
env["PYSDL2_DLL_PATH"] = "/usr/lib"
p = subprocess.Popen(
    [sys.executable, "main.py"], cwd=APP, env=env, stdout=log, stderr=subprocess.STDOUT,
)
time.sleep(5)
print("app pid", p.pid, "rc", p.poll(), flush=True)

# Home -> start session
tap_key(304)
time.sleep(2.0)
# Quiz: up should wrap 0 -> 3, down should go 3 -> 0.
tap_hat(ABS_HAT0Y, -1)
time.sleep(1.2)
tap_hat(ABS_HAT0Y, 1)
time.sleep(1.2)
# Answer and advance to the feedback page, then to the next question.
tap_key(304)
time.sleep(1.5)
tap_key(304)
time.sleep(1.5)
# Back to the home screen.
tap_key(305)
time.sleep(1.2)

frames = sorted(os.listdir(FRAMES))
print("frames", len(frames), frames, flush=True)
print("app rc after run", p.poll(), flush=True)
try:
    with open("/proc/%d/status" % p.pid, encoding="utf-8") as f:
        for line in f:
            if line.startswith(("VmRSS", "Threads")):
                print(line.strip(), flush=True)
except Exception as exc:
    print("status", exc, flush=True)

p.terminate()
for _ in range(30):
    if p.poll() is not None:
        break
    time.sleep(0.1)
if p.poll() is None:
    p.kill()
p.wait(timeout=3)
log.close()
fcntl.ioctl(fd, UI_DEV_DESTROY)
os.close(fd)
print("app log:", flush=True)
print(open("/tmp/wc_app.log", encoding="utf-8", errors="replace").read()[-3000:], flush=True)
print("E2E DONE", flush=True)
