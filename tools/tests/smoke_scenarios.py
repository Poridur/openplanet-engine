#!/usr/bin/env python3
# OpenPlanet Engine - headless smoke test of all scenarios.
# Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
"""Start every scenario of a game data directory headless for a few seconds
and print an OK/FAIL table.

Usage:
  smoke_scenarios.py --exe build-asan/openplanet --data game/ClonkPlanet
                     [--seconds 20] [--player Joki.c4p[,Twonky.c4p]] [--jobs 4]
                     [--filter Goldmine] [--out DIR] [--keep]

Each run gets its own config and screenshot directory below --out
(default: $TMPDIR/opsmoke). A run is OK if the engine is still running when
the time is up, shuts down cleanly (exit within --exit-timeout after SIGTERM,
"Engine shut down." in the log), produced screenshots during the whole run
(no main loop hang) and the log has no sanitizer report, no script error
and no engine error message. A game over during the run is a WARN (random
start positions can kill the idle crew). Screenshots stay in <out>/<scenario>/shots for
visual inspection.
"""
import argparse, os, re, shutil, signal, subprocess, sys, tempfile, time, zlib, struct
from concurrent.futures import ThreadPoolExecutor

# --- C4Group reading (see tools/c4group_extract.py) -------------------------

def _unscramble(b):
    b = bytearray(b)
    for i in range(0, len(b) - 2, 3):
        b[i], b[i + 2] = b[i + 2], b[i]
    return bytes(x ^ 237 for x in b)

def _parse_group(data):
    """(name, is_child, blob) of an unpacked C4Group (scrambled header,
    316-byte entry cores, file data in entry order)."""
    head = _unscramble(data[:204])
    count = struct.unpack_from('<i', head, 36)[0]
    cores, pos = [], 204
    for _ in range(count):
        core = data[pos:pos + 316]; pos += 316
        child, size = struct.unpack_from('<ii', core, 264)
        cores.append((core[:257].split(b'\0')[0].decode('cp1252'), child, size))
    out = []
    for name, child, size in cores:
        out.append((name, child, data[pos:pos + size])); pos += size
    return out

def _group_scenarios(data, prefix):
    out = []
    for name, child, blob in _parse_group(data):
        low = name.lower()
        if low.endswith('.c4s'):
            out.append(prefix + name)
        elif low.endswith('.c4f') and child:
            out += _group_scenarios(blob, prefix + name + '\\')
    return out

def find_scenarios(data):
    """All scenarios below data: top level *.c4s and *.c4s in (nested) *.c4f."""
    out = []
    for name in sorted(os.listdir(data)):
        low, path = name.lower(), os.path.join(data, name)
        if low.endswith('.c4s'):
            out.append(name)
        elif low.endswith('.c4f') and os.path.isfile(path):
            raw = open(path, 'rb').read()
            if raw[:2] == b'\x1e\x8c':
                out += _group_scenarios(zlib.decompress(b'\x1f\x8b' + raw[2:], 31), name + '\\')
    return out

# --- log analysis ------------------------------------------------------------

# engine messages IDS_PRC_START / IDS_PRC_DEINIT in US and DE
STARTED = re.compile(r'^(Game started\.|Spiel gestartet\.)', re.M)
SHUTDOWN = re.compile(r'^(Engine shut down\.|Engine heruntergefahren\.)', re.M)
# IDS_PRC_GAMEOVER: not an engine fault (random start position, crew died), reported as WARN
# IDS_PRC_TOOMANYPLRS: scenario for fewer players, repeated with as many as allowed
TOOMANY = re.compile(r'(?:maximum of|auf maximal) (\d+) (?:players|Spieler)')
GAMEOVER = re.compile(r'^(Game over\.|Runde beendet\.)', re.M)

PATTERNS = [
    (re.compile(r'ERROR: AddressSanitizer: ([\w-]+)'), 'ASan {0}'),
    (re.compile(r'(\S+:\d+:\d+): runtime error: (.*)'), 'UBSan {0}: {1}'),
    (re.compile(r'ERROR: LeakSanitizer'), 'LSan leak'),
    (re.compile(r'^(.*(?:[Ss]cript ?error|[Ss]kriptfehler).*)$', re.M), 'script: {0}'),
    (re.compile(r'^(.*(?:Fehler|[Ee]rror|failed|fehlgeschlagen|nicht gefunden|not found|[Uu]ndefined|[Uu]nbekannt|[Uu]nknown).*)$', re.M), 'log: {0}'),
]

def analyse(log):
    reasons = []
    for rx, fmt in PATTERNS:
        for m in rx.finditer(log):
            r = fmt.format(*[g.strip() for g in m.groups()])
            if r not in reasons:
                reasons.append(r)
    return reasons

# --- run ---------------------------------------------------------------------

def safe_name(scen):
    return re.sub(r'[^\w.-]+', '_', scen)

def run_one(args, scen, players=None):
    names = players or [p for p in args.player.split(',') if p]
    base = os.path.join(args.out, safe_name(scen))
    cfg, shots = os.path.join(base, 'cfg'), os.path.join(base, 'shots')
    for d in (cfg, shots):
        os.makedirs(d, exist_ok=True)
        for f in os.listdir(d):
            p = os.path.join(d, f)
            if os.path.isfile(p):
                os.remove(p)
    env = dict(os.environ)
    env.update(OPENPLANET_CONFIG_DIR=cfg, OPENPLANET_SHOT_DIR=shots,
               SDL_VIDEO_DRIVER='dummy', SDL_AUDIO_DRIVER='dummy',
                   OPENPLANET_VIDEO_DRIVER='dummy', OPENPLANET_AUDIO_DRIVER='dummy',
               ASAN_OPTIONS=env.get('ASAN_OPTIONS', 'halt_on_error=1:detect_leaks=0'),
               UBSAN_OPTIONS=env.get('UBSAN_OPTIONS', 'print_stacktrace=1'))
    # players are copied: the engine writes results (rounds, crew) back into the
    # player file after a game over - the game data must stay untouched
    players = []
    for plr in names:
        dst = os.path.join(base, os.path.basename(plr))
        shutil.copyfile(os.path.join(args.data, plr), dst)
        players.append(dst)
    cmd = [args.exe, scen] + players
    logpath = os.path.join(base, 'run.log')
    t0 = time.time()
    with open(logpath, 'wb') as logf:
        p = subprocess.Popen(cmd, cwd=args.data, env=env, stdout=logf, stderr=subprocess.STDOUT)
        try:
            rc = p.wait(args.seconds)
            alive = False
        except subprocess.TimeoutExpired:
            alive = True
            p.send_signal(signal.SIGTERM)
            t1 = time.time()
            try:
                rc = p.wait(args.exit_timeout)
            except subprocess.TimeoutExpired:
                p.kill(); rc = p.wait()
                rc = 'KILL'
            exit_secs = time.time() - t1
    runtime = time.time() - t0
    log = open(logpath, 'rb').read().decode('cp1252', 'replace')
    m = TOOMANY.search(log)
    if m and 0 < int(m.group(1)) < len(names):
        return run_one(args, scen, names[:int(m.group(1))])
    reasons = []
    if not alive:
        reasons.append('exited after %.1f s (rc %s)' % (runtime, rc))
    elif rc == 'KILL':
        reasons.append('no exit within %d s after SIGTERM' % args.exit_timeout)
    else:
        if exit_secs > 3:
            reasons.append('slow exit %.1f s' % exit_secs)
        if rc not in (0, 2):  # C4XRV_Completed, C4XRV_Aborted (quit by SIGTERM)
            reasons.append('exit code %s' % rc)
    if not re.search(STARTED, log):
        reasons.append('game not started')
    if alive and rc != 'KILL' and not re.search(SHUTDOWN, log):
        reasons.append('no clean shutdown')
    nshots = len([f for f in os.listdir(shots) if f.endswith('.png')])
    expect = int(min(runtime, args.seconds) * 1000 / args.shot_interval)
    if alive and nshots < expect // 2:
        reasons.append('only %d/%d screenshots (hang?)' % (nshots, expect))
    reasons += analyse(log)
    warnings = ['game over during the run'] if GAMEOVER.search(log) else []
    if not args.keep and not reasons and not warnings:
        for f in sorted(os.listdir(shots))[:-1]:  # keep the last one
            os.remove(os.path.join(shots, f))
    return scen, reasons, warnings

def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--exe', required=True)
    ap.add_argument('--data', required=True)
    ap.add_argument('--seconds', type=float, default=20)
    ap.add_argument('--exit-timeout', type=float, default=15)
    ap.add_argument('--player', default='Joki.c4p', help='comma separated player files')
    ap.add_argument('--jobs', type=int, default=2)
    ap.add_argument('--filter', default='')
    ap.add_argument('--out', default=os.path.join(tempfile.gettempdir(), 'opsmoke'))
    ap.add_argument('--shot-interval', type=int, default=2000)
    ap.add_argument('--keep', action='store_true', help='keep all screenshots of OK runs')
    args = ap.parse_args()
    args.exe = os.path.abspath(args.exe)
    args.data = os.path.abspath(args.data)
    args.out = os.path.abspath(args.out)
    os.environ['OPENPLANET_SHOT_INTERVAL'] = str(args.shot_interval)
    scens = [s for s in find_scenarios(args.data) if args.filter.lower() in s.lower()]
    if not scens:
        sys.exit('no scenarios found')
    print('%d scenarios, %g s each, %d parallel, output in %s' % (len(scens), args.seconds, args.jobs, args.out), flush=True)
    results = []
    with ThreadPoolExecutor(args.jobs) as ex:
        for scen, reasons, warnings in ex.map(lambda s: run_one(args, s), scens):
            status = 'FAIL' if reasons else 'WARN' if warnings else 'OK'
            results.append((scen, status, reasons or warnings))
            print('  %-4s %s%s' % (status, scen, ' - ' + (reasons or warnings)[0] if status != 'OK' else ''), flush=True)
    w = max(len(s) for s, _, _ in results)
    print('\n%-*s  Result  Reason' % (w, 'Scenario'))
    print('-' * (w + 40))
    for scen, status, why in results:
        print('%-*s  %-6s  %s' % (w, scen, status, '; '.join(why[:4])))
    count = lambda st: sum(1 for _, s, _ in results if s == st)
    nfail = count('FAIL')
    print('\n%d OK, %d WARN, %d FAIL' % (count('OK'), count('WARN'), nfail))
    sys.exit(1 if nfail else 0)

if __name__ == '__main__':
    main()
