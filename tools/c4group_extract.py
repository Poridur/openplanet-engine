#!/usr/bin/env python3
"""Extract entries from a Clonk Planet .c4g group file (for test data only).
Usage: c4group_extract.py <group.c4g> <outdir> [glob]
Layout (32-bit original structs): gzip stream with magic 1E 8C instead of
1F 8B; inside: scrambled 204-byte header, N * 316-byte entry cores, file data
in entry order."""
import sys, os, zlib, fnmatch, struct

def scramble(b):
    b = bytearray(x ^ 237 for x in b)
    for i in range(0, len(b) - 2, 3):
        b[i], b[i + 2] = b[i + 2], b[i]
    return bytes(b)

def unscramble(b):
    b = bytearray(b)
    for i in range(0, len(b) - 2, 3):
        b[i], b[i + 2] = b[i + 2], b[i]
    return bytes(x ^ 237 for x in b)

def read_group(path):
    raw = open(path, 'rb').read()
    assert raw[:2] == b'\x1e\x8c', 'not a C4Group file'
    data = zlib.decompress(b'\x1f\x8b' + raw[2:], 31)
    head = unscramble(data[:204])
    ident = head[:25].split(b'\0')[0]
    entries = struct.unpack_from('<i', head, 36)[0]
    out, pos = [], 204
    cores = []
    for _ in range(entries):
        core = data[pos:pos + 316]; pos += 316
        name = core[:257].split(b'\0')[0].decode('cp1252')
        child, size = struct.unpack_from('<ii', core, 264)
        cores.append((name, child, size))
    for name, child, size in cores:
        out.append((name, child, data[pos:pos + size])); pos += size
    return ident, out

if __name__ == '__main__':
    path, outdir = sys.argv[1], sys.argv[2]
    pat = sys.argv[3] if len(sys.argv) > 3 else '*'
    ident, ents = read_group(path)
    os.makedirs(outdir, exist_ok=True)
    for name, child, blob in ents:
        if fnmatch.fnmatch(name.lower(), pat.lower()):
            open(os.path.join(outdir, name), 'wb').write(blob)
            print(name, len(blob), 'child' if child else '')
