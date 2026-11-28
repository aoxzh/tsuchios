"""Create empty ROM files at the paths recorded in games.bin (the cover cache),
re-rooted under a directory that will be bind-mounted at /mnt/sdcard."""
import os
import struct
import sys

src, root = sys.argv[1], sys.argv[2]
buf = open(src, "rb").read()
assert buf[:8] == b"EMBR1\0\0\0", "not a games.bin"
ns, ng = struct.unpack_from("<II", buf, 12)
made = 0
for i in range(ng):
    off = 24 + ns * 244 + i * 412 + 156
    rom = buf[off:off + 256].split(b"\0", 1)[0].decode("utf-8", "replace")
    if "/Roms/" not in rom:
        continue
    rel = rom[rom.index("/Roms/") + 1:]
    p = os.path.join(root, rel)
    os.makedirs(os.path.dirname(p), exist_ok=True)
    if not os.path.exists(p):
        open(p, "wb").close()
        made += 1
print("fake roms: %d created (of %d cached)" % (made, ng))
