#!/usr/bin/env python3
"""scenecheck.py -- the client's screens held to the server's model of them,
in FujiNet Go NES's core: every scene of `make scenes-nes` decoded by the
real program (r2r/nes-test), and on each five sets of things (the ball, the
aim mark, the gauge, the golfer, the pin) and the words; every pixel of the
256x240 must be the model's (server/internal/nes), and nothing written to
the picture chip while it draws (nesrun's guard).

    scenecheck.py [-j JOBS] [--region pal] [--scenes A-B] [--turns N]

The scenes are shared out among JOBS emulators (16).
"""
import argparse
import os
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")
SCENES = os.path.join(ROOT, "build", "nes-scenes")
ROM = os.environ.get("ROM", os.path.join(ROOT, "r2r", "nes-test", "golf.nes"))
MAP = os.path.join(ROOT, "build", "nes-test", "golf.map")
RUN = os.path.join(ROOT, "tools", "nessim", "nesrun")
TURNS = 5


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("-j", type=int, default=16)
    ap.add_argument("--region", default="ntsc")
    ap.add_argument("--scenes", default="")
    ap.add_argument("--turns", type=int, default=TURNS)
    arg = ap.parse_args()
    every = sorted(f[:-6] for f in os.listdir(SCENES) if f.endswith(".scene"))
    if arg.scenes:
        first, last = (arg.scenes + "-" + arg.scenes).split("-")[:2]
        every = [s for s in every if int(first) <= int(s) <= int(last)]
    outdir = os.path.join(ROOT, "build", "nes-check", arg.region)
    os.makedirs(outdir, exist_ok=True)

    def one(job):
        mine = every[job::arg.j]
        if not mine:
            return 0, "", []
        here = os.path.join(outdir, str(job))
        os.makedirs(here, exist_ok=True)
        for old in os.listdir(here):
            if old.startswith("wrong-"):
                os.remove(os.path.join(here, old))
        with open(os.path.join(here, "run.txt"), "w") as scr:
            scr.write("until _test_done 0 60\nwait 20\npoke _test_go 3\nuntil _test_go 0\nwait 10\n")
            for scene in mine:
                base = os.path.join(SCENES, scene)
                scr.write(f"load _test_buf {base}.scene\npokew _test_len {os.path.getsize(base + '.scene')}\n"
                          f"poke _test_go 1\nuntil _test_go 0 600\npeek _test_took\n")
                said = open(base + ".said", "rb").read()
                for turn in range(arg.turns):
                    rec = said[turn * 20:turn * 20 + 20]
                    scr.write("poke _test_at " + " ".join(map(str, rec)) + "\n"
                              f"poke _test_go 2\nuntil _test_go 0\nwait 4\nsame {base}.shown {turn}\n")
        env = dict(os.environ, NESRUN_REGION=arg.region)
        res = subprocess.run([RUN, ROM, MAP, os.path.join(here, "run.txt"), here], env=env,
                             capture_output=True, text=True, timeout=900)
        lines = res.stdout.splitlines()
        took = [int(ln.split()[1], 16) for ln in lines if ln.startswith("_test_took")]
        said = [ln for ln in lines if ln.startswith(("same", "ppuguard"))] + res.stderr.splitlines()
        return res.returncode, said, took

    with ThreadPoolExecutor(arg.j) as pool:
        runs = list(pool.map(one, range(arg.j)))
    took = [t for _, _, ts in runs for t in ts]
    bad = [r for r in runs if r[0]]
    pics = sum(int(ln.split()[1]) for _, said, _ in runs for ln in said if ln.startswith("same: ") and "of them" in ln)
    for code, said, _ in bad[:4]:
        print(f"exit {code}:\n  " + "\n  ".join(said[:8] + said[-2:]))
    print(f"scenecheck {arg.region}: {len(took)} scenes, {pics} screens, {len(bad)} of {len(runs)} runs wrong; "
          f"a scene took {min(took, default=0)}-{max(took, default=0)} frames")
    if bad or len(took) != len(every) or pics != len(every) * arg.turns:
        sys.exit(1)


if __name__ == "__main__":
    main()
