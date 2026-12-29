#!/usr/bin/env python3
# OpenPlanet Engine - C4Script functions with unusual arguments, endless recursion, menu texts.
# Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
"""script_test.py --exe build/openplanet --data <copy of the game data> --out DIR

Writes a small scenario (as a folder) with a test script, starts it without a display and reads the log."""
import argparse, os, shutil, signal, subprocess, sys, time
ap = argparse.ArgumentParser()
for o in ('--exe', '--data', '--out'): ap.add_argument(o, required=True)
a = ap.parse_args(); exe, data, out = (os.path.abspath(p) for p in (a.exe, a.data, a.out))

CHECKS = [  # name, expression, expected value
    ('div', 'Div(Sub(-2147483647,1),-1)', -2147483648), ('mod', 'Mod(Sub(-2147483647,1),-1)', 0),
    ('div2', 'Div(-7,2)', -3), ('div0', 'Div(5,0)', 0), ('sqrt', 'Sqrt(-4)', 0), ('sqrt2', 'Sqrt(17)', 4),
    ('minus', 'Sum(-,1)', 1), ('bigint', 'Sum(4294967297,0)', 1),
    ('vertex', 'Equal(GetVertex(-5,0,Object(Global(0))),GetVertex(0,0,Object(Global(0))))', 1),
    ('container', 'Equal(GetX(AnyContainer()),0)', 1),
    ('findany', 'Not(FindObject(CLNK,0,0,0,0,0,0,0,AnyContainer()))', 1),
    ('findno', 'Not(Not(FindObject(CLNK,0,0,0,0,0,0,0,NoContainer())))', 1),
    ('volcano', 'DrawVolcanoBranch(999,10,50,10,10,4)', 0),
    ('format', 'SEqual(Format("%05d|%s|%i|%q",42,"ab",ROCK),"00042|ab|ROCK|%q")', 1),
    ('nest200', 'GameCall("Count",200)', 200),
    ('menu', 'MenuTest(Object(Global(0)))', 1), ('grab', 'GrabTest(Object(Global(0)))', 1),
    ('shift', 'ShiftContents(Object(Global(0)))', 1)]
script = '''#strict
Deep: Deep(Sum(Par(0),1)); return(1);
Wide: Wide(1); Wide(2); return(1);
Fine: return(Sum(Par(0),1));
Count: if(Equal(Par(0),0)) return(0); return(Sum(1,Count(Sub(Par(0),1))));
MenuTest:
  CreateMenu(CLNK,Par(0),Par(0),0,"%s%s%n%d");
  AddMenuItem("%s %s 100%% %d %n","Foo(%d%s%n,100%%)",ROCK,Par(0));
  AddMenuItem("%s","Bar",ROCK,Par(0),0,0,"%s%n");
  return(1);
GrabTest:
  SetLocal(0,CreateContents(ROCK,Par(0)),Par(0)); CreateContents(GOLD,Par(0));
  return(ObjectCall(Par(0),"GrabSelf"));
Initialize:
  SetGlobal(0,ObjectNumber(CreateObject(CLNK,50,50,-1)));
''' + ''.join('  Log("check %s = %%d",%s);\n' % (n, e.replace('MenuTest(', 'GameCall("MenuTest",').replace('GrabTest(', 'GameCall("GrabTest",')) for n, e, _ in CHECKS) + '  ScriptGo(1); return(1);\n'
# each endless recursion aborts its whole call from the engine, the next call works again
script += 'Script0: Deep(1);\nScript1: Wide(1);\nScript2: Log("check after = %d",Fine(7)); Log("check end = 1"); return(1);\n'
script = script.replace('#strict\n', '').replace('  return(ObjectCall(Par(0),"GrabSelf"));', '  return(1);')

scen = os.path.join(out, 'data', 'ScriptTest.c4s'); shutil.rmtree(out, ignore_errors=True); shutil.copytree(data, os.path.join(out, 'data')); os.makedirs(scen)
open(os.path.join(scen, 'Scenario.txt'), 'w', newline='\r\n').write('[Head]\nIcon=1\nTitle=Script test\nVersion=4,6\nMaxPlayer=1\n\n[Definitions]\nDefinition1=Objects.c4d\n\n[Player1]\nCrew=CLNK=1\n\n[Landscape]\nMapWidth=60\nMapHeight=40\n')
open(os.path.join(scen, 'Script.c'), 'w', newline='\r\n').write(script)
env = dict(os.environ, SDL_VIDEO_DRIVER='dummy', SDL_AUDIO_DRIVER='dummy', OPENPLANET_CONFIG_DIR=os.path.join(out, 'cfg'), OPENPLANET_WINDOWED='1')
log = os.path.join(out, 'log.txt')
with open(log, 'w') as f:
    p = subprocess.Popen([exe, 'ScriptTest.c4s', 'Joki.c4p'], cwd=os.path.join(out, 'data'), env=env, stdout=f, stderr=f)
    end = time.time() + 60
    while time.time() < end and p.poll() is None and 'check end' not in open(log, errors='replace').read(): time.sleep(0.2)
    time.sleep(2)
    if p.poll() is None: p.send_signal(signal.SIGTERM)
    try: rc = p.wait(20)
    except subprocess.TimeoutExpired: p.kill(); rc = 'hang'
txt = open(log, errors='replace').read(); fails = 0
got = dict(l[6:].split(' = ') for l in txt.splitlines() if l.startswith('check '))
for n, e, want in CHECKS:
    ok = got.get(n) == str(want); fails += not ok
    if not ok: print('FAIL %s: %s = %s, expected %d' % (n, e, got.get(n), want))
if got.get('after') != '8' or txt.count('Too many nested calls') != 2: fails += 1; print('FAIL recursion')
if rc not in (0, 2) or 'Sanitizer' in txt or 'runtime error' in txt or got.get('end') != '1': fails += 1; print('FAIL end of the program: %s, see %s' % (rc, log))
print('%d checks, %d failed' % (len(CHECKS), fails)); sys.exit(1 if fails else 0)
