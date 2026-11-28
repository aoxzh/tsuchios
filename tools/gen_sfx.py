#!/usr/bin/env python3
"""Generate tiny UI sound effects as mono 44.1 kHz WAV.

Kept deliberately gentle: the H700 speaker is tiny, and the launcher plays
these at whatever the system volume is. A 10 ms fade-out avoids the click that
comes from truncating a tone mid-cycle.
"""
import math
import os
import struct
import wave

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "assets", "sfx")
SR = 44100


def tone(name, freq, dur, vol=0.10, decay=30.0, sweep=0.0, fade=0.012):
    os.makedirs(OUT, exist_ok=True)
    n = int(SR * dur)
    fn = max(1, int(SR * fade))
    frames = bytearray()
    for i in range(n):
        t = i / SR
        f = freq + sweep * t
        env = math.exp(-decay * t) * min(1.0, t * 300.0)
        if i > n - fn:
            env *= (n - i) / fn
        v = int(32767 * vol * env * math.sin(2 * math.pi * f * t))
        if v > 32767:
            v = 32767
        if v < -32768:
            v = -32768
        frames += struct.pack("<h", v)
    path = os.path.join(OUT, name + ".wav")
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(SR)
        w.writeframes(bytes(frames))
    peak = max(abs(struct.unpack("<h", frames[i:i + 2])[0])
               for i in range(0, len(frames), 2))
    print("wrote %-8s %5.3fs peak %5d (%.1f dBFS)"
          % (name + ".wav", dur, peak, 20 * math.log10(max(peak, 1) / 32768.0)))


def main():
    tone("nav", 880, 0.055, 0.10, 46.0, 180.0)
    tone("confirm", 660, 0.11, 0.13, 24.0, 420.0)
    tone("back", 520, 0.08, 0.11, 34.0, -180.0)
    tone("error", 180, 0.16, 0.12, 18.0, 0.0)


if __name__ == "__main__":
    main()
