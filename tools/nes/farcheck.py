#!/usr/bin/env python3
"""farcheck.py -- no call across the NES game's overlays but through a far
wrapper (tools/nes/far.txt, mkfar.py; FujiBarrage's).

    farcheck.py NAME OBJS... -- NAME OBJS... -- ... -- core OBJS...

An overlay's code is only in its own bank: a symbol it exports (code or
read-only data) may be imported only by its own objects and by far.s.o
(whose wrappers pick the bank). od65 lists each object's imports and
exports. Its variables are in RAM, so anyone's: RAM_OK names them.
"""
import re
import subprocess
import sys


def dump(obj, what):
    out = subprocess.run(["od65", "--dump-" + what, obj], capture_output=True, text=True, check=True).stdout
    return set(re.findall(r'Name:\s+"([^"]+)"', out))


# overlay variables (in RAM, so anyone's), and the core's functions an
# overlay's source holds (a #pragma code-name "CODE": src/menus.c's
# helpers); checkrom.py fails an image where any of these lands in the
# overlay window
RAM_OK = {"_my_name", "_srv_host", "_srv_port", "_srv_table", "_play_auto", "_play_passes",
          "_test_scene", "_test_done", "_test_bar", "_test_cur", "_test_buf", "_test_go",
          "_test_took", "_test_len", "_test_at",
          "_tick", "_pressed", "_tick_dir", "_centre", "_add", "_numstr", "_addnum", "_pad", "_message", "_tap"}

# the sound bank's (bank 6) used from elsewhere: the tables the player
# (src/nes/snd.s: the core's object) reads with that bank in
SND_OK = {"sn_shot", "sn_ui", "tu_melody", "tu_bass", "tu_lo", "tu_hi", "tu_palo", "tu_pahi",
          "tu_lolo", "tu_lohi", "tu_lopalo", "tu_lopahi", "TU_BEATS", "TU_TEMPO", "SN_SHOTS", "SN_SCREENS"}


def main():
    groups, cur = {}, None
    args = sys.argv[1:]
    while args:
        cur, args = args[0], args[1:]
        objs = []
        while args and args[0] != "--":
            objs.append(args[0])
            args = args[1:]
        args = args[1:]
        groups[cur] = objs
    owner = {}
    for g, objs in groups.items():
        if g == "core":
            continue
        for o in objs:
            for s in dump(o, "exports"):
                owner[s] = (g, o)
    bad = []
    for g, objs in groups.items():
        for o in objs:
            if o.endswith("far.s.o"):
                continue
            for s in dump(o, "imports"):
                if s in owner and owner[s][0] != g and s not in RAM_OK and s not in SND_OK:
                    bad.append("%s (%s) uses %s from the %s overlay (%s): add it to far.txt"
                               % (o, g, s, owner[s][0], owner[s][1]))
    for b in sorted(bad):
        print("farcheck: " + b, file=sys.stderr)
    if bad:
        sys.exit(1)


if __name__ == "__main__":
    main()
