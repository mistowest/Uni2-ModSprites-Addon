#!/usr/bin/env python3
"""Generates the repository's synthetic (non-game) test fixtures.

Everything produced here is invented test data: a tiny BMP Cutter3 (.cg)
container with three 8bpp sprites, a two-row stock palette, a minimal
PAniDataFile (.pat), and a minimal Hantei6DataFile (.ha6). The files mirror
the structures documented in docs/FORMAT_SUPPORT.md and are regenerated with:

    python3 tests/fixtures/make_fixtures.py tests/fixtures/synthetic
"""
import os
import struct
import sys

CG_TABLE_OFFSET = 0x2014
CG_INDICES_OFFSET = 0x2044
CG_INDEX_COUNT = 3000
CG_DATA_START = CG_TABLE_OFFSET + 48 + CG_INDEX_COUNT * 4 + 4


def u32(v):
    return struct.pack('<I', v & 0xffffffff)


def u16(v):
    return struct.pack('<H', v & 0xffff)


def put_u32(buf, at, value):
    buf[at:at + 4] = u32(value)


def palette_row(seed=0):
    row = bytearray(1024)
    for i in range(256):
        if i == 0:
            r = g = b = 0
        else:
            r = (i * 37 + 11 + seed) % 256
            g = (i * 73 + 29 + seed) % 256
            b = (i * 109 + 47 + seed) % 256
            # Guarantee index 1..255 colours are unique per row and never
            # collide with index 0, so exact RGBA import can be tested.
            r = i
            g = (i * 3 + seed) % 256
            b = (i * 7 + seed) % 256
        row[i * 4:i * 4 + 4] = bytes((r, g, b, 255))
    row[0:4] = b'\x00\x00\x00\x00'
    return bytes(row)


def build_stock_palette():
    out = bytearray(16 + 2 * 1024)
    out[0] = 0xff
    out[1] = 0xff
    put_u32(out, 4, 1)
    put_u32(out, 12, 2)
    out[16:16 + 1024] = palette_row(0)
    row1 = bytearray(palette_row(0))
    for i in range(len(row1)):
        row1[i] ^= 0x5a
    out[16 + 1024:16 + 2048] = row1
    return bytes(out)


def build_cg(images, embedded_palette=None):
    """images: list of dicts {name, width, height, pixels(length w*h)}."""
    n = len(images)
    total = CG_DATA_START + n * 24 + sum(72 + len(im['pixels']) for im in images)
    out = bytearray(total)
    out[0:11] = b'BMP Cutter3'
    out[0x10:0x14] = u32(1)
    if embedded_palette:
        out[0x14:0x14 + len(embedded_palette)] = embedded_palette
    put_u32(out, CG_TABLE_OFFSET + 0, n)
    put_u32(out, CG_TABLE_OFFSET + 4, 0)
    put_u32(out, CG_TABLE_OFFSET + 8, n)
    put_u32(out, CG_TABLE_OFFSET + 12, n)
    put_u32(out, CG_INDICES_OFFSET + CG_INDEX_COUNT * 4, CG_DATA_START)
    align_at = CG_DATA_START
    cursor = CG_DATA_START + n * 24
    for i, im in enumerate(images):
        w, h = im['width'], im['height']
        pixels = im['pixels']
        assert len(pixels) == w * h, (im['name'], len(pixels), w * h)
        put_u32(out, CG_INDICES_OFFSET + i * 4, cursor)
        # Alignment record (24 bytes): rect, source x/y/image, copyFlag.
        put_u32(out, align_at + 0, 0)
        put_u32(out, align_at + 4, 0)
        put_u32(out, align_at + 8, w)
        put_u32(out, align_at + 12, h)
        out[align_at + 16:align_at + 24] = struct.pack('<hhhh', 0, 0, 0, 0)
        align_at += 24
        name = im['name'].encode('ascii')[:31]
        out[cursor:cursor + len(name)] = name
        v = cursor + 32
        put_u32(out, v + 0, 0)        # typeId 0 editable 8bpp
        put_u32(out, v + 4, 224)      # canvas width
        put_u32(out, v + 8, 384)      # canvas height
        put_u32(out, v + 12, 8)       # bpp
        put_u32(out, v + 16, 0)       # bounds x1
        put_u32(out, v + 20, 0)       # bounds y1
        put_u32(out, v + 24, w - 1)   # bounds x2
        put_u32(out, v + 28, h - 1)   # bounds y2
        put_u32(out, v + 32, i)       # alignStart
        put_u32(out, v + 36, 1)       # alignLength
        cursor += 72
        out[cursor:cursor + len(pixels)] = pixels
        cursor += len(pixels)
    assert cursor == total
    return bytes(out)


def build_pat():
    out = bytearray(0x20)
    out[0:12] = b'PAniDataFile'

    def tag(t):
        out.extend(t.encode('ascii'))

    tag('P_ST')
    out.extend(u32(0))
    tag('PANA')
    out.append(3)
    out.extend(b'fx1')
    tag('PRST')
    out.extend(u32(1))
    tag('P_ED')

    tag('PPST')
    out.extend(u32(7))
    tag('PPNA')
    out.append(4)
    out.extend(b'part')
    tag('PPUV')
    out.extend(u32(1) + u32(2) + u32(3) + u32(4))
    tag('PPSS')
    out.extend(u32(8) + u32(9))
    tag('PPTP')
    out.extend(u32(0))
    tag('PPED')

    tag('PGST')
    out.extend(u32(0))
    tag('PGNM')
    name = bytearray(32)
    name[0:6] = b'fx.dds'
    out.extend(name)
    tag('PGT2')
    out.extend(u32(144))
    out.extend(u32(4) + u32(4))
    out.extend(b'DXT5')
    out.extend(bytes(8))
    out.extend(bytes(range(144)))
    tag('PGED')
    tag('_END')
    return bytes(out)


def build_ha6():
    out = bytearray(0x28)
    out[0:15] = b'Hantei6DataFile'
    out[0x20:0x24] = b'_STR'
    put_u32(out, 0x24, 2)

    def tag(t):
        out.extend(t.encode('ascii'))

    def au(v):
        out.extend(u32(v))

    tag('PSTR')
    au(42)
    tag('PTT2')
    au(4)
    out.extend(b'test')
    tag('PTCN')
    au(2)
    out.extend(b'AB')

    # Frame 0: one .pat layer (kind 1 -> sprite index 13) and one .cg layer
    # (kind 0 -> sprite 7) with offset and alpha.
    tag('FSTR')
    tag('AFST')
    tag('AFGX')
    au(0)
    au(1)
    au(13)
    tag('AFDL')
    au(5)
    tag('AFED')
    tag('AFST')
    tag('AFGX')
    au(1)
    au(0)
    au(1)
    tag('AFOF')
    au((-10) & 0xffffffff)
    au(20)
    tag('AFAL')
    au(1)
    au(255)
    tag('AFRG')
    au(255)
    au(128)
    au(0)
    tag('AFED')
    tag('FEND')

    # Frame 1: unused slot (-1) and a .cg layer without duration (default 1).
    tag('FSTR')
    tag('AFST')
    tag('AFGX')
    au(0)
    au(0)
    au(0xffffffff)
    tag('AFED')
    tag('AFST')
    tag('AFGX')
    au(1)
    au(0)
    au(2)
    tag('AFZM')
    au(0x3f800000)
    au(0x3f800000)
    tag('AFED')
    tag('FEND')
    tag('PEND')
    tag('_END')
    return bytes(out)


def main():
    out_dir = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), 'synthetic')
    os.makedirs(out_dir, exist_ok=True)
    images = [
        {'name': '000_idle_a.bmp', 'width': 8, 'height': 8,
         'pixels': bytes((x + y * 8 + 1) % 12 + 1 for y in range(8) for x in range(8))},
        {'name': '001_idle_b.bmp', 'width': 16, 'height': 12,
         'pixels': bytes((1 if (x + y) % 5 == 0 else 0) + (2 if x < 8 else 5) for y in range(12) for x in range(16))},
        {'name': '002_attack.bmp', 'width': 8, 'height': 8,
         'pixels': bytes([0, 0, 3, 3, 0, 0, 0, 0] * 8)},
    ]
    pal = build_stock_palette()
    embedded = bytearray(pal[16:16 + 1024])
    with open(os.path.join(out_dir, 'chr000.cg'), 'wb') as f:
        f.write(build_cg(images, bytes(embedded)))
    with open(os.path.join(out_dir, 'chr000.pal'), 'wb') as f:
        f.write(pal)
    with open(os.path.join(out_dir, 'chr000.pat'), 'wb') as f:
        f.write(build_pat())
    with open(os.path.join(out_dir, 'chr000.ha6'), 'wb') as f:
        f.write(build_ha6())
    print('wrote fixtures to', out_dir)


if __name__ == '__main__':
    main()
