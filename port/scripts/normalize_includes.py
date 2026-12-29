#!/usr/bin/env python3
"""One-off: replace Windows/DirectX includes by <Platform.h>, fix case of C headers.
Works on raw bytes (sources are cp1252)."""
import re, sys, pathlib
WIN = {"windows.h","mmsystem.h","ddraw.h","vfw.h","winsock.h","windowsx.h","dinput.h",
       "commctrl.h","dsound.h","commdlg.h","shellapi.h","io.h","direct.h","afxres.h"}
STD = {"math.h":"math.h","stdio.h":"stdio.h","stdlib.h":"stdlib.h","time.h":"time.h",
       "limits.h":"limits.h","string.h":"string.h","memory.h":"string.h",
       "sys\\utime.h":"utime.h","sys\\types.h":"sys/types.h","sys\\stat.h":"sys/stat.h",
       "iostream.h":"iostream"}
pat = re.compile(rb'^([ \t]*#include[ \t]*)[<"]([^>"]+)[>"]', re.M)
for path in sys.argv[1:]:
    p = pathlib.Path(path); data = p.read_bytes(); seen = [False]
    def rep(m):
        name = m.group(2).decode("latin1"); low = name.lower()
        if low in WIN:
            if seen[0]: return b"/* " + m.group(0).strip() + b" (port: via Platform.h) */"
            seen[0] = True; return m.group(1) + b"<Platform.h>"
        if low in STD: return m.group(1) + b"<" + STD[low].encode() + b">"
        if "\\" in name: return m.group(1) + b'"' + name.replace("\\", "/").encode() + b'"'
        return m.group(0)
    new = pat.sub(rep, data)
    if new != data: p.write_bytes(new); print("changed", path)
