#!/usr/bin/env python3
# OpenPlanet Engine - automated network game test (host + clients on localhost).
# Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
"""Start a network game with one host and N clients on this machine, let them
play with simulated key presses and check that all instances stay in sync.

Usage:
  net_play.py --exe build/openplanet --data game/ClonkPlanet
              [--client-exe build-win/openplanet.exe --wine] [--clients 1]
              [--scenario 'Easy.c4f\\Goldmine.c4s'] [--seconds 40] [--lobby]
              [--out DIR] [--seed N] [--no-input] [--keep]

Every instance gets its own copy of the game data (player files are written),
its own config directory (OPENPLANET_CONFIG_DIR, [Network] Active=1,
DebugMode=1 for the network log) and writes per-frame state checksums
(OPENPLANET_SYNC_LOG, see port/src/SyncLog.cpp). Key presses are played back
with OPENPLANET_MENU_SCRIPT (classic keyboard set 1: Y/C walk, X stop, S jump, A throw, D dig, ...).

Join modes: default runtime join (host starts the round, clients connect
with /Join:127.0.0.1 and receive a savegame); --lobby: host waits in the
lobby, clients join, the host presses Return after --lobby-wait seconds.

--wine runs the client executable(s) under Wine (Windows cross build) for a
cross-platform test (macOS/Linux host <-> Windows client).

PASS if every client joined, nobody reported "Synchronization loss", the sync
logs share at least --min-frames frames and these frames are identical.
Needs permission to bind TCP ports 11111/11112 on localhost.
"""
import argparse, os, random, re, shutil, signal, subprocess, sys, tempfile, time

JOINED = re.compile(r'^(Game joined\.|Spiel beigetreten\.|Netzwerkspiel beigetreten\.)', re.M)
STARTED = re.compile(r'^(Game started\.|Spiel gestartet\.|Game joined\.)', re.M)
LOBBY = re.compile(r'(Lobby|lobby|Awaiting participants|Press \[Enter\])')
SYNCLOSS = re.compile(r'Synchronization loss')
KEYS = ['A', 'D', 'W', 'S', 'D', 'A', 'Q', 'E', 'X']  # keyboard set 1 (see C4Config Controls)
WASD = False  # --wasd: keyboard set 1 as WASD (A/D held, released later)

REG = 'Software\\RedWolf Design\\Clonk 4\\'


def winpath(p):
    return 'Z:' + os.path.abspath(p).replace('/', '\\')


def write_config(cfg, name):
    os.makedirs(cfg, exist_ok=True)
    with open(os.path.join(cfg, 'openplanet.ini'), 'w') as f:
        f.write('[%sGeneral]\nLanguage=US\nDebugMode=1\n\n' % REG)
        f.write('[%sNetwork]\nActive=1\nLocalName=%s\nMasterServerSignUp=0\n' % (REG, name))
        if WASD:
            f.write('\n[%sControls]\nKbd1Layout=1\n' % REG)


def input_script(rng, seconds, start):
    cmds, t = ['wait %d' % int(start * 1000)], start
    while t < seconds - 4:
        if WASD and rng.random() < 0.5:
            k, h = rng.choice(['A', 'D']), rng.uniform(0.1, 1.2)  # walk while held
            cmds += ['keydown %s' % k, 'wait %d' % int(h * 1000), 'keyup %s' % k]
            t += h
        else:
            cmds.append('key %s' % rng.choice(['W', 'S', 'Q', 'E', 'Space', '2'] if WASD else KEYS))
        d = rng.uniform(0.2, 1.5)
        cmds.append('wait %d' % int(d * 1000))
        t += d
    return cmds


class Node:
    def __init__(self, args, idx, exe, wine):
        self.idx, self.exe, self.wine = idx, exe, wine
        self.name = 'Host' if idx == 0 else 'Client%d' % idx
        self.base = os.path.join(args.out, self.name)
        self.data = os.path.join(self.base, 'data')
        self.cfg = os.path.join(self.base, 'cfg')
        self.sync = os.path.join(self.base, 'sync.log')
        self.logpath = os.path.join(self.base, 'run.log')
        self.proc = None

    def prepare(self, args):
        if os.path.exists(self.base):
            shutil.rmtree(self.base)
        os.makedirs(self.base)
        shutil.copytree(args.data, self.data, symlinks=True)
        write_config(self.cfg, self.name)

    def start(self, argv, script, args):
        env = dict(os.environ)
        conv = winpath if self.wine else os.path.abspath
        env.update(OPENPLANET_CONFIG_DIR=conv(self.cfg), OPENPLANET_SYNC_LOG=conv(self.sync),
                   OPENPLANET_SYNC_INTERVAL=str(args.sync_interval),
                   OPENPLANET_SYNC_LAND=str(args.sync_land),
                   OPENPLANET_MENU_SCRIPT=';'.join(script),
                   SDL_VIDEO_DRIVER='dummy', SDL_AUDIO_DRIVER='dummy',
                   OPENPLANET_VIDEO_DRIVER='dummy', OPENPLANET_AUDIO_DRIVER='dummy')
        if args.seed is not None:
            env['OPENPLANET_RANDOM_SEED'] = str(args.seed)
        if getattr(args, 'shots', 0):
            shots = os.path.join(self.base, 'shots'); os.makedirs(shots, exist_ok=True)
            env.update(OPENPLANET_SHOT_DIR=conv(shots), OPENPLANET_SHOT_INTERVAL=str(args.shots))
        env.update(OPENPLANET_WINDOWED='1', OPENPLANET_WINDOW_SIZE='1280x720')
        if args.host_seed is not None and self.idx == 0:
            env['OPENPLANET_RANDOM_SEED'] = str(args.host_seed)
        cmd = [self.exe] + argv
        if self.wine:
            env.setdefault('WINEDEBUG', '-all')
            env['WINEDLLOVERRIDES'] = 'winecoreaudio.drv=d;winealsa.drv=d;winepulse.drv=d;mmdevapi=d'  # never audible
            env['WINEPREFIX'] = args.wineprefix
            cmd = [args.wine_cmd] + cmd
        self.logf = open(self.logpath, 'wb')
        self.proc = subprocess.Popen(cmd, cwd=self.data, env=env, stdout=self.logf, stderr=subprocess.STDOUT)

    def log(self):
        try:
            return open(self.logpath, 'rb').read().decode('cp1252', 'replace')
        except OSError:
            return ''

    def stop(self, timeout):
        if not self.proc:
            return None
        try:
            return self.proc.wait(timeout)
        except subprocess.TimeoutExpired:
            self.proc.send_signal(signal.SIGTERM)
            try:
                return self.proc.wait(10)
            except subprocess.TimeoutExpired:
                self.proc.kill()
                return 'KILL'


def read_sync(path):
    frames = {}
    try:
        for line in open(path):
            parts = line.split()
            if len(parts) > 2 and parts[0] == 'F':
                frames[int(parts[1])] = parts[2:]
    except OSError:
        pass
    return frames


FIELDS = ['R', 'O', 'L', 'X', 'W']


def diff_fields(a, b):
    def split(p):
        d, key = {}, None
        for tok in p:
            if tok in FIELDS:
                key = tok; d[key] = []
            elif key:
                d[key].append(tok)
        return d
    da, db = split(a), split(b)
    return [k for k in FIELDS if da.get(k) != db.get(k) and not ('-' in (da.get(k) or []) or '-' in (db.get(k) or []))]


def compare(host, other):
    common = sorted(set(host) & set(other))
    for f in common:
        if diff_fields(host[f], other[f]):
            return len(common), f, diff_fields(host[f], other[f])
    return len(common), None, None


def wait_for(node, rx, timeout):
    t0 = time.time()
    while time.time() - t0 < timeout:
        if rx.search(node.log()):
            return True
        if node.proc.poll() is not None:
            return False
        time.sleep(0.25)
    return False


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--exe', required=True, help='host executable')
    ap.add_argument('--client-exe', help='client executable (default: --exe)')
    ap.add_argument('--wine', action='store_true', help='run the client executable under Wine')
    ap.add_argument('--wine-cmd', default='wine')
    ap.add_argument('--wineprefix', default=os.path.join(tempfile.gettempdir(), 'opnet-wine'))
    ap.add_argument('--host-wine', action='store_true', help='run the host under Wine as well (--exe is a .exe)')
    ap.add_argument('--data', required=True)
    ap.add_argument('--scenario', default='Easy.c4f\\Goldmine.c4s')
    ap.add_argument('--players', default='Joki.c4p,Twonky.c4p', help='player file per node (cycled)')
    ap.add_argument('--clients', type=int, default=1)
    ap.add_argument('--seconds', type=float, default=40, help='play time of the host')
    ap.add_argument('--lobby', action='store_true')
    ap.add_argument('--lobby-wait', type=float, default=0, help='seconds until the host leaves the lobby')
    ap.add_argument('--lobby-click', action='store_true', help='start the round with the button of the lobby panel (mouse) instead of Return')
    ap.add_argument('--shots', type=int, default=0, help='write a screenshot every N ms to <node>/shots')
    ap.add_argument('--join-timeout', type=float, default=60)
    ap.add_argument('--seed', type=int)
    ap.add_argument('--host-seed', type=int, help='fixed random seed for the host only (e.g. to get a given climate)')
    ap.add_argument('--no-input', action='store_true')
    ap.add_argument('--wasd', action='store_true', help='keyboard set 1 as WASD with held keys (players must use set 1: Control=0)')
    ap.add_argument('--input-seed', type=int, default=1)
    ap.add_argument('--sync-interval', type=int, default=1)
    ap.add_argument('--sync-land', type=int, default=10)
    ap.add_argument('--min-frames', type=int, default=200)
    ap.add_argument('--out', default=os.path.join(tempfile.gettempdir(), 'opnet'))
    args = ap.parse_args()
    global WASD
    WASD = args.wasd
    args.exe = os.path.abspath(args.exe)
    args.client_exe = os.path.abspath(args.client_exe or args.exe)
    args.data = os.path.abspath(args.data)
    args.out = os.path.abspath(args.out)
    players = [p for p in args.players.split(',') if p]
    rng = random.Random(args.input_seed)

    nodes = [Node(args, 0, args.exe, args.host_wine)]
    nodes += [Node(args, i, args.client_exe, args.wine) for i in range(1, args.clients + 1)]
    for n in nodes:
        n.prepare(args)
    print('output in %s' % args.out, flush=True)

    host = nodes[0]
    lobby_wait = args.lobby_wait or (8 + 6 * args.clients) * (2 if args.wine else 1)
    total = args.seconds + (lobby_wait if args.lobby else 0)
    script = [] if args.no_input else input_script(rng, total, 4 + (lobby_wait if args.lobby else 0))
    if args.lobby:
        # centre of "Start round" in a 1280x720 window (port/src/TouchControls.cpp, Layout)
        start = 'click 817 638' if args.lobby_click else 'key Return'
        script = ['wait %d' % int(lobby_wait * 1000), 'shot lobby', 'wait 300', start] + script[1:]
    script += ['wait 3000', 'quit']
    host_argv = [args.scenario, players[0]] + (['/Lobby'] if args.lobby else [])
    t0 = time.time()
    host.start(host_argv, script, args)
    if not wait_for(host, LOBBY if args.lobby else STARTED, args.join_timeout):
        print('FAIL host did not start (see %s)' % host.logpath)
        host.stop(0)
        sys.exit(1)
    print('host up after %.1f s' % (time.time() - t0), flush=True)
    for n in nodes[1:]:
        left = total - (time.time() - t0)
        if args.no_input:
            cscript = ['wait %d' % int(max(left - 4, 3) * 1000), 'quit']
        else:
            cscript = input_script(rng, max(left, 12), 8) + ['quit']  # ends ~4 s before the host
        n.start(['/Join:127.0.0.1', players[n.idx % len(players)]], cscript, args)
        if not args.lobby:
            wait_for(n, JOINED, args.join_timeout)  # one runtime join at a time
        else:
            time.sleep(2)
    for n in nodes[1:]:
        n.stop(total + args.join_timeout)
    rc_host = host.stop(30)
    print('all stopped after %.1f s' % (time.time() - t0), flush=True)

    ok = rc_host in (0, 2)  # C4XRV_Completed, C4XRV_Aborted
    hsync = read_sync(host.sync)
    print('%-8s rc %-5s frames %5d..%-5d %s' % (host.name, rc_host, min(hsync or [0]), max(hsync or [0]),
                                             'SYNC LOSS' if SYNCLOSS.search(host.log()) else ''))
    for n in nodes[1:]:
        log = n.log()
        csync = read_sync(n.sync)
        ncommon, bad, fields = compare(hsync, csync)
        problems = []
        if not (JOINED.search(log) or (args.lobby and STARTED.search(log))):
            problems.append('not joined')
        if n.proc.returncode not in (0, 2):
            problems.append('exit code %s' % n.proc.returncode)
        if SYNCLOSS.search(log):
            problems.append('synchronization loss reported')
        if bad is not None:
            problems.append('state differs from frame %d (%s)' % (bad, ','.join(fields)))
        if ncommon < args.min_frames:
            problems.append('only %d common frames' % ncommon)
        print('%-8s rc %-5s frames %5d..%-5d common %5d  %s' % (
            n.name, n.proc.returncode, min(csync or [0]), max(csync or [0]), ncommon,
            'OK' if not problems else 'FAIL: ' + '; '.join(problems)))
        if bad is not None:
            print('   host  : F %d %s' % (bad, ' '.join(hsync[bad])))
            print('   client: F %d %s' % (bad, ' '.join(csync[bad])))
        ok = ok and not problems
    print('PASS' if ok else 'FAIL')
    sys.exit(0 if ok else 1)


if __name__ == '__main__':
    main()
