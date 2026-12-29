#!/usr/bin/env python3
# Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
"""Draws the OpenPlanet Engine app icon (own artwork: ringed planet over mountains)
and writes port/res/OpenPlanet.icns, OpenPlanet.ico and openplanet.png.
Pure Python 3 (no PIL/numpy). Usage: make_icon.py [output_dir]   (default port/res)
       make_icon.py --ios [catalog_dir]   (iOS asset catalog, default port/ios/Assets.xcassets)"""
import math
import os
import struct
import sys
import zlib

N = 1024  # master size


def clamp(v, a=0.0, b=1.0):
    return a if v < a else b if v > b else v


def mix(c1, c2, t):
    return tuple(c1[i] + (c2[i] - c1[i]) * t for i in range(3))


def over(dst, src, a):
    """dst: (r,g,b,A) premultiplied-free composite of src color with coverage a."""
    r, g, b, A = dst
    na = a + A * (1 - a)
    if na <= 0:
        return (0, 0, 0, 0)
    return tuple((src[i] * a + dst[i] * A * (1 - a)) / na for i in range(3)) + (na,)


def smooth(d, w):  # signed distance (inside negative) -> coverage
    return clamp(0.5 - d / w)


def rrect_sd(x, y, cx, cy, hw, hh, r):
    qx, qy = abs(x - cx) - hw + r, abs(y - cy) - hh + r
    return math.hypot(max(qx, 0), max(qy, 0)) + min(max(qx, qy), 0) - r


def hash2(i, j):
    h = (i * 374761393 + j * 668265263) & 0xFFFFFFFF
    h = ((h ^ (h >> 13)) * 1274126177) & 0xFFFFFFFF
    return (h ^ (h >> 16)) / 4294967295.0


STARS = [(hash2(i, 1), hash2(i, 2) * 0.62, 0.0015 + hash2(i, 3) * 0.003, 0.5 + hash2(i, 4) * 0.5) for i in range(46)]


def ridge(x, pts):
    for (x0, y0), (x1, y1) in zip(pts, pts[1:]):
        if x0 <= x <= x1:
            return y0 + (y1 - y0) * (x - x0) / (x1 - x0)
    return pts[-1][1]


BACK = [(0, .80), (.12, .74), (.24, .79), (.36, .70), (.5, .78), (.64, .72), (.78, .79), (.9, .73), (1, .78)]
FRONT = [(0, .90), (.15, .84), (.27, .90), (.42, .80), (.50, .84), (.60, .79), (.74, .89), (.88, .83), (1, .90)]


def pixel(px, py, full=False):
    x, y = (px + 0.5) / N, (py + 0.5) / N
    w = 1.2 / N
    if full:
        # iOS: the artwork fills the whole square (the system rounds the corners), no transparency
        x, y = .5 + (x - .5) * .875, .5 + (y - .5) * .875
        shape = 1.0
    else:
        # icon shape: rounded square with a small margin (macOS grid)
        shape = smooth(rrect_sd(x, y, .5, .5, .4375, .4375, .19), w)
    if shape <= 0:
        return (0, 0, 0, 0)
    col = (0, 0, 0, 0)
    # background: night sky with a warm glow behind the planet
    sky = mix((0.06, 0.07, 0.17), (0.19, 0.13, 0.30), clamp(y / 0.8))
    glow = clamp(1 - math.hypot(x - .5, (y - .46) * 1.1) / .55) ** 2
    sky = mix(sky, (0.62, 0.34, 0.22), glow * 0.45)
    col = over(col, sky, 1.0)
    for sx, sy, sr, sb in STARS:
        d = math.hypot(x - (0.08 + sx * 0.84), y - (0.08 + sy)) - sr
        a = smooth(d, w * 2) * sb
        if a > 0:
            col = over(col, (1, 0.95, 0.85), a)
    # planet geometry
    pcx, pcy, pr = .5, .45, .255
    # ring in a tilted frame
    t = math.radians(-17)
    u = (x - pcx) * math.cos(t) + (y - pcy) * math.sin(t)
    v = -(x - pcx) * math.sin(t) + (y - pcy) * math.cos(t)
    e = math.hypot(u / .43, v / .105)
    ring_a = smooth(abs(e - .86) - .13, 0.012)
    ring_col = mix((0.96, 0.78, 0.45), (0.75, 0.45, 0.22), clamp((e - .73) / .26))
    if v < 0 and ring_a > 0:
        col = over(col, ring_col, ring_a * 0.9)
    # planet disc
    d = math.hypot(x - pcx, y - pcy) - pr
    pa = smooth(d, w)
    if pa > 0:
        nx, ny = (x - pcx) / pr, (y - pcy) / pr
        nz = math.sqrt(max(0.0, 1 - nx * nx - ny * ny))
        lit = clamp(nx * -0.5 + ny * -0.55 + nz * 0.67)
        base = mix((0.55, 0.22, 0.12), (0.99, 0.80, 0.42), lit ** 0.8)
        band = math.sin((ny * 7.0 + nx * 1.1)) * 0.5 + 0.5
        base = mix(base, (0.86, 0.46, 0.20), band * 0.18 * (1 - lit * 0.4))
        rim = clamp(1 - nz) ** 3
        base = mix(base, (1.0, 0.84, 0.6), rim * 0.25 * lit)
        col = over(col, base, pa)
    if v >= 0 and ring_a > 0:
        col = over(col, ring_col, ring_a)
    # mountains
    yb = ridge(x, BACK)
    ab = clamp((y - yb) / w + 0.5)
    if ab > 0:
        shade = mix((0.26, 0.19, 0.34), (0.16, 0.12, 0.24), clamp((y - yb) / .2))
        col = over(col, shade, ab)
    yf = ridge(x, FRONT)
    af = clamp((y - yf) / w + 0.5)
    if af > 0:
        # sun-lit left slopes are a touch lighter
        slope = ridge(x + .004, FRONT) - ridge(x - .004, FRONT)
        c = mix((0.10, 0.07, 0.13), (0.22, 0.15, 0.20), clamp(-slope * 7))
        col = over(col, c, af)
    return col[:3] + (col[3] * shape,)


def render(full=False):
    return [[pixel(x, y, full) for x in range(N)] for y in range(N)]


def resample(img, size):
    """Box filter for any size (premultiplied alpha)."""
    out = []
    f = N / size
    for oy in range(size):
        y0, y1 = int(oy * f), max(int(oy * f) + 1, int((oy + 1) * f))
        row = []
        for ox in range(size):
            x0, x1 = int(ox * f), max(int(ox * f) + 1, int((ox + 1) * f))
            r = g = b = a = 0.0
            for yy in range(y0, y1):
                line = img[yy]
                for xx in range(x0, x1):
                    pr, pg, pb, pa = line[xx]
                    r += pr * pa; g += pg * pa; b += pb * pa; a += pa
            n = (y1 - y0) * (x1 - x0)
            row.append((r / a, g / a, b / a, a / n) if a > 0 else (0, 0, 0, 0))
        out.append(row)
    return out


def downscale(img, size):
    f = N // size
    out = []
    for oy in range(size):
        row = []
        for ox in range(size):
            r = g = b = a = 0.0
            for yy in range(oy * f, oy * f + f):
                line = img[yy]
                for xx in range(ox * f, ox * f + f):
                    pr, pg, pb, pa = line[xx]
                    r += pr * pa; g += pg * pa; b += pb * pa; a += pa
            if a > 0:
                row.append((r / a, g / a, b / a, a / (f * f)))
            else:
                row.append((0, 0, 0, 0))
        out.append(row)
    return out


def png(img, alpha=True):
    h, w = len(img), len(img[0])
    raw = bytearray()
    for row in img:
        raw.append(0)
        for r, g, b, a in row:
            raw += bytes((int(clamp(r) * 255 + .5), int(clamp(g) * 255 + .5), int(clamp(b) * 255 + .5)))
            if alpha:
                raw.append(int(clamp(a) * 255 + .5))

    def chunk(tag, data):
        c = struct.pack(">I", len(data)) + tag + data
        return c + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6 if alpha else 2, 0, 0, 0)) +
            chunk(b"IDAT", zlib.compress(bytes(raw), 9)) + chunk(b"IEND", b""))


def icns(pngs):
    # type -> pixel size
    types = [(b"icp4", 16), (b"icp5", 32), (b"icp6", 64), (b"ic07", 128), (b"ic08", 256), (b"ic09", 512),
             (b"ic10", 1024), (b"ic11", 32), (b"ic12", 64), (b"ic13", 256), (b"ic14", 512)]
    body = b"".join(t + struct.pack(">I", 8 + len(pngs[s])) + pngs[s] for t, s in types)
    return b"icns" + struct.pack(">I", 8 + len(body)) + body


def ico(pngs, sizes):
    head = struct.pack("<HHH", 0, 1, len(sizes))
    off = 6 + 16 * len(sizes)
    ent, data = b"", b""
    for s in sizes:
        p = pngs[s]
        ent += struct.pack("<BBBBHHII", s % 256, s % 256, 0, 0, 1, 32, len(p), off + len(data))
        data += p
    return head + ent + data


def ios_assets(out):
    """Asset catalog for the iOS app: opaque 1024 app icon, launch screen colour and logo."""
    import json
    def put(sub, name, data):
        d = os.path.join(out, sub)
        os.makedirs(d, exist_ok=True)
        open(os.path.join(d, name), "wb" if isinstance(data, bytes) else "w").write(data)
    info = {"info": {"author": "xcode", "version": 1}}
    full = render(True)
    put("AppIcon.appiconset", "AppIcon-1024.png", png(full, alpha=False))
    put("AppIcon.appiconset", "Contents.json", json.dumps(dict(info, images=[
        {"filename": "AppIcon-1024.png", "idiom": "universal", "platform": "ios", "size": "1024x1024"}]), indent=2) + "\n")
    master = render(False)
    put("LaunchLogo.imageset", "LaunchLogo@2x.png", png(resample(master, 256)))
    put("LaunchLogo.imageset", "LaunchLogo@3x.png", png(resample(master, 384)))
    put("LaunchLogo.imageset", "Contents.json", json.dumps(dict(info, images=[
        {"filename": "LaunchLogo@2x.png", "idiom": "universal", "scale": "2x"},
        {"filename": "LaunchLogo@3x.png", "idiom": "universal", "scale": "3x"}]), indent=2) + "\n")
    # same dark brown as the start menu background
    put("LaunchBackground.colorset", "Contents.json", json.dumps(dict(info, colors=[
        {"idiom": "universal", "color": {"color-space": "srgb",
         "components": {"red": "0x1F", "green": "0x15", "blue": "0x0F", "alpha": "1.000"}}}]), indent=2) + "\n")
    put("", "Contents.json", json.dumps(info, indent=2) + "\n")
    print("iOS asset catalog written to", out)


def main():
    if len(sys.argv) > 1 and sys.argv[1] == "--ios":
        ios_assets(sys.argv[2] if len(sys.argv) > 2 else os.path.join(os.path.dirname(__file__), "..", "port", "ios", "Assets.xcassets"))
        return
    out = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), "..", "port", "res")
    os.makedirs(out, exist_ok=True)
    master = render()
    pngs = {N: png(master)}
    for s in (512, 256, 128, 64, 32, 16):
        pngs[s] = png(downscale(master, s))
    open(os.path.join(out, "OpenPlanet.icns"), "wb").write(icns(pngs))
    open(os.path.join(out, "OpenPlanet.ico"), "wb").write(ico(pngs, [16, 32, 64, 128, 256]))
    open(os.path.join(out, "openplanet.png"), "wb").write(pngs[256])
    open(os.path.join(out, "openplanet-512.png"), "wb").write(pngs[512])
    print("icons written to", out)


if __name__ == "__main__":
    main()
