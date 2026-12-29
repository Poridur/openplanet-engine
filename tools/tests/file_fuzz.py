#!/usr/bin/env python3
# OpenPlanet Engine - damaged player, scenario and definition files.
# Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
"""Damage files of the game data at random and start the engine (headless, best an ASan
build) with them. Player files matter most: they come from other machines in network games.

Usage: file_fuzz.py --exe build-asan/openplanet --data game/ClonkPlanet
                    [--what player|scenario|objects] [--runs 100] [--first 0] [--jobs 6]
                    [--seconds 4] [--scenario 'Easy.c4f\\Goldmine.c4s'] [--out DIR]

Run number = random seed, so a failure is repeated with --first N --runs 1. A run fails on a
sanitizer report, a crash (signal) or if the engine neither starts nor ends (hang). An error
message of the engine is a correct reaction. The files of failed runs are kept.
"""
import argparse, os, random, re, shutil, signal, struct, subprocess, sys, tempfile, zlib
from concurrent.futures import ThreadPoolExecutor

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from smoke_scenarios import _unscramble, STARTED  # noqa: E402

NUMS = [0, 1, -1, 2, 7, 255, 256, 32767, -32768, 65536, 100000, 2**31 - 1, -2**31, 99999999999]


def scramble(b):
    b = bytearray(x ^ 237 for x in b)
    for i in range(0, len(b) - 2, 3):
        b[i], b[i + 2] = b[i + 2], b[i]
    return bytes(b)


class Group:
    """A C4Group: header (plain) and entries [core, data or Group]"""
    def __init__(self, data):
        self.head = _unscramble(data[:204])
        n = struct.unpack_from('<i', self.head, 36)[0]
        pos, self.entries = 204 + n * 316, []
        for i in range(n):
            core = data[204 + i * 316:204 + (i + 1) * 316]
            child, size = struct.unpack_from('<ii', core, 264)
            blob = data[pos:pos + size]; pos += size
            self.entries.append([core, Group(blob) if child else blob])

    def files(self):
        for e in self.entries:
            if isinstance(e[1], Group):
                yield from e[1].files()
            else:
                yield e

    def groups(self):
        yield self
        for e in self.entries:
            if isinstance(e[1], Group):
                yield from e[1].groups()

    def pack(self, rng=None):
        cores, blobs, off = [], [], 0
        for core, d in self.entries:
            b = d.pack(rng) if isinstance(d, Group) else d
            size = len(b)
            if rng and rng.random() < 0.02:
                size = rng.choice([-1, 0, size + 1000, 2**31 - 1, size // 2])
            cores.append(core[:268] + struct.pack('<iii', size, 0, off) + core[280:]); off += len(b)
            blobs.append(b)
        n = len(cores) if not rng or rng.random() > 0.02 else rng.choice([-1, 100000, 0])
        head = self.head[:36] + struct.pack('<i', n) + self.head[40:]
        return scramble(head) + b''.join(cores) + b''.join(blobs)

    def find(self, name):
        for core, d in self.entries:
            if core.split(b'\0')[0].decode('cp1252').lower() == name.lower():
                return d
        raise KeyError(name)


def load(path):
    raw = open(path, 'rb').read()
    return Group(zlib.decompress(b'\x1f\x8b' + raw[2:], 31))


def save(path, grp, rng, damage, cut):
    c = zlib.compressobj(6, zlib.DEFLATED, 31)
    b = bytearray(c.compress(grp.pack(rng if damage else None)) + c.flush())
    b[0:2] = b'\x1e\x8c'
    if cut:
        b = b[:rng.randrange(len(b))]
    open(path, 'wb').write(b)


def mutate(d, rng):
    d = bytearray(d)
    if not d:
        return rng.randbytes(20)
    if d[:2] == b'BM' and rng.random() < 0.7:  # bitmap header
        for _ in range(rng.randint(1, 3)):
            struct.pack_into('<i', d, rng.choice([2, 10, 14, 18, 22, 26, 30, 34, 46, 50]) % max(1, len(d) - 4),
                             max(-2**31, min(2**31 - 1, rng.choice(NUMS))))
        return bytes(d)
    text = sum(c < 128 for c in d[:200]) > 0.9 * len(d[:200]) and d[:2] != b'BM'
    if text:
        s = bytes(d)
        for _ in range(rng.randint(1, 6)):
            k = rng.random()
            nums = list(re.finditer(rb'-?\d+', s))
            if k < 0.6 and nums:
                m = rng.choice(nums)
                s = s[:m.start()] + str(rng.choice(NUMS)).encode() + s[m.end():]
            elif k < 0.75:
                p = rng.randrange(len(s) + 1)
                s = s[:p] + rng.choice([b'A' * rng.choice([50, 300, 3000]), b'%s%n', b'=', b';', b'\r\n', b'"', b'{', b'(', b',,,,', b'/*', b'[', b'\0']) + s[p:]
            elif k < 0.9:
                p = rng.randrange(len(s) + 1); s = s[:p] + s[p + rng.randint(1, 40):]
            else:
                lines = s.split(b'\r\n'); lines.insert(rng.randrange(len(lines) + 1), rng.choice(lines)); s = b'\r\n'.join(lines)
        return s
    for _ in range(rng.randint(1, 10)):
        d[rng.randrange(len(d))] = rng.randrange(256)
    if rng.random() < 0.2:
        d = d[:rng.randrange(len(d))]
    return bytes(d)


def run_one(args, n):
    rng = random.Random(n)
    base = os.path.join(args.out, '%s-%05d' % (args.what, n))
    shutil.rmtree(base, ignore_errors=True)
    data = os.path.join(base, 'data'); os.makedirs(data)
    for f in os.listdir(args.data):  # own directory, unchanged files as links
        os.symlink(os.path.join(args.data, f), os.path.join(data, f))
    folder, scen = args.scenario.split('\\')
    if args.what == 'player':
        name = 'Joki.c4p'; grp = load(os.path.join(args.data, name))
    elif args.what == 'scenario':
        name = scen; grp = load(os.path.join(args.data, folder)).find(scen)
    else:
        name = 'Objects.c4d'; grp = load(os.path.join(args.data, name))
    files = list(grp.files())
    for e in rng.sample(files, min(len(files), rng.randint(1, 4) * (6 if args.what == 'objects' else 1))):
        e[1] = mutate(e[1], rng)
    path = os.path.join(data, name)
    if os.path.lexists(path):
        os.remove(path)
    save(path, grp, rng, rng.random() < 0.3, rng.random() < 0.04)
    if args.what != 'player':
        os.remove(os.path.join(data, 'Joki.c4p')); shutil.copyfile(os.path.join(args.data, 'Joki.c4p'), os.path.join(data, 'Joki.c4p'))
    env = dict(os.environ, OPENPLANET_CONFIG_DIR=os.path.join(base, 'cfg'), SDL_VIDEO_DRIVER='dummy', SDL_AUDIO_DRIVER='dummy',
               OPENPLANET_RANDOM_SEED=str(n + 1), OPENPLANET_MENU_SCRIPT='wait %d; quit' % int(args.seconds * 1000),
               ASAN_OPTIONS='detect_leaks=0:allocator_may_return_null=1:max_allocation_size_mb=1000:hard_rss_limit_mb=1500', UBSAN_OPTIONS='print_stacktrace=1')
    logpath = os.path.join(base, 'run.log')
    with open(logpath, 'wb') as f:
        p = subprocess.Popen([args.exe, scen if args.what == 'scenario' else args.scenario, 'Joki.c4p'], cwd=data, env=env,
                             stdout=f, stderr=subprocess.STDOUT)
        try:
            rc = p.wait(args.seconds + args.hang)
        except subprocess.TimeoutExpired:
            p.send_signal(signal.SIGABRT); p.wait(); rc = 'hang'
    log = open(logpath, 'rb').read().decode('cp1252', 'replace')
    why = None
    m = re.search(r'ERROR: AddressSanitizer: ([^\n]*)', log) or re.search(r'(\S+: runtime error: [^\n]*)', log)
    if m:
        at = re.search(r'#\d+ \S+ in (\S+[^\n]*?/(?:engine|standard|port)/\S+)', log[m.start():])
        why = m.group(1)[:90] + (' @ ' + at.group(1).split('/repo/')[-1] if at else '')
    elif rc == 'hang':
        why = 'hang'
    elif rc < 0 or rc > 100:
        why = 'exit code %s' % rc
    if not why:
        shutil.rmtree(base, ignore_errors=True)
    return n, why, bool(STARTED.search(log))


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--exe', required=True)
    ap.add_argument('--data', required=True)
    ap.add_argument('--what', choices=['player', 'scenario', 'objects'], default='player')
    ap.add_argument('--scenario', default='Easy.c4f\\Goldmine.c4s')
    ap.add_argument('--runs', type=int, default=100)
    ap.add_argument('--first', type=int, default=0)
    ap.add_argument('--jobs', type=int, default=6)
    ap.add_argument('--seconds', type=float, default=4)
    ap.add_argument('--hang', type=float, default=40, help='seconds until a run counts as hang')
    ap.add_argument('--out', default=os.path.join(tempfile.gettempdir(), 'opfilefuzz'))
    args = ap.parse_args()
    args.exe, args.data, args.out = map(os.path.abspath, (args.exe, args.data, args.out))
    bad = started = 0
    with ThreadPoolExecutor(args.jobs) as ex:
        for n, why, st in ex.map(lambda n: run_one(args, n), range(args.first, args.first + args.runs)):
            started += st
            if why:
                bad += 1; print('  FAIL %s %d: %s' % (args.what, n, why), flush=True)
    print('%s: %d runs, %d started a game, %d failed' % (args.what, args.runs, started, bad))
    sys.exit(1 if bad else 0)


if __name__ == '__main__':
    main()
