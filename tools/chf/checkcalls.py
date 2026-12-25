#!/usr/bin/env python3
"""checkcalls.py -- the paging rules, from the sources.

Every page is assembled at $4800, so a call from one page to a label of
another assembles fine and runs whatever the mapped page has there. This
fails the build when:

  - code in a page (PAGES below) calls or jumps to (PI, JMP, the J*
    macros, TAIL), or points DC0 at (DCI, PSTR), a label defined in another
    page;
  - anything but SELPG and PGPUSH (start.inc) stores to FNBANK.

Fixed code may call into a page (FAR, GOPAGE, SCRCALL): the page is mapped
then, which is start.inc's business, not this check's.

usage: checkcalls.py SRCDIR OBJDIR      (the sources; the generated includes)
"""
import glob
import os
import re
import sys

PAGES = {"p_boot": 0, "title": 0, "config": 0, "p_hole": 1, "things": 1, "art": 1, "p_room": 2}


def page_of(path):
    return PAGES.get(os.path.splitext(os.path.basename(path))[0])


def main():
    files = sorted(glob.glob(os.path.join(sys.argv[1], "*.inc")))
    files += [os.path.join(sys.argv[2], name + ".inc") for name in ("title", "config", "art")]
    labels = {}                 # name -> page (None: fixed or data)
    for f in files:
        pg = page_of(f)
        for line in open(f, encoding="latin-1"):
            m = re.match(r"^([A-Za-z_][A-Za-z0-9_]*):", line)
            if m:
                labels.setdefault(m.group(1).upper(), pg)
    bad = 0
    for f in files:
        pg = page_of(f)
        routine = None
        for n, line in enumerate(open(f, encoding="latin-1"), 1):
            code = line.split(";")[0]
            m = re.match(r"^([A-Za-z_][A-Za-z0-9_]*):", code)
            if m:
                routine = m.group(1).upper()
                code = code[m.end():]
            w = code.split()
            if not w:
                continue
            op = w[0].upper()
            if op in ("PI", "JMP", "JZ", "JNZ", "JC", "JNC", "TAIL", "DCI", "PSTR") and len(w) > 1:
                t = w[1].split(",")[0].upper()
                tp = labels.get(t, "?")
                if pg is not None and tp not in (None, pg, "?"):
                    print("%s:%d: page %d %s %s, a label of page %d"
                          % (os.path.basename(f), n, pg, op, t, tp))
                    bad += 1
            if op in ("DCI",) and len(w) > 1 and w[1].upper().startswith("FNBANK"):
                if routine not in ("SELPG", "PGPUSH"):
                    print("%s:%d: %s points DC0 at FNBANK (only SELPG/PGPUSH may)"
                          % (os.path.basename(f), n, routine))
                    bad += 1
    if bad:
        sys.exit("checkcalls: %d paging error(s)" % bad)
    print("checkcalls: ok")


if __name__ == "__main__":
    main()
