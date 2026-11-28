"""Smoke-test the installed WordCraft.sh launcher script on the H700."""
import os
import shutil
import signal
import subprocess
import time

APP = "/mnt/mmc/Roms/APPS/WordCraft"
FRAMES = "/tmp/wc_install_frames"
shutil.rmtree(FRAMES, ignore_errors=True)
os.makedirs(FRAMES, exist_ok=True)
env = os.environ.copy()
env["WORDCRAFT_FRAME_DIR"] = FRAMES
env["PYSDL2_DLL_PATH"] = "/usr/lib"
p = subprocess.Popen(
    ["bash", "WordCraft.sh"], cwd=APP, env=env,
    stdout=open("/tmp/wc_install_out.log", "wb"),
    stderr=subprocess.STDOUT,
    start_new_session=True,
)
time.sleep(7)
print("launcher pid", p.pid, "rc", p.poll(), flush=True)
subprocess.run(["ps", "-eo", "pid,ppid,pcpu,rss,comm,args"], check=False)
print("frames", sorted(os.listdir(FRAMES)), flush=True)
print("app log size", os.path.getsize(os.path.join(APP, "log.txt")) if os.path.exists(os.path.join(APP, "log.txt")) else "missing", flush=True)
print("userdata", os.listdir(os.path.join(APP, "wordcraft", "userdata")) if os.path.isdir(os.path.join(APP, "wordcraft", "userdata")) else "missing", flush=True)
try:
    os.killpg(os.getpgid(p.pid), signal.SIGTERM)
except Exception as exc:
    print("killpg", exc, flush=True)
for _ in range(30):
    if p.poll() is not None:
        break
    time.sleep(0.1)
if p.poll() is None:
    try:
        os.killpg(os.getpgid(p.pid), signal.SIGKILL)
    except Exception:
        pass
p.wait(timeout=3)
print("launcher rc after stop", p.returncode, flush=True)
print("out log", open("/tmp/wc_install_out.log", encoding="utf-8", errors="replace").read()[-1000:], flush=True)
print("SMOKE DONE", flush=True)
