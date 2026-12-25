#!/usr/bin/env python3
"""scenecheck.py -- the client's screens held to the server's model of them,
in FujiNet Go SMS's core: every scene of `make scenes-sms` decoded by the
real program (r2r/sms-test), and on each five sets of things (the ball, the
aim mark, the gauge, the golfer, the pin) and the words; every pixel of the
256x192 must be the model's (server/internal/sms), and nothing written to
the video chip faster than it takes it (smsrun's guard).

    scenecheck.py [-j JOBS] [--model smspal] [--scenes A-B] [--turns N]

The scenes are shared out among JOBS emulators (16).
"""
import argparse
import os
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")
SCENES = os.path.join(ROOT, "build", "sms-scenes")
ROM = os.environ.get("ROM", os.path.join(ROOT, "r2r", "sms-test", "golf.sms"))
MAP = os.path.join(ROOT, "build", "sms-test", "golf.map")
RUN = os.path.join(ROOT, "tools", "smssim", "smsrun")
TURNS = 5


def main():
    opts = argparse.ArgumentParser()
    opts.add_argument("-j", type=int, default=16)
    opts.add_argument("--model", default="sms1")
    opts.add_argument("--scenes", default="")
    opts.add_argument("--turns", type=int, default=TURNS)
    arg = opts.parse_args()
    every = sorted(fname[:-6] for fname in os.listdir(SCENES) if fname.endswith(".scene"))
    if arg.scenes:
        first, last = (arg.scenes + "-" + arg.scenes).split("-")[:2]
        every = [scn for scn in every if int(first) <= int(scn) <= int(last)]
    outdir = os.path.join(ROOT, "build", "sms-check", arg.model)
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
            scr.write("wait 90\npoke _test_go 3\nuntil _test_go 0\nwait 10\n")
            for scene in mine:
                base = os.path.join(SCENES, scene)
                scr.write(f"load 0x8C00 {base}.scene\npokew _test_len {os.path.getsize(base + '.scene')}\n"
                          f"poke _test_go 1\nuntil _test_go 0 600\npeek _test_took\n")
                said = open(base + ".said", "rb").read()
                for turn in range(arg.turns):
                    rec = said[turn * 20:turn * 20 + 20]
                    scr.write("poke _test_at " + " ".join(map(str, rec)) + "\n"
                              f"poke _test_go 2\nuntil _test_go 0\nwait 4\nsame {base}.shown {turn}\n")
        env = dict(os.environ, SMSRUN_MODEL=arg.model)
        res = subprocess.run([RUN, ROM, MAP, os.path.join(here, "run.txt"), here], env=env,
                             capture_output=True, text=True, timeout=900)
        lines = res.stdout.splitlines()
        took = [int(line.split()[1], 16) for line in lines if line.startswith("_test_took")]
        said = [line for line in lines if line.startswith(("same", "guard"))] + res.stderr.splitlines()
        return res.returncode, said, took

    with ThreadPoolExecutor(arg.j) as pool:
        runs = list(pool.map(one, range(arg.j)))
    took = [took_one for _, _, all_took in runs for took_one in all_took]
    bad = [res_one for res_one in runs if res_one[0]]
    pics = sum(int(line.split()[1]) for _, said, _ in runs for line in said if line.startswith("same: ") and "of them" in line)
    for code, said, _ in bad[:4]:
        print(f"exit {code}:\n  " + "\n  ".join(said[:8] + said[-2:]))
    print(f"scenecheck {arg.model}: {len(took)} scenes, {pics} screens, {len(bad)} of {len(runs)} runs wrong; "
          f"a scene took {min(took, default=0)}-{max(took, default=0)} frames")
    if bad or len(took) != len(every) or pics != len(every) * arg.turns:
        sys.exit(1)


if __name__ == "__main__":
    main()
