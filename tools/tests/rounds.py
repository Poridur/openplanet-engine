#!/usr/bin/env python3
# OpenPlanet Engine - plays rounds to their end in the developer mode.
# Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
"""Starts a scenario in the developer mode (--editor), types script commands
into the console line (menu script of the port) until the round is over, closes
the game (which evaluates it) and prints the log lines and the player files.

Usage:
  rounds.py --exe build/openplanet --data DIR --out DIR --case goldmine
  rounds.py ... --list

Every case returns (scenario, players, steps). Steps: ("cmd", "Script()") types
into the console line, ("wait", ms), ("shot", name), ("menu", "File", "Close"),
("answer", path) answers the next file dialog, ("raw", "menu script line").
A scenario can be changed beforehand with unpack_scenario / edit_file in a
prepare function. Pictures go to <out>/<case>/shots, the log is printed.
"""
import argparse, os, re, shutil, subprocess, sys, zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import smoke_scenarios as S

SIZE = (1280, 800)
LINE = (385, 744)                      # console line at 1280x800
MENU = {'File': 25, 'Components': 100, 'Player': 173, 'Viewport': 243, 'Windows': 316}
FILE_ITEMS = {'Open': 37, 'OpenPlayers': 57, 'SaveScenario': 83, 'SaveScenarioAs': 103,
              'SaveGame': 123, 'SaveGameAs': 143, 'Close': 169, 'Quit': 195}


def read_player(path):
    raw = open(path, 'rb').read()
    for name, child, blob in S._parse_group(zlib.decompress(b'\x1f\x8b' + raw[2:], 31)):
        if name == 'Player.txt':
            return blob.decode('cp1252', 'replace')
    return ''


def _dump(blob, dest):
    os.makedirs(dest, exist_ok=True)
    for name, child, b in S._parse_group(blob):
        if child: _dump(b, os.path.join(dest, name))
        else: open(os.path.join(dest, name), 'wb').write(b)


def unpack_scenario(data, scenario, dest):
    """Writes a scenario of a (nested) group as an open folder; the engine reads folders like packed groups."""
    parts = scenario.split('\\')
    raw = open(os.path.join(data, parts[0]), 'rb').read()
    blob = zlib.decompress(b'\x1f\x8b' + raw[2:], 31)
    for p in parts[1:]:
        blob = [b for n, c, b in S._parse_group(blob) if n == p][0]
    _dump(blob, dest)


def edit_file(path, old, new):
    t = open(path, 'rb').read()
    assert old.encode() in t, old
    open(path, 'wb').write(t.replace(old.encode(), new.encode()))


def patch_objects(data, entry, old, new):
    """Replaces Objects.c4d by an open folder with one script text changed (entry: path inside the group)."""
    raw = open(data + '/Objects.c4d', 'rb').read()
    os.remove(data + '/Objects.c4d')
    _dump(zlib.decompress(b'\x1f\x8b' + raw[2:], 31), data + '/Objects.c4d')
    edit_file(data + '/Objects.c4d/' + entry, old, new)


def script_lines(steps):
    out = []
    for st in steps:
        k = st[0]
        if k == 'cmd':
            out += ['click %d %d' % LINE, 'text ' + st[1], 'key Return', 'wait %d' % (st[2] if len(st) > 2 else 800)]
        elif k == 'wait': out.append('wait %d' % st[1])
        elif k == 'shot': out.append('shot ' + st[1])
        elif k == 'menu': out += ['click %d 11' % MENU[st[1]], 'wait 300', 'click 60 %d' % FILE_ITEMS[st[2]], 'wait 1200']
        elif k == 'answer': out.append('fileanswer ' + st[1])
        elif k == 'raw': out.append(st[1])
    return out + ['wait 500', 'quit']


def run_case(args, name, scenario, players, steps, prepare=None):
    base = os.path.join(args.out, name)
    shutil.rmtree(base, ignore_errors=True)
    os.makedirs(base + '/cfg'); os.makedirs(base + '/shots')
    data = base + '/data'
    shutil.copytree(args.data, data)
    for p in players:
        shutil.copy(os.path.join(args.players, p), data)
    if prepare: prepare(data)
    open(base + '/s.txt', 'w').write('\n'.join(script_lines(steps)) + '\n')
    env = dict(os.environ, OPENPLANET_CONFIG_DIR=base + '/cfg', OPENPLANET_SHOT_DIR=base + '/shots',
               OPENPLANET_MENU_SCRIPT='@' + base + '/s.txt', OPENPLANET_WINDOW_SIZE='%dx%d' % SIZE,
               SDL_AUDIO_DRIVER='dummy', OPENPLANET_WINDOWED='1')
    env.pop('WAYLAND_DISPLAY', None); env.pop('PULSE_SERVER', None)
    if scenario.startswith('!'): cmd = [args.exe, scenario[1:]] + players        # the round as a player sees it
    else: cmd = [args.exe, '--editor', scenario] + players
    r = subprocess.run(cmd, cwd=data, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=args.timeout)
    log = open(base + '/cfg/Clonk4.log', errors='replace').read() if os.path.exists(base + '/cfg/Clonk4.log') else ''
    return base, data, r.returncode, log, r.stdout.decode(errors='replace')


CASES = {}
def case(f): CASES[f.__name__] = f; return f


def probe(tag):
    return ('cmd', 'Log(Format("%s gold %%d mat %%d", ObjectCount(GOLD), GetMaterialCount(Material("Gold"))))' % tag)


@case
def goldmine(a, data=None):
    """gold goal: nuggets gone and few gold in the landscape; the limit is raised so the landscape counts as cleared"""
    def prep(d):
        patch_objects(d, 'Goals.c4d/Goldmine.c4d/Script.c', 'LessThan(Var(0),150)', 'LessThan(Var(0),99999)')
    run = ('Easy.c4f\\Goldmine.c4s', ['Joki.c4p'], [
        ('wait', 5000), probe('T1')] + [('cmd', 'RemoveObject(FindObject(GOLD))', 250)] * 40 + [
        probe('T2'), ('wait', 3000), probe('T3'), ('shot', 'end'), ('menu', 'File', 'Close')], prep)
    return [run, run]


def log(tag, expr, fmt='%d'):
    return ('cmd', 'Log(Format("%s %s", %s))' % (tag, fmt, expr))


@case
def melee(a):
    """melee: the last player standing wins; Twonky is eliminated"""
    return ('Easy.c4f\\Melee.c4s', ['Joki.c4p', 'Twonky.c4p'], [
        ('wait', 9000), log('P', 'GetPlayerCount()'), log('L1', 'Local(1,FindObject(MELE))'), log('L0', 'Local(0,FindObject(MELE))'),
        ('cmd', 'EliminatePlayer(1)', 1500), log('L1', 'Local(1,FindObject(MELE))'), ('wait', 9000),
        ('shot', 'end'), ('menu', 'File', 'Close')])


@case
def village(a):
    """settlement: CreateObjects HUT3=4 TWR2=3 CST2=1 each at full size; the goal comes with the last one"""
    mk = lambda i, n: [('cmd', 'CreateObject(%s,%d,%d,0)' % (i, 40 + 60 * k, 100), 400) for k in range(n)]
    return ('Missions.c4f\\Village.c4s', ['Joki.c4p'], [('wait', 4000)] + mk('HUT3', 4) + mk('TWR2', 3) + [
        ('wait', 2500), log('T1 over?', 'ObjectCount(CST2)'), ] + mk('CST2', 1) + [
        ('wait', 2500), ('shot', 'end'), ('menu', 'File', 'Close')])


@case
def treasure(a):
    """find the three holy skulls: ClearObjects _SKL=0; the first two leave the round open"""
    rm = ('cmd', 'RemoveObject(FindObject(_SKL))', 2500)
    return ('Missions.c4f\\Treasure.c4s', ['Joki.c4p'], [
        ('wait', 4000), log('T0 skulls', 'ObjectCount(_SKL)'), rm, rm, log('T2 skulls', 'ObjectCount(_SKL)'),
        ('wait', 2500), rm, ('wait', 2500), ('shot', 'end'), ('menu', 'File', 'Close')])


@case
def knights(a):
    """Knights: no goal in the single player round; the round ends when the only crew member is eliminated"""
    return ('Knights.c4f\\Dunkelfels.c4s', ['Joki.c4p'], [
        ('wait', 5000), log('K crew', 'GetCrewCount(0)'), ('cmd', 'EliminatePlayer(0)', 3000),
        ('shot', 'end'), ('menu', 'File', 'Close')])


@case
def savegame(a):
    """save a running round and resume it: wealth, crew position and nuggets must be the same"""
    state = [log('S wealth', 'GetWealth(0)'), log('S crewx', 'GetX(GetCrew(0))'), log('S crewy', 'GetY(GetCrew(0))'),
             log('S gold', 'ObjectCount(GOLD)'), log('S objects', 'ObjectCount()'), log('S plrs', 'GetPlayerCount()')]
    def prep(d):
        src = d.replace('savegame-2', 'savegame-1')
        shutil.copytree(src + '/Saved.c4s', d + '/Saved.c4s') if os.path.isdir(src + '/Saved.c4s') else shutil.copy(src + '/Saved.c4s', d)
    first = ('Easy.c4f\\Goldmine.c4s', ['Joki.c4p'], [
        ('wait', 5000), ('cmd', 'SetWealth(0,777)')] + [('cmd', 'RemoveObject(FindObject(GOLD))', 250)] * 3 + state + [
        ('answer', 'Saved.c4s'), ('menu', 'File', 'SaveGameAs'), ('wait', 1500), ('shot', 'saved'), ('menu', 'File', 'Close')])
    second = ('Saved.c4s', [], [('wait', 3000)] + state + [('wait', 2000), ('shot', 'resumed'), ('menu', 'File', 'Close')], prep)
    return [first, second]


@case
def holdscreen(a):
    """the round as a player sees it: the goal ends the round, the message waits for a key, the key evaluates"""
    def prep(d):
        patch_objects(d, 'Goals.c4d/Goldmine.c4d/Script.c', 'if (AllGoalsFulfilled()) GameOver();', 'GameOver();')
    return ('!Easy.c4f\\Goldmine.c4s', ['Joki.c4p'], [
        ('wait', 10000), ('shot', 'hold'), ('wait', 3000), ('shot', 'hold2'), ('raw', 'key Return'), ('wait', 2000), ('shot', 'after')], prep)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--exe', required=True); ap.add_argument('--data', required=True)
    ap.add_argument('--players', default=None); ap.add_argument('--out', required=True)
    ap.add_argument('--case'); ap.add_argument('--list', action='store_true')
    ap.add_argument('--timeout', type=int, default=300)
    a = ap.parse_args()
    a.players = a.players or a.data
    if a.list:
        print('\n'.join(CASES)); return
    r = CASES[a.case](a)
    runs = r if isinstance(r, list) else [r]
    carry = None                       # player files of the run before: the same players play on
    for i, run in enumerate(runs):
        scen, players, steps = run[:3]
        if carry: a.players = carry
        base, data, rc, log, out = run_case(a, '%s-%d' % (a.case, i + 1), scen, players, steps, run[3] if len(run) > 3 else None)
        print('=== run %d rc %s' % (i + 1, rc)); print('\n'.join(l for l in log.splitlines()[12:] if l.strip()))
        carry = base + '/players'
        shutil.rmtree(carry, ignore_errors=True); os.makedirs(carry)
        for p in players:
            if os.path.exists(os.path.join(data, p)):
                shutil.copy(os.path.join(data, p), carry)
                print('---', p); print(read_player(os.path.join(data, p)))
        if len(runs) > 1 and i + 1 < len(runs) and 'Saved' in ''.join(map(str, steps)):
            pass


if __name__ == '__main__':
    main()
