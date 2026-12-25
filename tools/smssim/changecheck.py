#!/usr/bin/env python3
"""changecheck.py -- what shows while one picture becomes the next, in
FujiNet Go SMS's core: scenes of `make scenes-sms` one after another with
the pin, the ball and the golfer on them, every frame filmed. Until the
next picture is whole the last must stay as it was, with all that stands
on it; or, where the two don't fit the chip together, it goes row by row:
from the top the new one's rows, then its own, those lowest dark at worst,
with nothing standing on them.

    changecheck.py [-j JOBS] [--model smspal]
"""
import argparse
import os
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")
SCENES = os.path.join(ROOT, "build", "sms-scenes")
ROM = os.path.join(ROOT, "r2r", "sms-test", "golf.sms")
MAP = os.path.join(ROOT, "build", "sms-test", "golf.map")
RUN = os.path.join(ROOT, "tools", "smssim", "smsrun")
PIC = 256 * 192
ROWS = range(1, 18)


def row(pic, num):
    return pic[num * 2048:num * 2048 + 2048]


def main():
    opts = argparse.ArgumentParser()
    opts.add_argument("-j", type=int, default=16)
    opts.add_argument("--model", default="sms1")
    arg = opts.parse_args()
    every = sorted(name[:-6] for name in os.listdir(SCENES) if name.endswith(".scene"))
    outdir = os.path.join(ROOT, "build", "sms-change", arg.model)
    size = (len(every) + arg.j - 1) // arg.j

    def one(job):
        mine = every[job * size:job * size + size + 1]
        if len(mine) < 2:
            return 0, 0, 0, []
        here = os.path.join(outdir, str(job))
        os.makedirs(here, exist_ok=True)
        with open(os.path.join(here, "run.txt"), "w") as scr:
            scr.write("wait 90\n")
            for num, name in enumerate(mine):
                base = os.path.join(SCENES, name)
                rec = open(base + ".said", "rb").read()[20:40]
                scr.write(f"load 0x8C00 {base}.scene\npokew _test_len {os.path.getsize(base + '.scene')}\n"
                          f"film f{num} 1 _vw_over 1\npoke _test_go 1\nuntil _test_go 0 600\nwait 3\nfilm - 0\n"
                          f"film b{num} 1 _vw_over 1\nwait 1\nfilm - 0\n"
                          "poke _test_at " + " ".join(map(str, rec)) + "\npoke _test_go 2\nuntil _test_go 0\nwait 4\n"
                          f"film t{num} 1 _vw_over 1\nwait 1\nfilm - 0\n")
        res = subprocess.run([RUN, ROM, MAP, os.path.join(here, "run.txt"), here],
                             env=dict(os.environ, SMSRUN_MODEL=arg.model), capture_output=True, text=True, timeout=600)
        said = [] if res.returncode == 0 else ["smsrun %d: %s" % (res.returncode, res.stdout[-300:])]
        overs = frames = 0

        def film(kind, num):
            data = open(os.path.join(here, f"{kind}{num}"), "rb").read()
            return [(data[pos:pos + PIC], data[pos + PIC + 31]) for pos in range(0, len(data), PIC + 32)]

        for num in range(1, len(mine)):
            old, dressed, new = film("b", num - 1)[0][0], film("t", num - 1)[0][0], film("b", num)[0][0]
            run = film("f", num)
            over = changing = 0
            for idx, (pic, flag) in enumerate(run):
                if pic[2048:18 * 2048] == new[2048:18 * 2048]:
                    break
                frames += 1
                if idx < 2:             # (the flag is the last change's till this one begins)
                    continue
                if not flag and not over:
                    if pic[2048:18 * 2048] != dressed[2048:18 * 2048]:
                        said.append(f"{mine[num]}: frame {idx}: the old picture is not as it was")
                        break
                    continue
                over += 1
                if over == 1:           # (the frame it begins in)
                    continue
                state = 0               # 0 the new one's rows, 1 dark or half made, 2 the old one's
                for num_row in ROWS:
                    have = row(pic, num_row)
                    if state == 0 and have == row(new, num_row):
                        continue
                    if have == row(old, num_row):
                        state = 2
                    elif state < 2 and changing < 40:
                        state = 1       # (a row changing under the beam, a dark one)
                        if any(have) and have != row(new, num_row):
                            changing += 1
                    else:
                        said.append(f"{mine[num]}: frame {idx}: row {num_row} is neither picture's")
                        break
            else:
                said.append(f"{mine[num]}: the new picture never showed")
            overs += over > 0
        for num in range(len(mine)):
            for kind in "fbt":
                os.remove(os.path.join(here, f"{kind}{num}"))
        return len(mine) - 1, overs, frames, said

    with ThreadPoolExecutor(arg.j) as pool:
        runs = list(pool.map(one, range(arg.j)))
    said = [line for run in runs for line in run[3]]
    print("\n".join(said[:20]))
    print("changecheck %s: %d changes, %d drawn over from the top, %d frames between; %d wrong" %
          (arg.model, sum(run[0] for run in runs), sum(run[1] for run in runs), sum(run[2] for run in runs), len(said)))
    sys.exit(1 if said else 0)


if __name__ == "__main__":
    main()
