#!/usr/bin/env python3
"""Generates packaging/uni2-modsprites-addon.png (original pixel-grid icon).

The artwork is original to this repository (a 16x16 indexed sprite canvas with
a paint brush and colour swatches); it contains no game assets.
"""
import struct
import sys
import zlib
from pathlib import Path

SIZE = 256
GRID = 16
CELL = SIZE // GRID


def rgba(r, g, b, a=255):
    return (r, g, b, a)


def build_pixels():
    pixels = [[rgba(0, 0, 0, 0) for _ in range(SIZE)] for _ in range(SIZE)]

    def rect(x0, y0, x1, y1, color):
        for y in range(max(0, y0), min(SIZE, y1)):
            row = pixels[y]
            for x in range(max(0, x0), min(SIZE, x1)):
                row[x] = color

    # Rounded dark canvas background.
    rect(16, 16, 240, 240, rgba(0, 0, 0, 0))
    rect(20, 20, 236, 236, rgba(22, 24, 38))
    rect(28, 28, 228, 228, rgba(30, 34, 54))
    for y in range(SIZE):
        for x in range(SIZE):
            cx = min(max(x, 20), 235)
            cy = min(max(y, 20), 235)
            if (x - cx) ** 2 + (y - cy) ** 2 > 34 ** 2:
                pixels[y][x] = rgba(0, 0, 0, 0)
            elif (x - cx) ** 2 + (y - cy) ** 2 > 27 ** 2:
                pixels[y][x] = rgba(12, 13, 22)

    # Checkerboard transparency field inside the icon.
    origin_x, origin_y = 52, 52
    for gy in range(10):
        for gx in range(10):
            light = (gx + gy) % 2 == 0
            col = rgba(74, 82, 112) if light else rgba(52, 59, 86)
            rect(origin_x + gx * 15, origin_y + gy * 15,
                 origin_x + (gx + 1) * 15, origin_y + (gy + 1) * 15, col)

    # Stylised pixel sprite: red hat, pale face, blue body (original design).
    hat = rgba(224, 54, 66)
    hat_dark = rgba(160, 28, 44)
    trim = rgba(246, 246, 250)
    skin = rgba(247, 208, 176)
    eye = rgba(28, 30, 46)
    body = rgba(58, 138, 214)
    body_dark = rgba(32, 86, 156)

    for gy, row in enumerate([
        "....RRRR....",
        "...RRRRRR...",
        "..RRRRRRRR..",
        ".RWWWWWWWWR.",
        "..SSSSSSSS..",
        "..SESSSSES..",
        "..SSSSSSSS..",
        "...SSSSSS...",
        "..BBBBBBBB..",
        ".BBBBBBBBBB.",
        ".BBDBBBBDDB.",
    ]):
        for gx, ch in enumerate(row):
            col = {
                'R': hat, 'D': hat_dark, 'W': trim, 'S': skin, 'E': eye,
                'B': body,
            }.get(ch)
            if col:
                rect(origin_x + gx * 12 + 2, origin_y + gy * 12 + 4,
                     origin_x + (gx + 1) * 12 + 2, origin_y + (gy + 1) * 12 + 4, col)

    # Paint brush in the lower right: handle, ferrule, bristles, paint dab.
    for i in range(46):
        x0 = 154 + i
        y0 = 196 - i
        rect(x0, y0, x0 + 9, y0 + 9, rgba(226, 176, 96))
    rect(148, 196, 170, 212, rgba(180, 190, 210))
    for i in range(18):
        x0 = 196 + i
        y0 = 136 - i
        rect(x0, y0, x0 + 13, y0 + 13, rgba(70, 196, 132))
    rect(206, 174, 234, 202, rgba(70, 196, 132))
    rect(214, 156, 236, 172, rgba(102, 224, 156))
    return pixels


def encode_png(pixels):
    raw = bytearray()
    for row in pixels:
        raw.append(0)
        for r, g, b, a in row:
            raw.extend((r, g, b, a))

    def chunk(tag, data):
        return (struct.pack('>I', len(data)) + tag + data +
                struct.pack('>I', zlib.crc32(tag + data) & 0xffffffff))

    ihdr = struct.pack('>IIBBBBB', SIZE, SIZE, 8, 6, 0, 0, 0)
    return (b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', ihdr) +
            chunk(b'IDAT', zlib.compress(bytes(raw), 9)) + chunk(b'IEND', b''))


def main():
    out = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).with_name('uni2-modsprites-addon.png')
    out.write_bytes(encode_png(build_pixels()))
    print(f'wrote {out} ({out.stat().st_size} bytes)')


if __name__ == '__main__':
    main()
