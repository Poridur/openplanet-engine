#!/usr/bin/env python3
"""Extract the Clonk Planet 4.65 freeware installer (cp465_free.exe / cp465us_free.exe)
without running it. Works on any OS with Python 3.

Usage: extract_installer.py <installer.exe> <output_dir>

Format (reverse engineered):
  Stage 1: PE stub + overlay "2.00" ... then uint32 crc, uint32 size, zlib stream
           -> flat container of [name:260][size:u32][pad:u32][data] entries
              (SETUP.EXE, SETUP.DA_, SETUP.OP_, lng*.udb)
  Stage 2: SETUP.DA_ / SETUP.OP_ = [u32 crc][u32 size][zlib]
  Stage 3: SETUP.DA_ raw = "GK" archive: group table (NORMAL, SYSTEM, OPT1-3),
           then file records: [name:260][attr:u32][3x FILETIME][size:u32][8 bytes]
           [packed:u32][md5:16][data]
"""
import hashlib
import os
import struct
import sys
import zlib

STAGE1_MARK = b"SETUP.EXE\0"


def stage1(data):
    # Locate the zlib stream directly after the "SETUP.EXE" descriptor of the stub.
    i = data.find(STAGE1_MARK, 0x8000)
    if i < 0:
        sys.exit("Not a Clonk Planet installer (stage 1 marker missing)")
    z = data.find(b"\x78\x9c", i)
    return zlib.decompress(data[z:])


def split_container(blob):
    files, o = {}, 0
    while o + 268 <= len(blob):
        name = blob[o:o + 260].split(b"\0")[0].decode("latin1")
        if not name:
            break
        size = struct.unpack_from("<I", blob, o + 260)[0]
        files[name] = blob[o + 268:o + 268 + size]
        o += 268 + size
    return files


def unpack_part(blob):
    size = struct.unpack_from("<I", blob, 4)[0]
    raw = zlib.decompress(blob[8:])
    assert len(raw) == size, "size mismatch"
    return raw


def parse_groups(raw):
    groups, o = [], 0x72
    while raw[o:o + 1] not in (b"\0", b""):
        name = raw[o:o + 32].split(b"\0")[0].decode("latin1")
        start, end = struct.unpack_from("<II", raw, o + 0x28)
        groups.append((name, start))
        o += 0x30
    return groups


def extract(installer, out):
    data = open(installer, "rb").read()
    parts = split_container(stage1(data))
    raw = unpack_part(parts["SETUP.DA_"])
    groups = parse_groups(raw)
    o = groups[0][1]
    count = 0
    cwd = []
    while o + 320 <= len(raw):
        name = raw[o:o + 260].split(b"\0")[0].decode("latin1")
        if not name:
            break
        group = [g for g, s in groups if s <= o][-1]
        attr = struct.unpack_from("<I", raw, o + 260)[0]
        if group != "NORMAL":  # SYSTEM only holds the uninstaller (GkSui18.EXE)
            break
        if name == "..":
            if cwd:
                cwd.pop()
            o += 320
            continue
        if attr & 0x10:  # FILE_ATTRIBUTE_DIRECTORY
            cwd.append(name)
            os.makedirs(os.path.join(out, *cwd), exist_ok=True)
            o += 320
            continue
        name = "/".join(cwd + [name])
        size = struct.unpack_from("<I", raw, o + 288)[0]
        packed = struct.unpack_from("<I", raw, o + 300)[0]
        md5 = raw[o + 304:o + 320]
        payload = raw[o + 320:o + 320 + packed]
        if packed != size:
            payload = zlib.decompress(payload)
        ok = hashlib.md5(payload).digest() == md5
        dest = os.path.join(out, name.replace("\\", "/"))
        os.makedirs(os.path.dirname(dest) or out, exist_ok=True)
        open(dest, "wb").write(payload)
        print(f"{group:7} {size:9d} {'ok ' if ok else 'MD5?'} {name}")
        count += 1
        o += 320 + packed
    print(f"{count} files extracted to {out}")


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    extract(sys.argv[1], sys.argv[2])
