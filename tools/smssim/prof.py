#!/usr/bin/env python3
"""prof.py HIST MAP [N] -- smsrun's hist (cycles at each PC) by the symbol
before it: the N (25) that took the most."""
import re
import sys

syms = []
for line in open(sys.argv[2]):
    hit = re.match(r"(\S+)\s+= \$([0-9A-F]+) ; (addr|const)", line)
    if hit and hit.group(3) == "addr" and int(hit.group(2), 16) < 0x8000:
        syms.append((int(hit.group(2), 16), hit.group(1)))
syms.sort()
total, took = 0, {}
spot = 0
for line in open(sys.argv[1]):
    place, bank, cyc = line.split()
    place, cyc = int(place, 16), int(cyc)
    while spot + 1 < len(syms) and syms[spot + 1][0] <= place:
        spot += 1
    took[syms[spot][1]] = took.get(syms[spot][1], 0) + cyc
    total += cyc
for name, cyc in sorted(took.items(), key=lambda one: -one[1])[:int(sys.argv[3]) if len(sys.argv) > 3 else 25]:
    print("%6.2f%% %9d  %s" % (100 * cyc / total, cyc, name))
