#!/usr/bin/env python3
# OpenPlanet Engine - hostile network client against a running host.
# Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
"""Start a host (headless, best an ASan build) and attack it on localhost: garbage instead
of a handshake, silent connections, broken packet sizes, a regular runtime join followed by
damaged and random control packets. PASS if the host keeps running, simulates on after every
attack, shuts down cleanly and the log has no sanitizer report.

Usage: net_fuzz.py --exe build-asan/openplanet --data game/ClonkPlanet [--rounds 12] [--seed 1] [--out DIR]
"""
import argparse, os, random, socket, struct, subprocess, sys, tempfile, time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from net_play import Node, STARTED, wait_for, read_sync  # noqa: E402

PORT = 11111
MYNAME, REQJOIN, REQREF, REQDONE, REQGAME, JOINPLAYER, ACCEPT, READY, JOINGO, CONTROL, MESSAGE, YOURADDR = \
    2, 6, 8, 9, 7, 14, 16, 17, 18, 20, 21, 27
CONTROLS = [12, 13, 14, 15, 19, 21, 22, 23, 24, 25, 26, 31, 32, 33]


def packet(typ, data=b'', number=0, size=None):
    return b'C4PK\0' + struct.pack('<iii', typ, len(data) if size is None else size, number) + data


class Client:
    def __init__(self, name=b'Fuzz', timeout=20):
        self.s = socket.create_connection(('127.0.0.1', PORT), timeout)
        self.n = 0
        self.send(MYNAME, name)
        self.send(YOURADDR, b'127.0.0.1')

    def send(self, typ, data=b'', size=None):
        self.s.sendall(packet(typ, data, self.n, size)); self.n += 1

    def read(self, n):
        b = b''
        while len(b) < n:
            c = self.s.recv(n - len(b))
            if not c:
                raise EOFError
            b += c
        return b

    def recv(self):
        h = self.read(17)
        assert h[:5] == b'C4PK\0', h
        typ, size, _ = struct.unpack('<iii', h[5:])
        return typ, self.read(size)

    def expect(self, typ):
        t, d = self.recv()
        assert t == typ, 'packet %d instead of %d' % (t, typ)
        return d

    def join(self):
        self.expect(MYNAME)
        self.send(REQJOIN); self.expect(ACCEPT)
        self.send(REQGAME); self.expect(4); game = self.expect(10)
        self.send(REQDONE); self.send(READY); self.expect(JOINGO)
        return game


def controls(rng):
    """A control packet with random children"""
    out = b''
    for _ in range(rng.randint(1, 6)):
        typ = rng.choice(CONTROLS + [rng.randint(-5, 60)])
        if typ == 25 and rng.random() < 0.8:
            continue  # do not slow the game down all the time
        n = rng.choice([0, 1, 3, 4, 8, 12, 32, 36, 519, 520, 784, 900, rng.randint(0, 2000)])
        fill = rng.random()
        if fill < 0.3:
            d = b'\xff' * n
        elif fill < 0.6:
            d = b'A' * n
        else:
            d = b''.join(struct.pack('<i', rng.choice([0, 1, -1, 2, 7, 1000, 2**31 - 1, -2**31, rng.randint(0, 99)])) for _ in range(n // 4 + 1))[:n]
        if typ == JOINPLAYER and n > 784 and rng.random() < 0.5:
            d = b'../../x.c4p\0'.ljust(264, b'\0') + struct.pack('<i', 5) + b'../../../evil\0'.ljust(516, b'\0') + d[784:]
        size = len(d) if rng.random() < 0.9 else rng.choice([-1, 2**31 - 1, len(d) + 5])
        out += b'C4PK\0' + struct.pack('<iii', typ, size, 0) + d
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--exe', required=True)
    ap.add_argument('--data', required=True)
    ap.add_argument('--rounds', type=int, default=12)
    ap.add_argument('--seed', type=int, default=1)
    ap.add_argument('--scenario', default='Easy.c4f\\Goldmine.c4s')
    ap.add_argument('--out', default=os.path.join(tempfile.gettempdir(), 'opfuzz'))
    args = ap.parse_args()
    args.exe, args.data, args.out = map(os.path.abspath, (args.exe, args.data, args.out))
    args.sync_interval, args.sync_land, args.host_seed = 1, 0, None
    rng = random.Random(args.seed)
    host = Node(args, 0, args.exe, False)
    host.prepare(args)
    host.start([args.scenario, 'Joki.c4p'], ['wait 3600000'], args)
    if not wait_for(host, STARTED, 60):
        sys.exit('FAIL host did not start (see %s)' % host.logpath)
    failures = []

    def alive(what, seconds=25):
        """the host still simulates frames"""
        def frame():
            return max(read_sync(host.sync) or [0])
        a, t = frame(), time.time()
        while time.time() - t < seconds:
            if host.proc.poll() is not None:
                failures.append('host ended after: ' + what); return False
            if frame() > a + 5:
                print('  ok   %s (%.1f s)' % (what, time.time() - t), flush=True); return True
            time.sleep(0.2)
        failures.append('host stands still after: ' + what)
        print('  FAIL ' + what, flush=True)
        return False

    def raw(data, wait=0.3):
        s = socket.create_connection(('127.0.0.1', PORT), 10)
        try:
            s.sendall(data); time.sleep(wait)
        except OSError:
            pass
        return s

    ok = alive('start')
    raw(rng.randbytes(5000)).close(); ok = ok and alive('garbage')
    raw(packet(MYNAME, b'', size=-5)).close(); raw(packet(MYNAME, b'x', size=2**31 - 1)).close()
    ok = ok and alive('bad sizes')
    raw(packet(MYNAME, b'%s%n;..\\' * 40, 0) + packet(YOURADDR, b'B' * 3000, 1) + packet(MESSAGE, b'', 2) + packet(MESSAGE, b'%n' * 100, 3) + packet(77, b'', 4)).close()
    ok = ok and alive('hostile names and messages')
    silent = raw(b'')  # connected, says nothing: the next client must get through all the same
    if ok:
        t0 = time.time(); c = Client(b'Second', 30); c.expect(MYNAME); c.s.close()
        print('  ok   client behind a silent connection served after %.1f s' % (time.time() - t0), flush=True)
    silent.close()
    for r in range(args.rounds):
        if not ok:
            break
        what = 'round %d' % r
        try:
            c = Client(rng.choice([b'Fuzz', b'../up', b'', b'N' * 256]))
            c.join()
            for k in range(rng.randint(1, 30)):
                c.send(CONTROL, controls(rng))
                t, _ = c.recv()
                assert t == CONTROL
            if rng.random() < 0.5:
                c.s.sendall(rng.randbytes(50))
            c.s.close()
        except (EOFError, OSError, AssertionError) as e:
            what += ' (%s: %s)' % (type(e).__name__, e)
        ok = alive(what)
    if host.proc.poll() is None:
        host.proc.terminate()
    rc = host.stop(20)
    log = host.log()
    if rc not in (0, 2):
        failures.append('exit code %s' % rc)
    for mark in ('ERROR: AddressSanitizer', 'runtime error:'):
        if mark in log:
            failures.append([l for l in log.splitlines() if mark in l][0])
    for f in failures:
        print('FAIL ' + f)
    print('FAIL' if failures else 'PASS')
    sys.exit(1 if failures else 0)


if __name__ == '__main__':
    main()
