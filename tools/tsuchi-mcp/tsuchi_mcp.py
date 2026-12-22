#!/usr/bin/env python3
"""tsuchi-mcp - an MCP server that lets a computer-side AI agent drive a
Tsuchi OS handheld.

A thin wrapper around the device's own `osctl` (docs/agent-control.md):
deterministic commands, JSON answers, screenshots converted to PNG for the
model. Anything osctl can do, an agent can also do over plain SSH; this server
exists for clients that only speak MCP (Claude Desktop, Cursor, ...).

Configuration (environment):
  TSUCHI_TRANSPORT  ssh | adb             (default ssh)
  TSUCHI_HOST       hostname or IP        (default tsuchi.local)
  TSUCHI_USER       ssh user              (default root)
  TSUCHI_PASS       ssh password          (default root; keys are tried first)
  TSUCHI_PORT       ssh port              (default 22)
  TSUCHI_KEY        private key file      (optional; else ssh-agent / ~/.ssh)

SSH uses paramiko when installed (keys, then password). Without paramiko it
falls back to the system `ssh`/`scp` in BatchMode, which needs key login
(`osctl ssh add-key`). ADB needs `adb` on PATH and a USB cable.

Register with an MCP client:
  {"mcpServers": {"tsuchi": {
      "command": "python",
      "args": ["<repo>/tools/tsuchi-mcp/tsuchi_mcp.py"],
      "env": {"TSUCHI_HOST": "tsuchi.local"}}}}
"""
import base64
import json
import os
import posixpath
import shlex
import struct
import subprocess
import sys
import tempfile
import zlib

TRANSPORT = os.environ.get("TSUCHI_TRANSPORT", "ssh")
HOST = os.environ.get("TSUCHI_HOST", "tsuchi.local")
USER = os.environ.get("TSUCHI_USER", "root")
PASSWORD = os.environ.get("TSUCHI_PASS", "root")
PORT = int(os.environ.get("TSUCHI_PORT", "22"))
KEY = os.environ.get("TSUCHI_KEY") or None


class DeviceError(Exception):
    pass


# ----------------------------------------------------------------- transport
class ParamikoTransport:
    def __init__(self):
        import paramiko
        c = paramiko.SSHClient()
        c.set_missing_host_key_policy(paramiko.AutoAddPolicy())
        try:
            c.connect(HOST, port=PORT, username=USER, key_filename=KEY, timeout=10,
                      banner_timeout=10, auth_timeout=10, look_for_keys=True, allow_agent=True)
        except paramiko.AuthenticationException:
            c.connect(HOST, port=PORT, username=USER, password=PASSWORD, timeout=10,
                      banner_timeout=10, auth_timeout=10, look_for_keys=False, allow_agent=False)
        self.c = c

    def run(self, cmd, timeout):
        _, out, err = self.c.exec_command(cmd, timeout=timeout)
        o = out.read().decode("utf-8", "replace")
        e = err.read().decode("utf-8", "replace")
        return out.channel.recv_exit_status(), o, e

    def pull(self, remote, local):
        sftp = self.c.open_sftp()
        try:
            sftp.get(remote, local)
        finally:
            sftp.close()

    def push(self, local, remote):
        sftp = self.c.open_sftp()
        try:
            sftp.put(local, remote)
        finally:
            sftp.close()


class CliSshTransport:
    """System OpenSSH in BatchMode: key login only, no extra Python packages."""
    def _base(self, tool):
        a = [tool, "-o", "BatchMode=yes", "-o", "StrictHostKeyChecking=accept-new",
             "-o", "ConnectTimeout=10"]
        if KEY:
            a += ["-i", KEY]
        a += (["-p", str(PORT)] if tool == "ssh" else ["-P", str(PORT)])
        return a

    def run(self, cmd, timeout):
        p = subprocess.run(self._base("ssh") + ["%s@%s" % (USER, HOST), cmd],
                           capture_output=True, timeout=timeout)
        if p.returncode == 255:
            raise DeviceError("ssh to %s failed (no key login? run: osctl ssh add-key ...): %s"
                              % (HOST, p.stderr.decode("utf-8", "replace").strip()))
        return p.returncode, p.stdout.decode("utf-8", "replace"), p.stderr.decode("utf-8", "replace")

    def pull(self, remote, local):
        subprocess.run(self._base("scp") + ["-q", "%s@%s:%s" % (USER, HOST, remote), local],
                       check=True, capture_output=True, timeout=60)

    def push(self, local, remote):
        subprocess.run(self._base("scp") + ["-q", local, "%s@%s:%s" % (USER, HOST, remote)],
                       check=True, capture_output=True, timeout=120)


class AdbTransport:
    def run(self, cmd, timeout):
        # adb shell loses the exit status on old adbd; append it to stdout.
        p = subprocess.run(["adb", "shell", cmd + "; echo __rc=$?"],
                           capture_output=True, timeout=timeout)
        o = p.stdout.decode("utf-8", "replace").replace("\r\n", "\n")
        rc = 1
        if "__rc=" in o:
            o, _, tail = o.rpartition("__rc=")
            rc = int(tail.strip() or 1)
        return rc, o, p.stderr.decode("utf-8", "replace")

    def pull(self, remote, local):
        subprocess.run(["adb", "pull", remote, local], check=True, capture_output=True, timeout=60)

    def push(self, local, remote):
        subprocess.run(["adb", "push", local, remote], check=True, capture_output=True, timeout=120)


_t = None


def transport():
    global _t
    if _t is None:
        if TRANSPORT == "adb":
            _t = AdbTransport()
        else:
            try:
                _t = ParamikoTransport()
            except ImportError:
                _t = CliSshTransport()
    return _t


def osctl(*args, timeout=60, ok_codes=(0,)):
    cmd = "osctl " + " ".join(shlex.quote(str(a)) for a in args)
    rc, out, err = transport().run(cmd, timeout)
    if rc not in ok_codes:
        hint = {2: "usage error", 3: "the launcher is not running - try tsuchi_frontend restart "
                "or tsuchi_doctor"}.get(rc, "exit %d" % rc)
        raise DeviceError(("%s: %s" % (hint, (out + err).strip())).strip())
    return out.strip()


# ----------------------------------------------------------------- images
def png(w, h, rows_rgb):
    def chunk(t, d):
        return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xFFFFFFFF)
    raw = b"".join(b"\x00" + r for r in rows_rgb)
    return (b"\x89PNG\r\n\x1a\n"
            + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(raw, 6))
            + chunk(b"IEND", b""))


def bgr_row(row, bpp):
    rgb = bytearray(len(row) // (bpp // 8) * 3)
    step = bpp // 8
    rgb[0::3] = row[2::step]
    rgb[1::3] = row[1::step]
    rgb[2::3] = row[0::step]
    return bytes(rgb)


def bmp_to_png(data):
    """24/32-bit uncompressed BMP (what the launcher writes) -> PNG."""
    if data[:2] != b"BM":
        raise DeviceError("screenshot is not a BMP")
    off = struct.unpack_from("<I", data, 10)[0]
    w = struct.unpack_from("<i", data, 18)[0]
    h = struct.unpack_from("<i", data, 22)[0]
    bpp = struct.unpack_from("<H", data, 28)[0]
    size = abs(h)
    stride = ((w * bpp + 31) // 32) * 4
    rows = []
    for y in range(size):
        sy = (size - 1 - y) if h > 0 else y
        rows.append(bgr_row(data[off + sy * stride: off + sy * stride + w * (bpp // 8)], bpp))
    return png(w, size, rows)


def raw_to_png(data, w, h, stride, bpp):
    """Raw framebuffer dump (osctl shot without the launcher), BGRA/BGR."""
    if bpp not in (24, 32):
        raise DeviceError("unsupported framebuffer depth %d" % bpp)
    rows = [bgr_row(data[y * stride: y * stride + w * (bpp // 8)], bpp) for y in range(h)]
    return png(w, h, rows)


# ----------------------------------------------------------------- tools
def text(s):
    return {"content": [{"type": "text", "text": s or "(ok)"}]}


def screenshot(_args):
    meta = json.loads(osctl("shot", "/tmp/mcp-shot.%s" % os.getpid(), timeout=30))
    fd, local = tempfile.mkstemp(suffix=".img")
    os.close(fd)
    try:
        transport().pull(meta["path"], local)
        data = open(local, "rb").read()
    finally:
        os.unlink(local)
        try:
            transport().run("rm -f %s" % shlex.quote(meta["path"]), 10)
        except Exception:
            pass
    if meta.get("format") == "raw":
        img = raw_to_png(data, meta["width"], meta["height"], meta["stride"], meta["bpp"])
        note = "framebuffer capture (launcher not running)"
    else:
        img = bmp_to_png(data)
        note = "launcher screenshot"
    return {"content": [{"type": "image", "data": base64.b64encode(img).decode("ascii"),
                         "mimeType": "image/png"},
                        {"type": "text", "text": note}]}


def press(a):
    keys = a["keys"].split() if isinstance(a["keys"], str) else list(a["keys"])
    return text(osctl("ui", "key", *keys))


def settings(a):
    if a.get("action", "get") == "get":
        if a.get("key"):
            return text(osctl("settings", "get", a["key"]))
        return text(osctl("settings"))
    v = a["value"]
    if isinstance(v, bool):
        v = 1 if v else 0
    return text(osctl("settings", "set", a["key"], str(v)))


def collections(a):
    act = a.get("action", "list")
    if act == "list":
        return text(osctl("collections", "list") or "(no collections)")
    if act == "add":
        return text(osctl("collections", "add", a["name"]))
    return text(osctl("collections", act, a["name"], a["rom"]))


def power(a):
    return text(osctl("power", a.get("action", "status"), timeout=90))


def saves(a):
    action = a.get("action", "status")
    args = ["save", action]
    if action == "on" and a.get("port"):
        args.append(str(a["port"]))
    elif action in ("peer", "pc"):
        key = "peer" if action == "peer" else "host"
        if not a.get(key):
            raise DeviceError("save %s needs %s=host[:port]" % (action, key))
        args.append(a[key])
    elif action == "send":
        if not a.get("host") or not a.get("file"):
            raise DeviceError("save send needs host=host[:port] and file=/path")
        args += [a["host"], a["file"]]
    return text(osctl(*args, timeout=30))


S = {"type": "string"}
TOOLS = [
    # name, description, properties, required, handler
    ("tsuchi_doctor", "Health check with evidence (failed mounts, launcher exit codes, this boot's log). "
     "Call this first when anything seems wrong.", {}, [],
     lambda a: text(osctl("doctor", ok_codes=(0, 1)))),
    ("tsuchi_info", "Device summary: OS version, card layout and free space, battery, Wi-Fi, "
     "which services run.", {}, [], lambda a: text(osctl("info"))),
    ("tsuchi_ai", "Machine-readable capability manifest: SSH/MCP endpoint, what is open to agents, "
     "every osctl command. Read this to discover what you can do.", {}, [],
     lambda a: text(osctl("ai"))),
    ("tsuchi_guide", "The full operating manual for agents (osctl agents): layout, rules, common tasks. "
     "Read before changing anything.", {}, [], lambda a: text(osctl("agents"))),
    ("tsuchi_logs", "Read a persistent log: boot (startup trail), frontend (launcher output), "
     "agent (what earlier agents changed) or kernel.",
     {"which": dict(S, enum=["boot", "frontend", "agent", "kernel"]), "lines": {"type": "integer"}},
     ["which"], lambda a: text(osctl("logs", a["which"], a.get("lines", 60)))),
    ("tsuchi_screenshot", "Capture the screen as a PNG image.", {}, [], screenshot),
    ("tsuchi_ui_state", "Launcher state as JSON: current page, selection, settings, theme, volume, "
     "brightness, Wi-Fi, battery.", {}, [], lambda a: text(osctl("ui", "state"))),
    ("tsuchi_press", "Press buttons in order, e.g. 'down down a'. Keys: up down left right a b x y "
     "l r l2 r2 start select mode volup voldown esc. On the game list, l2/r2 jump to the previous/next letter (pinyin for Chinese titles).", {"keys": S}, ["keys"], press),
    ("tsuchi_letter", "Jump the current game list to one letter, A-Z or #. Chinese titles use the pinyin of the visible title. Opens the game list first if another page is showing. Does not start a game.",
     {"letter": S}, ["letter"], lambda a: text(osctl("ui", "letter", a["letter"]))),
    ("tsuchi_go_to", "Jump to a launcher page: home apps net bt ssh info system settings search "
     "installed ai gameinfo themes scrape quickmenu saveshare tasks browse pmcheck bios added shots hidden library.", {"page": S}, ["page"], lambda a: text(osctl("ui", "screen", a["page"]))),
    ("tsuchi_gov", "Per-game CPU mode. action=get|set|clear. mode is 0 power-save, 1 balanced, "
     "2 performance. Stored in game-gov.txt and applied on the next launch when the kernel "
     "exports a governor. clear removes the override.",
     {"action": dict(S, enum=["get", "set", "clear"]), "rom": S, "mode": {"type": "integer"}},
     ["action", "rom"],
     lambda a: text(osctl("gov", a["action"], a["rom"], *([str(a["mode"])] if a["action"] == "set" else [])))),
    ("tsuchi_vthread", "Per-game RetroArch video_threaded. action=get|set|clear. mode 0 is off, 1 is on. "
     "Stored in game-thread.txt and passed on the next launch. This does not draw a battery or clock.",
     {"action": dict(S, enum=["get", "set", "clear"]), "rom": S, "mode": {"type": "integer"}},
     ["action", "rom"],
     lambda a: text(osctl("vthread", a["action"], a["rom"], *([str(a["mode"])] if a["action"] == "set" else [])))),
    ("tsuchi_iscale", "Per-game integer scaling. action=get|set|clear. mode 0 stretches, 1 sets RetroArch "
     "video_scale_integer. Stored in game-scale.txt and passed on the next launch. "
     "This does not draw a battery or clock.",
     {"action": dict(S, enum=["get", "set", "clear"]), "rom": S, "mode": {"type": "integer"}},
     ["action", "rom"],
     lambda a: text(osctl("iscale", a["action"], a["rom"], *([str(a["mode"])] if a["action"] == "set" else [])))),
    ("tsuchi_amute", "Per-game RetroArch audio_mute. action=get|set|clear. mode 0 is sound on, 1 is muted. "
     "Stored in game-mute.txt and passed on the next launch. This does not draw over the game.",
     {"action": dict(S, enum=["get", "set", "clear"]), "rom": S, "mode": {"type": "integer"}},
     ["action", "rom"],
     lambda a: text(osctl("amute", a["action"], a["rom"], *([str(a["mode"])] if a["action"] == "set" else [])))),
    ("tsuchi_vsmooth", "Per-game RetroArch video_smooth. action=get|set|clear. mode 0 is sharp pixels, 1 is bilinear. "
     "Stored in game-smooth.txt and passed on the next launch. This does not draw over the game.",
     {"action": dict(S, enum=["get", "set", "clear"]), "rom": S, "mode": {"type": "integer"}},
     ["action", "rom"],
     lambda a: text(osctl("vsmooth", a["action"], a["rom"], *([str(a["mode"])] if a["action"] == "set" else [])))),
    ("tsuchi_rewind", "Per-game RetroArch rewind_enable. action=get|set|clear. mode 0 is off, 1 is on. "
     "Stored in game-rewind.txt and passed on the next launch. This does not draw over the game.",
     {"action": dict(S, enum=["get", "set", "clear"]), "rom": S, "mode": {"type": "integer"}},
     ["action", "rom"],
     lambda a: text(osctl("rewind", a["action"], a["rom"], *([str(a["mode"])] if a["action"] == "set" else [])))),
    ("tsuchi_ffwd", "Per-game RetroArch fastforward_ratio. action=get|set|clear. "
     "mode 0 is unlimited, 2–5 is that many times. 1 is rejected. "
     "Stored in game-ffwd.txt and passed on the next launch as the cap used when fast-forward is held. "
     "The game does not start already sped up, and this does not draw over the game.",
     {"action": dict(S, enum=["get", "set", "clear"]), "rom": S, "mode": {"type": "integer"}},
     ["action", "rom"],
     lambda a: text(osctl("ffwd", a["action"], a["rom"], *([str(a["mode"])] if a["action"] == "set" else [])))),
    ("tsuchi_gvol", "Per-game RetroArch audio_volume in dB. action=get|set|clear. "
     "db is an integer from -12 to 12. 0 is stored and is different from no row. "
     "Values outside that range are rejected. Stored in game-vol.txt and passed on the next launch. "
     "This does not change the launcher volume and does not draw over the game.",
     {"action": dict(S, enum=["get", "set", "clear"]), "rom": S, "db": {"type": "integer"}},
     ["action", "rom"],
     lambda a: text(osctl("gvol", a["action"], a["rom"], *([str(a["db"])] if a["action"] == "set" else [])))),
    ("tsuchi_aspect", "Per-game RetroArch aspect_ratio_index. action=get|set|clear. "
     "mode 0 is 4:3, 1 is 16:9, 5 is 1:1, 22 is the core's own ratio. Other numbers are rejected. "
     "Stored in game-aspect.txt and passed on the next launch. "
     "This does not change integer scaling and does not draw over the game.",
     {"action": dict(S, enum=["get", "set", "clear"]), "rom": S, "mode": {"type": "integer"}},
     ["action", "rom"],
     lambda a: text(osctl("aspect", a["action"], a["rom"], *([str(a["mode"])] if a["action"] == "set" else [])))),
    ("tsuchi_rotate", "Per-game RetroArch video_rotation. action=get|set|clear. "
     "mode 0 is none, 1 is 90 degrees clockwise, 2 is 180, 3 is 270. Other numbers are rejected. "
     "Stored in game-rotate.txt and passed on the next launch. "
     "This does not change aspect ratio and does not draw over the game.",
     {"action": dict(S, enum=["get", "set", "clear"]), "rom": S, "mode": {"type": "integer"}},
     ["action", "rom"],
     lambda a: text(osctl("rotate", a["action"], a["rom"], *([str(a["mode"])] if a["action"] == "set" else [])))),
    ("tsuchi_ahead", "Per-game RetroArch run-ahead. action=get|set|clear. "
     "mode 0 turns run_ahead_enabled off. 1–4 turns it on and sets run_ahead_frames. "
     "5 and above are rejected. This does not enable a second core instance. "
     "Stored in game-ahead.txt and passed on the next launch. This does not draw over the game.",
     {"action": dict(S, enum=["get", "set", "clear"]), "rom": S, "mode": {"type": "integer"}},
     ["action", "rom"],
     lambda a: text(osctl("ahead", a["action"], a["rom"], *([str(a["mode"])] if a["action"] == "set" else [])))),
    ("tsuchi_fdelay", "Per-game RetroArch video_frame_delay in milliseconds. action=get|set|clear. "
     "mode 0 through 8 is stored. 0 is different from no row. 9 and above are rejected. "
     "Stored in game-delay.txt and passed on the next launch. This does not change run-ahead "
     "and does not draw over the game.",
     {"action": dict(S, enum=["get", "set", "clear"]), "rom": S, "mode": {"type": "integer"}},
     ["action", "rom"],
     lambda a: text(osctl("fdelay", a["action"], a["rom"], *([str(a["mode"])] if a["action"] == "set" else [])))),
    ("tsuchi_asave", "Per-game auto save and auto load. action=get|set|clear. "
     "mode 0 is both off, 1 is save on exit only, 2 is load on start only, 3 is both. "
     "Other numbers are rejected. Stored in game-asave.txt and passed on the next launch, "
     "overriding the global toggles for that ROM. A missing row leaves the global settings. "
     "This does not delete saves and does not draw over the game.",
     {"action": dict(S, enum=["get", "set", "clear"]), "rom": S, "mode": {"type": "integer"}},
     ["action", "rom"],
     lambda a: text(osctl("asave", a["action"], a["rom"], *([str(a["mode"])] if a["action"] == "set" else [])))),
    ("tsuchi_crop", "Per-game RetroArch video_crop_overscan. action=get|set|clear. "
     "mode 0 keeps the full frame, 1 crops the overscan edges. Other numbers are rejected. "
     "Stored in game-crop.txt and passed on the next launch. This does not change aspect ratio "
     "and does not draw over the game.",
     {"action": dict(S, enum=["get", "set", "clear"]), "rom": S, "mode": {"type": "integer"}},
     ["action", "rom"],
     lambda a: text(osctl("crop", a["action"], a["rom"], *([str(a["mode"])] if a["action"] == "set" else [])))),
    ("tsuchi_latency", "Per-game RetroArch audio_latency in milliseconds. action=get|set|clear. "
     "mode is 32, 64, 96, or 128. Other numbers are rejected. "
     "Stored in game-latency.txt and passed on the next launch. This does not change volume or mute "
     "and does not draw over the game.",
     {"action": dict(S, enum=["get", "set", "clear"]), "rom": S, "mode": {"type": "integer"}},
     ["action", "rom"],
     lambda a: text(osctl("latency", a["action"], a["rom"], *([str(a["mode"])] if a["action"] == "set" else [])))),
    ("tsuchi_vsync", "Per-game RetroArch video_vsync. action=get|set|clear. "
     "mode 0 is off, 1 is on. Other numbers are rejected. "
     "Stored in game-vsync.txt and passed on the next launch. This does not change overscan or audio latency "
     "and does not draw over the game.",
     {"action": dict(S, enum=["get", "set", "clear"]), "rom": S, "mode": {"type": "integer"}},
     ["action", "rom"],
     lambda a: text(osctl("vsync", a["action"], a["rom"], *([str(a["mode"])] if a["action"] == "set" else [])))),
    ("tsuchi_audsync", "Per-game RetroArch audio_sync. action=get|set|clear. "
     "mode 0 is off, 1 is on. Other numbers are rejected. "
     "Stored in game-audsync.txt and passed on the next launch. This does not change audio latency or vertical sync "
     "and does not draw over the game.",
     {"action": dict(S, enum=["get", "set", "clear"]), "rom": S, "mode": {"type": "integer"}},
     ["action", "rom"],
     lambda a: text(osctl("audsync", a["action"], a["rom"], *([str(a["mode"])] if a["action"] == "set" else [])))),
    ("tsuchi_bfi", "Per-game RetroArch video_black_frame_insertion. action=get|set|clear. "
     "mode 0 is off, 1 inserts a black frame between pictures. Other numbers are rejected. "
     "Stored in game-bfi.txt and passed on the next launch. This does not change vertical sync or audio sync "
     "and does not draw over the game.",
     {"action": dict(S, enum=["get", "set", "clear"]), "rom": S, "mode": {"type": "integer"}},
     ["action", "rom"],
     lambda a: text(osctl("bfi", a["action"], a["rom"], *([str(a["mode"])] if a["action"] == "set" else [])))),
    ("tsuchi_rstep", "Per-game RetroArch rewind_granularity in frames. action=get|set|clear. "
     "mode is 1, 2, 4, 6, or 8. Other numbers are rejected. "
     "Stored in game-rstep.txt and passed on the next launch. This does not turn rewind on or off "
     "and does not draw over the game.",
     {"action": dict(S, enum=["get", "set", "clear"]), "rom": S, "mode": {"type": "integer"}},
     ["action", "rom"],
     lambda a: text(osctl("rstep", a["action"], a["rom"], *([str(a["mode"])] if a["action"] == "set" else [])))),
    ("tsuchi_ffskip", "Per-game RetroArch fastforward_frameskip. action=get|set|clear. "
     "mode 0 keeps every frame, 1 skips frames while fast-forward is held. Other numbers are rejected. "
     "Stored in game-ffskip.txt and passed on the next launch. This does not change the fast-forward cap "
     "and does not draw over the game.",
     {"action": dict(S, enum=["get", "set", "clear"]), "rom": S, "mode": {"type": "integer"}},
     ["action", "rom"],
     lambda a: text(osctl("ffskip", a["action"], a["rom"], *([str(a["mode"])] if a["action"] == "set" else [])))),
    ("tsuchi_hsync", "Per-game RetroArch video_hard_sync. action=get|set|clear. "
     "mode 0 turns it off. 1–3 turns it on and sets video_hard_sync_frames. Other numbers are rejected. "
     "Stored in game-hsync.txt and passed on the next launch. This does not change video_vsync "
     "and does not draw over the game.",
     {"action": dict(S, enum=["get", "set", "clear"]), "rom": S, "mode": {"type": "integer"}},
     ["action", "rom"],
     lambda a: text(osctl("hsync", a["action"], a["rom"], *([str(a["mode"])] if a["action"] == "set" else [])))),
    ("tsuchi_arate", "Per-game RetroArch audio_out_rate in Hz. action=get|set|clear. "
     "mode is 44100 or 48000. Other numbers are rejected. "
     "Stored in game-arate.txt and passed on the next launch. This does not change latency, volume, mute, or audio sync "
     "and does not draw over the game.",
     {"action": dict(S, enum=["get", "set", "clear"]), "rom": S, "mode": {"type": "integer"}},
     ["action", "rom"],
     lambda a: text(osctl("arate", a["action"], a["rom"], *([str(a["mode"])] if a["action"] == "set" else [])))),
    ("tsuchi_chain", "Per-game RetroArch video_max_swapchain_images. action=get|set|clear. "
     "mode 2 is the lower-latency count, 3 is the smoother count. Other numbers are rejected. "
     "Stored in game-chain.txt and passed on the next launch. This does not change vertical sync or hard sync "
     "and does not draw over the game.",
     {"action": dict(S, enum=["get", "set", "clear"]), "rom": S, "mode": {"type": "integer"}},
     ["action", "rom"],
     lambda a: text(osctl("chain", a["action"], a["rom"], *([str(a["mode"])] if a["action"] == "set" else [])))),
    ("tsuchi_sindex", "Per-game RetroArch savestate_auto_index. action=get|set|clear. "
     "mode 0 stays on the current save slot, 1 advances after each save. Other numbers are rejected. "
     "Stored in game-sindex.txt and passed on the next launch. This does not change auto save or auto load, "
     "does not delete saves, and does not draw over the game.",
     {"action": dict(S, enum=["get", "set", "clear"]), "rom": S, "mode": {"type": "integer"}},
     ["action", "rom"],
     lambda a: text(osctl("sindex", a["action"], a["rom"], *([str(a["mode"])] if a["action"] == "set" else [])))),
    ("tsuchi_skew", "Per-game RetroArch audio_max_timing_skew. action=get|set|clear. "
     "mode is hundredths: 0 is 0.00, 2 is 0.02, 5 is 0.05, 10 is 0.10. Other numbers are rejected. "
     "Stored in game-skew.txt and passed on the next launch. This does not change latency, sample rate, or audio sync "
     "and does not draw over the game.",
     {"action": dict(S, enum=["get", "set", "clear"]), "rom": S, "mode": {"type": "integer"}},
     ["action", "rom"],
     lambda a: text(osctl("skew", a["action"], a["rom"], *([str(a["mode"])] if a["action"] == "set" else [])))),
    ("tsuchi_sram", "Per-game RetroArch autosave_interval for SRAM, in seconds. action=get|set|clear. "
     "mode is 0, 10, 30, 60, or 300. 0 is stored and disables the timer. Other numbers are rejected. "
     "Stored in game-sram.txt and passed on the next launch. This does not change savestate auto save, "
     "auto load, or slot advance, does not delete saves, and does not draw over the game.",
     {"action": dict(S, enum=["get", "set", "clear"]), "rom": S, "mode": {"type": "integer"}},
     ["action", "rom"],
     lambda a: text(osctl("sram", a["action"], a["rom"], *([str(a["mode"])] if a["action"] == "set" else [])))),
    ("tsuchi_vswap", "Per-game RetroArch video_swap_interval. action=get|set|clear. "
     "mode is 1, 2, 3, or 4. 1 swaps every refresh. Other numbers are rejected. "
     "Stored in game-vswap.txt and passed on the next launch. This does not change vertical sync, "
     "hard sync, or the swapchain image count, and does not draw over the game.",
     {"action": dict(S, enum=["get", "set", "clear"]), "rom": S, "mode": {"type": "integer"}},
     ["action", "rom"],
     lambda a: text(osctl("vswap", a["action"], a["rom"], *([str(a["mode"])] if a["action"] == "set" else [])))),
    ("tsuchi_ipoll", "Per-game RetroArch input_poll_type_behavior. action=get|set|clear. "
     "mode 0 is early, 1 is normal, 2 is late. Other numbers are rejected. "
     "Stored in game-ipoll.txt and passed on the next launch. This does not change frame delay, "
     "run-ahead, or hard sync, and does not draw over the game.",
     {"action": dict(S, enum=["get", "set", "clear"]), "rom": S, "mode": {"type": "integer"}},
     ["action", "rom"],
     lambda a: text(osctl("ipoll", a["action"], a["rom"], *([str(a["mode"])] if a["action"] == "set" else [])))),
    ("tsuchi_rbuf", "Per-game RetroArch rewind_buffer_size in megabytes. action=get|set|clear. "
     "mode is 10, 20, 50, or 100. Other numbers are rejected. "
     "Stored in game-rbuf.txt and passed on the next launch. This does not turn rewind on or off, "
     "does not change the rewind step, and does not draw over the game.",
     {"action": dict(S, enum=["get", "set", "clear"]), "rom": S, "mode": {"type": "integer"}},
     ["action", "rom"],
     lambda a: text(osctl("rbuf", a["action"], a["rom"], *([str(a["mode"])] if a["action"] == "set" else [])))),
    ("tsuchi_resamp", "Per-game RetroArch audio_resampler. action=get|set|clear. "
     "mode 0 is sinc, 1 is nearest. Other numbers are rejected. "
     "Stored in game-resamp.txt and passed on the next launch. This does not change latency, "
     "sample rate, audio sync, volume, or mute, and does not draw over the game.",
     {"action": dict(S, enum=["get", "set", "clear"]), "rom": S, "mode": {"type": "integer"}},
     ["action", "rom"],
     lambda a: text(osctl("resamp", a["action"], a["rom"], *([str(a["mode"])] if a["action"] == "set" else [])))),
    ("tsuchi_mlat", "Per-game RetroArch video_max_frame_latency. action=get|set|clear. "
     "mode is 1, 2, or 3. 1 is the shortest queue. Other numbers are rejected. "
     "Stored in game-mlat.txt and passed on the next launch. This does not change vertical sync, "
     "hard sync, swap interval, swapchain image count, or frame delay, and does not draw over the game.",
     {"action": dict(S, enum=["get", "set", "clear"]), "rom": S, "mode": {"type": "integer"}},
     ["action", "rom"],
     lambda a: text(osctl("mlat", a["action"], a["rom"], *([str(a["mode"])] if a["action"] == "set" else [])))),
    ("tsuchi_tper", "Per-game RetroArch input_turbo_period in frames. action=get|set|clear. "
     "mode is 2, 4, 6, 8, or 10. Other numbers are rejected. "
     "Stored in game-tper.txt and passed on the next launch. This does not change turbo mode, "
     "does not bind a turbo button, and does not draw over the game.",
     {"action": dict(S, enum=["get", "set", "clear"]), "rom": S, "mode": {"type": "integer"}},
     ["action", "rom"],
     lambda a: text(osctl("tper", a["action"], a["rom"], *([str(a["mode"])] if a["action"] == "set" else [])))),
    ("tsuchi_rctl", "Per-game RetroArch audio_rate_control. action=get|set|clear. "
     "mode 0 is off, 1 is on. Other numbers are rejected. "
     "Stored in game-rctl.txt and passed on the next launch. This does not change audio sync, "
     "latency, sample rate, resampler, timing skew, volume, or mute, and does not draw over the game.",
     {"action": dict(S, enum=["get", "set", "clear"]), "rom": S, "mode": {"type": "integer"}},
     ["action", "rom"],
     lambda a: text(osctl("rctl", a["action"], a["rom"], *([str(a["mode"])] if a["action"] == "set" else [])))),
    ("tsuchi_fdauto", "Per-game RetroArch video_frame_delay_auto. action=get|set|clear. "
     "mode 0 is off, 1 is on. Other numbers are rejected. "
     "Stored in game-fdauto.txt and passed on the next launch. This does not change the manual frame delay, "
     "max frame latency, run-ahead, or hard sync, and does not draw over the game.",
     {"action": dict(S, enum=["get", "set", "clear"]), "rom": S, "mode": {"type": "integer"}},
     ["action", "rom"],
     lambda a: text(osctl("fdauto", a["action"], a["rom"], *([str(a["mode"])] if a["action"] == "set" else [])))),
    ("tsuchi_tmode", "Per-game RetroArch input_turbo_mode. action=get|set|clear. "
     "mode 0 is classic hold, 1 is single button, 2 is toggle. Other numbers are rejected. "
     "Stored in game-tmode.txt and passed on the next launch. This does not change the turbo period, "
     "does not bind a turbo button, and does not draw over the game.",
     {"action": dict(S, enum=["get", "set", "clear"]), "rom": S, "mode": {"type": "integer"}},
     ["action", "rom"],
     lambda a: text(osctl("tmode", a["action"], a["rom"], *([str(a["mode"])] if a["action"] == "set" else [])))),
    ("tsuchi_zones", "List the 22 time zones in settings order. Each line is index, id, Chinese label, "
     "and 1 if that zone is current. Does not change the time zone.",
     {}, [], lambda a: text(osctl("zones"))),
    ("tsuchi_hide", "Hide or show one ROM in the game list. action=list|add|remove. "
     "Paths live in hidden.txt. The folder browser can still open a hidden ROM. list takes no rom.",
     {"action": dict(S, enum=["list", "add", "remove"]), "rom": S},
     ["action"],
     lambda a: text(osctl("hide", a["action"], *([a["rom"]] if a["action"] != "list" else [])))),
    ("tsuchi_save_slots", "List RetroArch save slots for one ROM path. Each line is slot, bytes, and 1 if a thumbnail exists. "
     "Slot 0 is .state, slot 10 is the auto save. Does not download or delete a save.",
     {"rom": S}, ["rom"],      lambda a: text(osctl("saves", a["rom"]))),
    ("tsuchi_dupes", "List ROM files whose folded titles match (case, parenthetical tags, pinyin). "
     "Each line is key<TAB>path. Does not delete a file.",
     {}, [], lambda a: text(osctl("dupes") or "(none)")),
    ("tsuchi_missing", "List .m3u, .cue, and .gdi entries whose file is not in the same folder. "
     "Each line is playlist<TAB>name. Does not delete a file.",
     {}, [], lambda a: text(osctl("missing") or "(none)")),
    ("tsuchi_bios", "Report BIOS files the game-options page warns about. "
     "Each row is a system id with status ok or missing. NDS lists each missing file. "
     "Does not download a BIOS and does not block launch.",
     {}, [], lambda a: text(osctl("bios") or "(none)")),
    ("tsuchi_sidecar", "List ROMs that have no Imgs/<stem>.png beside them. "
     "Does not open covers.pack, so a packed cover can still exist. Does not download art.",
     {}, [], lambda a: text(osctl("sidecar") or "(none)")),
    ("tsuchi_added", "List ROM files by mtime, newest first. Each line is seconds<TAB>path. "
     "This is when the file was written, not when it was played. Does not delete a file.",
     {}, [], lambda a: text(osctl("added") or "(none)")),
    ("tsuchi_overrides", "List per-game core overrides from game-cores.txt. Each line is core<TAB>rom. "
     "A core must be a plain name. A path containing .. is dropped. Does not start a game.",
     {}, [], lambda a: text(osctl("overrides") or "(none)")),
    ("tsuchi_patches", "List ROMs that have a same-name .ips or .bps beside them. "
     "Each line is ips or bps, then the ROM path. The patch is not read and not applied.",
     {}, [], lambda a: text(osctl("patches") or "(none)")),
    ("tsuchi_cheats", "List ROMs that have a same-name .cht beside them. "
     "The cheat file is not read and cheats are not enabled.",
     {}, [], lambda a: text(osctl("cheats") or "(none)")),
    ("tsuchi_tracks", "List every name inside one .m3u, .cue, or .gdi. Each line is 1 or 0, then the name. "
     "1 means a non-empty file is in the same folder. A path containing .. is rejected. Does not delete a file.",
     {"path": S}, ["path"], lambda a: text(osctl("tracks", a["path"]) or "(none)")),
    ("tsuchi_shot_list", "List saved screenshots, newest first. Each line is seconds<TAB>name. "
     "png, jpg, and bmp in the launcher screenshot folder. Does not return image bytes.",
     {}, [], lambda a: text(osctl("shots") or "(none)")),
    ("tsuchi_counts", "Count ROM files in each system folder, two levels deep. "
     "Each line is name<TAB>count. The same folder name on two cards is added together. "
     "Does not start a game.",
     {}, [], lambda a: text(osctl("counts") or "(none)")),
    ("tsuchi_geometry", "Letterbox rectangle for a framebuffer size. Defaults to 1280x720, the HDMI mode. "
     "Returns draw_w, draw_h, ox, oy. Does not switch the HDMI output.",
     {"w": {"type": "integer"}, "h": {"type": "integer"}}, [],
     lambda a: text(osctl("geometry", str(a.get("w", 1280)), str(a.get("h", 720))))),
    ("tsuchi_fav", "List favourite ROM paths, one per line, from fav.txt. "
     "Does not add or remove a favourite. The launcher rewrites this file when a star changes.",
     {}, [], lambda a: text(osctl("fav") or "(none)")),
    ("tsuchi_themes", "List themes in launcher order: index, id, name, English name, accent. "
     "Does not change the current theme. The index is what settings set theme uses.",
     {}, [], lambda a: text(osctl("themes"))),
    ("tsuchi_activity", "Play time from playtime.txt, longest session first. "
     "Each line is seconds<TAB>launches<TAB>rom. Does not start a game or change the file.",
     {}, [], lambda a: text(osctl("activity"))),
    ("tsuchi_find_games", "List ROMs on the cards whose path contains the text (empty = all), "
     "including two subfolders under each system. Skips APPS, Imgs, media, and saves. "
     "Lines are system<TAB>path.", {"text": S}, [],
     lambda a: text(osctl("games", a.get("text", "")) or "(no match)")),
    ("tsuchi_launch_game", "Start the first game whose title matches the text.", {"text": S}, ["text"],
     lambda a: text(osctl("ui", "launch", a["text"]))),
    ("tsuchi_game", "In-game quick actions over RetroArch's command port: "
     "status|save|load|shot|menu|pause|fast|reset|exit. Works while a game runs; "
     "exit saves first. The device hotkey is MENU+SELECT.",
     {"action": dict(S, enum=["status", "save", "load", "shot", "menu",
                              "pause", "fast", "reset", "exit"])}, ["action"],
     lambda a: text(osctl("game", a["action"]))),
    ("tsuchi_saves", "LAN save sharing: status|on|off starts/stops an HTTP server "
     "on port 8787 for save states/battery saves. peer sets another handheld, pc "
     "sets the computer receiver (host[:port]); send uploads one file. No auth: trusted LAN.",
     {"action": dict(S, enum=["status", "on", "off", "peer", "pc", "send"]),
      "port": {"type": "integer"}, "peer": S, "host": S, "file": S},
     ["action"], saves),
    ("tsuchi_open_app", "Run an app from the launcher's apps page by name.", {"name": S}, ["name"],
     lambda a: text(osctl("ui", "open", a["name"]))),
    ("tsuchi_apps", "List discovered app folders (name<TAB>launch script).", {}, [],
     lambda a: text(osctl("apps") or "(none)")),
    ("tsuchi_cores", "List libretro cores installed on the system card.", {}, [],
     lambda a: text(osctl("cores") or "(none)")),
    ("tsuchi_wifi", "Wi-Fi: action=status, or action=connect with ssid and password.",
     {"action": dict(S, enum=["status", "connect"]), "ssid": S, "password": S}, ["action"],
     lambda a: text(osctl("wifi", "status") if a["action"] == "status" else
                    osctl("wifi", "connect", a.get("ssid", ""), *( [a["password"]] if a.get("password") else []),
                          timeout=60))),
    ("tsuchi_settings", "Read or change device settings. action=get (all, or one key) or action=set "
     "with key/value. Keys: theme volume brightness(0-100) lang sort contrast motion cpu sleep_after "
     "screen_off ab_swap xy_swap rumble hdmi led color_temp power_short hour12 low_bat ui_sound show_file confirm_launch "
     "and the rest of system.conf. hour12 is 0 for 24-hour and 1 for 12-hour on the launcher clock. "
     "low_bat is the launcher status-bar tint percent, 0 off, default 15. It does not draw over a game. "
     "ui_sound is 1 for launcher clicks and 0 for quiet. It does not change game audio. "
     "show_file is 1 to list the file stem and 0 to keep the cleaned title. "
     "confirm_launch is 1 to ask before a UI launch and 0 to start immediately. osctl launch still starts at once. "
     "Returns JSON.",
     {"action": dict(S, enum=["get", "set"]), "key": S, "value": {"type": ["string", "integer"]}},
     ["action"], settings),
    ("tsuchi_collections", "Named game collections. action=list, add (name), toggle (name+rom), "
     "remove (name+rom). Use tsuchi_find_games to get the exact ROM path.", 
     {"action": dict(S, enum=["list", "add", "toggle", "remove"]), "name": S, "rom": S},
     ["action"], collections),
    ("tsuchi_power", "Power state and control: action=status|sleep|wake. The default sleep is standby: "
     "screen and game off, Wi-Fi and SSH stay up, so you keep control. wake returns when awake.",
     {"action": dict(S, enum=["status", "sleep", "wake"])}, ["action"], power),
    ("tsuchi_task", "Maintenance tasks that do not delete ROMs or saves. action=list, or action=run "
     "with id check, clear-scan, clear-catalog, space, clear-history, backup, restore, or rescan. space only reports free space and cache sizes. clear-history deletes the recent list and play time, not saves, and the on-device screen asks first. backup writes settings to the games card and does not include saves. restore writes back the newest Backup tar.gz and asks first on the device. rescan only deletes the scan cache; "
     "restart the launcher (tsuchi_frontend) to rebuild the library. The same list is Apps → 维护. The LAN page refuses backup.",
     {"action": dict(S, enum=["list", "run"]), "id": S},
     ["action"], lambda a: text(osctl("task", "list") if a["action"] == "list"
                                else osctl("task", "run", a.get("id", "")))),
    ("tsuchi_web", "LAN status page on port 8765 (no password; trusted network only). "
     "action=status|on|off. The page reads launcher state, recent history and collection "
     "names, and can run check, clear-scan, clear-catalog, or space. It cannot reboot or delete saves.",
     {"action": dict(S, enum=["status", "on", "off"]), "port": {"type": "integer"}},
     ["action"], lambda a: text(osctl("web", a["action"], *([str(a["port"])] if a.get("port") and a["action"]=="on" else [])))),
    ("tsuchi_frontend", "Restart, stop or start the launcher process (use restart when it is frozen).",
     {"action": dict(S, enum=["restart", "stop", "start"])}, ["action"],
     lambda a: text(osctl("frontend", a["action"]))),
    ("tsuchi_backup", "Back up launcher settings, favourites, history, play time and SSH keys to the "
     "games card (Backup/*.tar.gz). Set saves=true to include /mnt/sdcard/Saves. Do this before risky "
     "changes; returns the file path as JSON.",
     {"saves": {"type": "boolean"}}, [],
     lambda a: text(osctl("backup", *(["--saves"] if a.get("saves") else []), timeout=180))),
    ("tsuchi_push", "Copy a local file (game, BIOS, asset, .bosupd) to the handheld over the configured "
     "transport. Use a remote path on /mnt/sdcard or /data; a trailing slash means directory.",
     {"local": S, "remote": S}, ["local", "remote"], None),
    ("tsuchi_update", "Install a .bosupd system update onto the games card. source is an http(s) URL or a "
     "path already on the device. reboot=true applies it immediately (A/B update).",
     {"source": S, "reboot": {"type": "boolean"}}, ["source"], None),
    ("tsuchi_shell", "Run a shell command on the device as root and return its output. Prefer the "
     "specific tools; follow the rules in `tsuchi_guide` (no fsck/mkfs/dd on cards, no rm -rf /mnt).",
     {"command": S}, ["command"], None),
]


def push(a):
    remote = a["remote"]
    if remote.endswith("/"):
        remote = posixpath.join(remote, os.path.basename(a["local"].rstrip("/")))
    parent = posixpath.dirname(remote)
    if parent:
        transport().run("mkdir -p " + shlex.quote(parent), 20)
    transport().push(a["local"], remote)
    return text("pushed %s -> %s" % (a["local"], remote))


def update(a):
    args = ["update", a["source"]]
    if a.get("reboot"):
        args.append("--reboot")
    return text(osctl(*args, timeout=300))


def shell(a):
    rc, out, err = transport().run(a["command"], 120)
    return text("%s%s\n[exit %d]" % (out, err, rc))


HANDLERS = {n: (h if h else shell) for n, _, _, _, h in TOOLS}
HANDLERS["tsuchi_push"] = push
HANDLERS["tsuchi_update"] = update


def reply(rid, result=None, error=None):
    msg = {"jsonrpc": "2.0", "id": rid}
    if error is not None:
        msg["error"] = {"code": -32000, "message": str(error)}
    else:
        msg["result"] = result
    sys.stdout.write(json.dumps(msg, ensure_ascii=False) + "\n")
    sys.stdout.flush()


def main():
    for line in sys.stdin:
        line = line.strip()
        if not line:
            continue
        try:
            msg = json.loads(line)
        except Exception:
            continue
        method = msg.get("method")
        rid = msg.get("id")
        if method == "initialize":
            reply(rid, {"protocolVersion": "2024-11-05",
                        "capabilities": {"tools": {}},
                        "serverInfo": {"name": "tsuchi", "version": "2.1"},
                        "instructions": "Start with tsuchi_ai (capability manifest) and tsuchi_guide "
                                        "(operating manual), then tsuchi_doctor. The whole handheld is "
                                        "open: launcher, settings, collections, games, Wi-Fi/Bluetooth, "
                                        "power and a root shell. Follow the safety rules in the guide."})
        elif method in ("notifications/initialized", "notifications/cancelled"):
            continue
        elif method == "ping":
            reply(rid, {})
        elif method == "tools/list":
            reply(rid, {"tools": [{"name": n, "description": d,
                                   "inputSchema": {"type": "object", "properties": p, "required": r}}
                                  for n, d, p, r, _ in TOOLS]})
        elif method == "tools/call":
            name = msg["params"]["name"]
            try:
                if name not in HANDLERS:
                    raise DeviceError("unknown tool: " + name)
                reply(rid, HANDLERS[name](msg["params"].get("arguments") or {}))
            except Exception as exc:
                # Tool failures are results the model should read, not protocol errors.
                reply(rid, {"content": [{"type": "text", "text": "error: %s" % exc}], "isError": True})
        elif rid is not None:
            reply(rid, error="unsupported method: %s" % method)


if __name__ == "__main__":
    main()
