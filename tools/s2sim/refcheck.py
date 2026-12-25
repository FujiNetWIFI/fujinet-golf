#!/usr/bin/env python3
"""refcheck.py -- the Studio II client held to the server's own picture: the
TEST build's scenes (src/studio2/src/test.inc) run in MAME, each compared dot
for dot with what server/cmd/s2gen says it should show.

    tools/s2sim/refcheck.py BUILD [OUT]

BUILD holds the TEST build's golf.st2, golf.lst and bits/. For every scene:
our aim, the gauge rising at 60 rows and its mark falling at 20 (the whole
screen, 64 by 120), and the background alone (64 by 96). Then the drive:
where its ball stops and how many frames it took. Eight MAMEs at a time.
"""
import concurrent.futures
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
SWING = 10                      # the golfer's downswing: jiffies the reference does not count
WHATS = {0: "aim", 2: "up", 3: "down"}


def symbols(lst):
    syms = {}
    for line in open(lst, errors="replace"):
        for found in re.finditer(r"\b([A-Za-z_][A-Za-z0-9_]*)\s*:\s*([0-9A-F]+) [C-]", line):
            syms.setdefault(found.group(1), int(found.group(2), 16))
    return syms


def run(build, out, name, scenario):
    folder = os.path.join(out, name)
    os.makedirs(folder, exist_ok=True)
    env = dict(os.environ, S2SIM_LST=os.path.join(build, "golf.lst"), S2SIM_SECONDS="40")
    done = subprocess.run([sys.executable, os.path.join(HERE, "s2sim.py"), "-", folder, os.path.join(build, "golf.st2")],
                          input=scenario, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    return folder, done.stdout


def differ(got, want):
    return sum(bin(one ^ two).count("1") for one, two in zip(got, want)) + 8 * abs(len(got) - len(want))


def picture(folder):
    from PIL import Image
    img = Image.open(os.path.join(folder, "shot.png"))
    data = bytearray()
    for row in range(128):
        for col in range(0, 64, 8):
            data.append(sum(0x80 >> bit for bit in range(8) if img.getpixel(((col + bit) * 10 + 5, row * 3 + 1))))
    return bytes(data)


def still(build, out, num, what):
    ext = WHATS[what]
    wanted = os.path.join(build, "bits", "%d.%s" % (num, ext))
    if not os.path.exists(wanted):
        return None
    folder, text = run(build, out, "%d%s" % (num, ext), "test 1 %d %d\nuntil PLACED 1 600\nwait 60\nsnap shot\nrsave raster\nshort\n" % (num, what))
    try:
        dots = differ(picture(folder)[:960], open(wanted, "rb").read())
        ground = differ(open(os.path.join(folder, "raster"), "rb").read()[:768],
                        open(os.path.join(build, "bits", "%d.bits" % num), "rb").read()) if what == 0 else 0
    except FileNotFoundError:
        return False, "scene %d %-4s: no picture\n%s" % (num, ext, text[-600:])
    short = re.search(r"SHORT (\d+)", text)
    good = dots == 0 and ground == 0 and short and short.group(1) == "0"
    return good, "scene %d %-4s: %4d dots, ground %4d, short %s" % (num, ext, dots, ground, short and short.group(1))


def drive(build, out):
    left, top, size, frames = (int(val) for val in open(os.path.join(build, "bits", "drive.end")).read().split())
    folder, text = run(build, out, "drive", "test 1 0 1\nuntil PLAYING 1 900\npeek JIFFY 2\nuntil TSTEP 2 1200\npeek JIFFY 2\npeek BX 7\npeek BSIZE 1\nsnap shot\nshort\n")
    peeks = [bytes.fromhex(val) for val in re.findall(r"PEEK \w+: ([0-9A-F ]+)", text)]
    if len(peeks) < 4:
        return False, "the drive: did not end\n" + text[-600:]
    took = (int.from_bytes(peeks[1], "little") - int.from_bytes(peeks[0], "little")) & 0xFFFF
    ball, bsize = peeks[2], peeks[3][0] & 0x7F
    good = (ball[1], ball[4], bsize) == (left, top, size) and abs(took - frames - SWING) <= 4
    return good, "the drive: ends %d %d size %d (%d %d %d), %d jiffies (%d)" % (ball[1], ball[4], bsize, left, top, size, took, frames + SWING)


def main():
    build = os.path.abspath(sys.argv[1])
    out = os.path.abspath(sys.argv[2] if len(sys.argv) > 2 else os.path.join(build, "check"))
    if not os.path.exists(os.path.join(build, "golf.st2")):
        sys.exit("refcheck: no %s/golf.st2" % build)
    with concurrent.futures.ThreadPoolExecutor(8) as pool:
        jobs = [pool.submit(still, build, out, num, what) for num in range(8) for what in WHATS]
        jobs.append(pool.submit(drive, build, out))
        results = [val for val in (job.result() for job in jobs) if val]
    for _, line in results:
        print(line)
    bad = sum(not good for good, _ in results)
    print("%d checked, %d wrong" % (len(results), bad))
    sys.exit(bool(bad))


if __name__ == "__main__":
    main()
