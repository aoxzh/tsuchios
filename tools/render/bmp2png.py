"""24/32-bit BMP -> PNG with the standard library only."""
import struct
import sys
import zlib

data = open(sys.argv[1], "rb").read()
off = struct.unpack_from("<I", data, 10)[0]
w, h = struct.unpack_from("<ii", data, 18)
bpp = struct.unpack_from("<H", data, 28)[0]
step = bpp // 8
stride = ((w * bpp + 31) // 32) * 4
rows = []
for y in range(abs(h)):
    sy = abs(h) - 1 - y if h > 0 else y
    r = data[off + sy * stride: off + sy * stride + w * step]
    rgb = bytearray(w * 3)
    rgb[0::3], rgb[1::3], rgb[2::3] = r[2::step], r[1::step], r[0::step]
    rows.append(b"\0" + bytes(rgb))


def chunk(t, d):
    return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xFFFFFFFF)


open(sys.argv[2], "wb").write(
    b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, abs(h), 8, 2, 0, 0, 0))
    + chunk(b"IDAT", zlib.compress(b"".join(rows), 6)) + chunk(b"IEND", b""))
