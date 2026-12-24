#!/usr/bin/env python3
"""memcheck.py BUILDDIR -- each DOS program's memory (from wlink's maps):
code, DGROUP (data, bss, stack) and what it needs to load; fails a program
whose DGROUP is past 64K, and a GOLFJR too big for a 128K PCjr: its
sixteen colours take the 32K from 96K up, and with DOS 2.1 and FUJINET.SYS
loaded a program begins near 38K (measured in tools/dosrig: the PSP at
paragraph 95Fh), which leaves it JR_MAX bytes. Past that GOLFJR would only
hand such a PCjr to GOLF. (A test build may be bigger: it is only told.)"""
import os
import re
import sys

def sizes(path):
    """the map's segment sizes by class, and the memory needed"""
    text = open(path, errors="replace").read()
    code = data = 0
    for m in re.finditer(r"^(\S+)\s+(\S+)\s+(\S+)\s+([0-9a-f]{4}):([0-9a-f]{4})\s+([0-9a-f]+)\s*$", text, re.M):
        seg, cls, grp, _, _, size = m.groups()
        n = int(size, 16)
        if cls.upper() == "CODE":
            code += n
        else:
            data += n
    need = re.search(r"Memory size:\s+([0-9a-f]+)", text)
    return code, data, int(need.group(1), 16) if need else 0

JR_MAX = (0x1800 - 0x95F - 0x10) * 16 - 1024    # (a K to spare: another DOS, a longer environment)

bad = 0
d = sys.argv[1]
for name in ("golf", "golfjr", "golfvga"):
    m = os.path.join(d, name + ".map")
    if not os.path.exists(m):
        continue
    code, data, need = sizes(m)
    flag = ""
    if data > 0x10000:
        flag = "  DGROUP OVER 64K"
        bad = 1
    if name == "golfjr" and need > JR_MAX:
        flag += "  %d OVER A 128K PCjr'S ROOM (%d)" % (need - JR_MAX, JR_MAX)
        if os.path.basename(os.path.normpath(d)) == "msdos":
            bad = 1
    print("%-8s code %6d  data %6d  load %6d%s" % (name.upper(), code, data, need, flag))
sys.exit(bad)
