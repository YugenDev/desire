#!/usr/bin/env python3
"""Recompresses PNGs at zlib level 9, keeping their pixels: tools/doc_images.c writes them uncompressed.

    python3 tools/png_squeeze.py docs/img/desire/[a-z]*.png docs/img/page.png docs/img/hud.png
"""
import struct
import sys
import zlib


def squeeze(path):
    data = open(path, "rb").read()
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        sys.exit(f"{path}: not a PNG")
    i, chunks = 8, []
    while i < len(data):
        n = struct.unpack(">I", data[i:i + 4])[0]
        chunks.append((data[i + 4:i + 8], data[i + 8:i + 8 + n]))
        i += 12 + n
    head = [d for t, d in chunks if t == b"IHDR"][0]
    pixels = zlib.decompress(b"".join(d for t, d in chunks if t == b"IDAT"))

    def chunk(t, d):
        return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xFFFFFFFF)

    out = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", head) + chunk(b"IDAT", zlib.compress(pixels, 9)) + chunk(b"IEND", b"")
    open(path, "wb").write(out)


for p in sys.argv[1:]:
    squeeze(p)
