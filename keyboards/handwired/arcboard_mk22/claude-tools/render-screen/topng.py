#!/usr/bin/env python3
# Copyright 2026 Chris Trotter (@christrotter)
# SPDX-License-Identifier: GPL-2.0-or-later
"""turns a scene file's 240 x 280 rgb565 screens into one png, side by side at 2x. no pil: zlib only.
usage: topng.py <dir> <out.png>"""
import pathlib, struct, sys, zlib

W, H, SCALE, GAP = 240, 280, 2, 16
d = pathlib.Path(sys.argv[1])
scenes = sorted(d.glob("*.rgb565"))
frames = []
for p in scenes:
    raw = p.read_bytes()
    px = []
    for i in range(0, len(raw), 2):
        v = (raw[i] << 8) | raw[i + 1]  # the surface keeps the panel's big-endian order
        r, g, b = (v >> 11) & 0x1F, (v >> 5) & 0x3F, v & 0x1F
        px.append((r * 255 // 31, g * 255 // 63, b * 255 // 31))
    frames.append(px)
tw = len(frames) * (W * SCALE + GAP) - GAP
th = H * SCALE
rows = []
for y in range(th):
    row = bytearray([0])
    for n, px in enumerate(frames):
        for x in range(W * SCALE):
            row += bytes(px[(y // SCALE) * W + x // SCALE])
        if n + 1 < len(frames):
            row += bytes((60, 60, 60)) * GAP
    rows.append(bytes(row))
def chunk(t, data):
    return struct.pack(">I", len(data)) + t + data + struct.pack(">I", zlib.crc32(t + data))
png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", tw, th, 8, 2, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(b"".join(rows), 9)) + chunk(b"IEND", b"")
pathlib.Path(sys.argv[2]).write_bytes(png)
print(sys.argv[2], ", ".join(p.stem for p in scenes))
