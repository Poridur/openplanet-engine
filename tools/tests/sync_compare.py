#!/usr/bin/env python3
# OpenPlanet Engine - cross-platform determinism check without network.
# Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
"""Run scenarios with a fixed random seed and no input on two executables
(e.g. the native build and the Windows build under Wine) and compare the
per-frame state checksums (OPENPLANET_SYNC_LOG, port/src/SyncLog.cpp).
A lockstep network game between these platforms can only stay in sync if
both runs produce identical lines for every frame.

Usage:
  sync_compare.py --exe-a build/openplanet --exe-b build-win/openplanet.exe --wine-b
                  --data game/ClonkPlanet [--filter Goldmine] [--seconds 30]
                  [--seed 4711] [--jobs 3] [--out DIR]

Needs no network permissions (network is off). Player: --player (default
Joki.c4p, copied per run). Prints the first differing frame per scenario.
"""
import argparse, os, shutil, subprocess, sys, tempfile, time
from concurrent.futures import ThreadPoolExecutor

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from smoke_scenarios import find_scenarios, safe_name  # noqa: E402
from net_play import read_sync, diff_fields, winpath  # noqa: E402


def run(args, exe, wine, scen, tag):
    base = os.path.join(args.out, safe_name(scen), tag)
    if os.path.exists(base):
        shutil.rmtree(base)
    cfg = os.path.join(base, 'cfg')
    os.makedirs(cfg)
    with open(os.path.join(cfg, 'openplanet.ini'), 'w') as f:
        f.write('[Software\\RedWolf Design\\Clonk 4\\General]\nLanguage=US\n')
    plr = os.path.join(base, os.path.basename(args.player))
    shutil.copyfile(os.path.join(args.data, args.player), plr)
    sync = os.path.join(base, 'sync.log')
    conv = winpath if wine else os.path.abspath
    env = dict(os.environ)
    env.update(OPENPLANET_CONFIG_DIR=conv(cfg), OPENPLANET_SYNC_LOG=conv(sync),
               OPENPLANET_SYNC_LAND=str(args.sync_land), OPENPLANET_RANDOM_SEED=str(args.seed),
               OPENPLANET_MENU_SCRIPT='wait %d; quit' % int(args.seconds * 1000),
               SDL_VIDEO_DRIVER='dummy', SDL_AUDIO_DRIVER='dummy',
                   OPENPLANET_VIDEO_DRIVER='dummy', OPENPLANET_AUDIO_DRIVER='dummy')
    cmd = [exe, scen, conv(plr)]
    if wine:
        env.setdefault('WINEDEBUG', '-all')
        env['WINEDLLOVERRIDES'] = 'winecoreaudio.drv=d;winealsa.drv=d;winepulse.drv=d;mmdevapi=d'  # never audible
        env['WINEPREFIX'] = args.wineprefix
        cmd = ['wine'] + cmd
    with open(os.path.join(base, 'run.log'), 'wb') as logf:
        p = subprocess.Popen(cmd, cwd=args.data, env=env, stdout=logf, stderr=subprocess.STDOUT)
        try:
            p.wait(args.seconds + 60)
        except subprocess.TimeoutExpired:
            p.kill(); p.wait()
    return read_sync(sync)


def one(args, scen):
    a = run(args, args.exe_a, args.wine_a, scen, 'a')
    b = run(args, args.exe_b, args.wine_b, scen, 'b')
    common = sorted(set(a) & set(b))
    for f in common:
        d = diff_fields(a[f], b[f])
        if d:
            return scen, len(common), f, d, ' '.join(a[f]), ' '.join(b[f])
    return scen, len(common), None, None, None, None


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--exe-a', required=True)
    ap.add_argument('--exe-b', required=True)
    ap.add_argument('--wine-a', action='store_true')
    ap.add_argument('--wine-b', action='store_true')
    ap.add_argument('--wineprefix', default=os.path.join(tempfile.gettempdir(), 'opnet-wine'))
    ap.add_argument('--data', required=True)
    ap.add_argument('--player', default='Joki.c4p')
    ap.add_argument('--filter', default='')
    ap.add_argument('--seconds', type=float, default=30)
    ap.add_argument('--seed', type=int, default=4711)
    ap.add_argument('--sync-land', type=int, default=5)
    ap.add_argument('--jobs', type=int, default=3)
    ap.add_argument('--min-frames', type=int, default=100)
    ap.add_argument('--out', default=os.path.join(tempfile.gettempdir(), 'opsync'))
    args = ap.parse_args()
    args.exe_a, args.exe_b = os.path.abspath(args.exe_a), os.path.abspath(args.exe_b)
    args.data = os.path.abspath(args.data)
    args.out = os.path.abspath(args.out)
    scens = [s for s in find_scenarios(args.data) if args.filter.lower() in s.lower()]
    if not scens:
        sys.exit('no scenarios found')
    print('%d scenarios, %g s, seed %d, output in %s' % (len(scens), args.seconds, args.seed, args.out), flush=True)
    nfail = 0
    with ThreadPoolExecutor(args.jobs) as ex:
        for scen, n, bad, fields, la, lb in ex.map(lambda s: one(args, s), scens):
            if bad is None and n >= args.min_frames:
                print('  OK   %-45s %5d frames' % (scen, n), flush=True)
                continue
            nfail += 1
            if bad is None:
                print('  FAIL %-45s only %d common frames' % (scen, n), flush=True)
            else:
                print('  FAIL %-45s frame %d differs (%s) of %d' % (scen, bad, ','.join(fields), n), flush=True)
                print('       a: %s\n       b: %s' % (la, lb), flush=True)
    print('%d of %d scenarios differ' % (nfail, len(scens)))
    sys.exit(1 if nfail else 0)


if __name__ == '__main__':
    main()
