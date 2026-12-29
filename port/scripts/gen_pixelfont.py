#!/usr/bin/env python3
# OpenPlanet Engine - pixel font converter
# Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
#
# Converts the glyph text port/res/fonts/OpenPlanetPixel.txt into the C table
# port/generated/PixelFont.inc used by port/src/StdFontTT.cpp.
#
#   gen_pixelfont.py <font.txt> <out.inc>            write the table
#   gen_pixelfont.py <font.txt> <out.inc> --check    fail if out.inc is stale
#   gen_pixelfont.py <font.txt> --preview <out.png> [scale] [text]
#                                                    sample sheet (white text,
#                                                    black +1,+1 shadow)

import struct
import sys
import zlib

NOTDEF_WIDTH = 6


def parse(path):
    height, baseline = 16, 12
    glyphs = {}   # code -> (name, top, rows, advance)
    marks = {}    # name -> rows
    composes = []
    cur = None
    with open(path, encoding='utf-8') as f:
        lines = f.read().splitlines()

    def flush():
        nonlocal cur
        if cur is None:
            return
        kind = cur[0]
        if kind == 'glyph':
            _, code, name, top, adv, rows = cur
            width = max([len(r) for r in rows] + [0])
            rows = [r.ljust(width, '.') for r in rows]
            if adv is None:
                adv = width + 1
            if code in glyphs:
                raise SystemExit('duplicate glyph 0x%02X' % code)
            glyphs[code] = (name, top, rows, adv)
        else:
            _, name, rows = cur
            marks[name] = rows
        cur = None

    for no, raw in enumerate(lines, 1):
        line = raw.strip()
        if not line:
            flush()   # a blank line ends a glyph
            continue
        if set(line) <= set('#.-') and cur is not None:
            cur[-1].append('' if line == '-' else line)
            continue
        if line.startswith('#'):
            continue  # comment
        words = line.split()
        if words[0] == 'height':
            height = int(words[1]); continue
        if words[0] == 'baseline':
            baseline = int(words[1]); continue
        if words[0] == 'glyph':
            flush()
            code = int(words[1], 16)
            name = words[2]
            top = int(words[3].lstrip('@'))
            adv = None
            for w in words[4:]:
                if w.startswith('w='):
                    adv = int(w[2:])
            cur = ['glyph', code, name, top, adv, []]
            continue
        if words[0] == 'mark':
            flush()
            cur = ['mark', words[1], []]
            continue
        if words[0] == 'compose':
            flush()
            composes.append((int(words[1], 16), words[2], int(words[3], 16), words[4]))
            continue
        raise SystemExit('%s:%d: cannot parse: %s' % (path, no, raw))
    flush()

    for code, name, base, mark in composes:
        if code in glyphs:
            raise SystemExit('duplicate glyph 0x%02X' % code)
        bname, btop, brows, badv = glyphs[base]
        mrows = marks[mark]
        cols = [x for r in brows for x, c in enumerate(r) if c == '#']
        x0, x1 = min(cols), max(cols)
        mw = len(mrows[0])
        mx = (x0 + x1 + 1 - mw) // 2
        if mark == 'cedilla':
            my = btop + len(brows)
        elif btop <= 4:
            my = 4 - len(mrows) - (0 if mark == 'ring' else 1)
        else:
            my = 6 - len(mrows) - (0 if mark == 'ring' else 1)
        width = len(brows[0])
        grid = {}
        for y, r in enumerate(brows):
            for x, c in enumerate(r):
                if c == '#':
                    grid[(x, btop + y)] = 1
        for y, r in enumerate(mrows):
            for x, c in enumerate(r):
                if c == '#':
                    grid[(mx + x, my + y)] = 1
        top = min(y for _, y in grid)
        bottom = max(y for _, y in grid)
        if min(x for x, _ in grid) < 0 or max(x for x, _ in grid) >= width:
            raise SystemExit('mark %s does not fit on 0x%02X' % (mark, base))
        rows = [''.join('#' if (x, y) in grid else '.' for x in range(width))
                for y in range(top, bottom + 1)]
        glyphs[code] = (name, top, rows, badv)

    # Build the 256 cells: bit x of row y = pixel (x, y)
    table = []
    for code in range(256):
        if code in glyphs:
            name, top, rows, adv = glyphs[code]
            cell = [0] * height
            for y, r in enumerate(rows):
                if top + y >= height:
                    raise SystemExit('glyph 0x%02X exceeds the cell' % code)
                for x, c in enumerate(r):
                    if c == '#':
                        cell[top + y] |= 1 << x
            table.append((name, adv, cell))
        elif code < 0x20:
            table.append(('control', 0, [0] * height))
        else:
            # undefined code point: GDI shows the notdef box
            cell = [0] * height
            for y in range(4, 12):
                cell[y] = 0x1F if y in (4, 11) else 0x11
            table.append(('notdef', NOTDEF_WIDTH, cell))
    for _, adv, cell in table:
        if adv > 16 or any(r >> 16 for r in cell):
            raise SystemExit('glyph too wide')
    return height, baseline, table


def render_inc(height, baseline, table):
    out = ['/* Generated by port/scripts/gen_pixelfont.py from port/res/fonts/OpenPlanetPixel.txt.',
           ' * OpenPlanet Pixel font: Copyright (c) 2026 OpenPlanet Engine contributors.',
           ' * ISC License, see LICENSE. Do not edit, regenerate with "ninja pixelfont". */',
           '',
           'static const int PixelFontHeight = %d, PixelFontBaseline = %d;' % (height, baseline),
           '/* advance width of every cp1252 character */',
           'static const unsigned char PixelFontAdvance[256] = {']
    for i in range(0, 256, 16):
        out.append('\t' + ','.join('%2d' % t[1] for t in table[i:i + 16]) + ',')
    out.append('\t};')
    out.append('/* rows of the %d-pixel cell, bit x = column x */' % height)
    out.append('static const unsigned short PixelFontRows[256][%d] = {' % height)
    for code, (name, adv, cell) in enumerate(table):
        out.append('\t{' + ','.join('0x%X' % r for r in cell) + '}, /* 0x%02X %s */' % (code, name))
    out.append('\t};')
    return '\n'.join(out) + '\n'


def write_png(path, w, h, rgb):
    raw = b''.join(b'\0' + bytes(rgb[y * w * 3:(y + 1) * w * 3]) for y in range(h))

    def chunk(tag, data):
        c = struct.pack('>I', len(data)) + tag + data
        return c + struct.pack('>I', zlib.crc32(tag + data) & 0xffffffff)
    png = b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0))
    png += chunk(b'IDAT', zlib.compress(raw, 9)) + chunk(b'IEND', b'')
    with open(path, 'wb') as f:
        f.write(png)


def preview(height, table, path, scale, lines):
    enc = [l.encode('cp1252') for l in lines]
    w = max(sum(table[c][1] for c in l) for l in enc) + 4
    h = len(enc) * height + 4
    px = [[(70, 110, 170)] * w for _ in range(h)]
    for li, l in enumerate(enc):
        for pass_, col in ((0, (0, 0, 0)), (1, (255, 255, 255))):
            x = 2
            for c in l:
                adv, cell = table[c][1], table[c][2]
                for y in range(height):
                    for b in range(16):
                        if cell[y] >> b & 1:
                            tx, ty = x + b + (1 - pass_), 2 + li * height + y + (1 - pass_)
                            if tx < w and ty < h:
                                px[ty][tx] = col
                x += adv
    W, H = w * scale, h * scale
    rgb = bytearray(W * H * 3)
    for y in range(H):
        row = px[y // scale]
        for x in range(W):
            rgb[(y * W + x) * 3:(y * W + x) * 3 + 3] = bytes(row[x // scale])
    write_png(path, W, H, rgb)


def main():
    args = sys.argv[1:]
    if len(args) >= 3 and args[1] == '--preview':
        height, baseline, table = parse(args[0])
        scale = int(args[3]) if len(args) > 3 else 4
        if len(args) > 4:
            lines = args[4].split('|')
        else:
            chars = [bytes([c]).decode('cp1252', 'replace') for c in range(0x20, 0x100)]
            chars = [c for c in chars if c != '\ufffd']
            lines = [''.join(chars[i:i + 32]) for i in range(0, len(chars), 32)]
        preview(height, table, args[2], scale, lines)
        return
    if len(args) < 2:
        raise SystemExit(__doc__ or 'usage: gen_pixelfont.py <font.txt> <out.inc> [--check]')
    height, baseline, table = parse(args[0])
    text = render_inc(height, baseline, table)
    if '--check' in args:
        try:
            with open(args[1], encoding='utf-8') as f:
                if f.read() == text:
                    return
        except OSError:
            pass
        raise SystemExit('%s is out of date, run "ninja pixelfont"' % args[1])
    with open(args[1], 'w', encoding='utf-8', newline='\n') as f:
        f.write(text)


if __name__ == '__main__':
    main()
