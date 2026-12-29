#!/usr/bin/env python3
# OpenPlanet Engine - the program ends on SIGTERM and on the script command "quit" and saves its settings.
# Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
"""quit_test.py --exe build/openplanet --data <copy of the game data> --out DIR

Runs on the dummy video driver unless DISPLAY and SDL_VIDEO_DRIVER are set by the caller."""
import argparse, os, signal, socket, subprocess, sys, time

ap = argparse.ArgumentParser()
ap.add_argument('--exe', required=True); ap.add_argument('--data', required=True); ap.add_argument('--out', required=True)
ap.add_argument('--limit', type=float, default=5.0, help='seconds allowed for the end')
a = ap.parse_args()
exe, data, out = (os.path.abspath(p) for p in (a.exe, a.data, a.out))
empty = os.path.join(out, 'empty'); os.makedirs(empty, exist_ok=True)
GOLD, JOKI = 'Easy.c4f\\Goldmine.c4s', 'Joki.c4p'
fails = 0

def run(name, argv, delay=None, script=None, cwd=data, check=None, env=None):
    global fails
    cfg = os.path.join(out, name); os.makedirs(cfg, exist_ok=True)
    e = dict(os.environ, OPENPLANET_CONFIG_DIR=cfg, OPENPLANET_SHOT_DIR=cfg, OPENPLANET_WINDOWED='1', SDL_AUDIO_DRIVER='dummy', HOME=cfg)
    e.setdefault('SDL_VIDEO_DRIVER', 'dummy'); e.pop('WAYLAND_DISPLAY', None); e.pop('PULSE_SERVER', None); e.update(env or {})
    if script: e['OPENPLANET_MENU_SCRIPT'] = script
    if any('/Join' in x or '/Lobby' in x for x in argv):
        with open(os.path.join(cfg, 'openplanet.ini'), 'w') as f:
            f.write('[Software\\RedWolf Design\\Clonk 4\\General]\nLanguage=US\n[Software\\RedWolf Design\\Clonk 4\\Network]\nActive=1\nLocalName=T\nMasterServerSignUp=0\n')
    log = os.path.join(cfg, 'out.txt')
    with open(log, 'w') as f:
        p = subprocess.Popen([exe] + argv, cwd=cwd, env=e, stdout=f, stderr=f)
        t = time.time()
        if delay is not None:
            time.sleep(delay); t = time.time(); p.send_signal(signal.SIGTERM)
        else: t += sum(int(c.split()[1]) for c in script.split(';') if c.split()[0] == 'wait') / 1000
        try: rc = p.wait(max(0.1, t + a.limit - time.time())); res = 'ok' if rc >= 0 else 'killed by signal %d' % -rc
        except subprocess.TimeoutExpired: p.kill(); p.wait(); res = 'does not end'
    took = time.time() - t
    txt = open(log, errors='replace').read()
    if took < 0.01: res = 'ended before the signal'
    if 'Sanitizer' in txt or 'runtime error' in txt: res = 'sanitizer report'
    if res == 'ok' and check:
        try: ini = open(os.path.join(cfg, 'openplanet.ini'), errors='replace').read()
        except OSError: ini = ''
        if check not in ini: res = 'setting not saved: ' + check
    fails += res != 'ok'
    print('%-4s %-22s %5.2f s  %s' % ('ok' if res == 'ok' else 'FAIL', name, took, '' if res == 'ok' else res + ' ' + log))

for d in (0.05, 0.1, 0.2, 0.4, 1.0): run('menu_term_%s' % d, [], d)
run('menu_quit', [], script='wait 1500; quit', check='Resolution=')
run('nodata_term', [], 1.5, cwd=empty)
run('nodata_quit', [], script='wait 1500; quit', cwd=empty)
for d in (0.05, 0.3, 3.0): run('game_term_%s' % d, [GOLD, JOKI], d, check='Resolution=' if d > 2 else None)
run('game_quit', [GOLD, JOKI], script='wait 3000; quit')
run('editor_term', ['--editor', GOLD], 3.0)
run('editor_quit', ['--editor', GOLD], script='wait 3000; quit')
run('lobby_term', [GOLD, JOKI, '/Lobby'], 3.0)
run('lobby_quit', [GOLD, JOKI, '/Lobby'], script='wait 3000; quit')
s = socket.socket(); s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1); s.bind(('127.0.0.1', 11111)); s.listen(5) # accepts, never answers
run('join_silent_term', ['/Join:127.0.0.1', JOKI], 2.0)
s.close()
run('join_nohost_term', ['/Join:192.0.2.1', JOKI], 2.0)
print('%d failed' % fails); sys.exit(1 if fails else 0)
