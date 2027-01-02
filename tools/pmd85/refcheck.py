#!/usr/bin/env python3
"""refcheck.py -- the PMD 85 client's pictures against the server's model of
its screen: every test scene, in every colour mode, in the emulator.

    make pmd85 TEST=1
    python3 tools/pmd85/refcheck.py [--mode 0|1|2] [--only N] [--model 1|2|2A|3|3own]
                                    [--jobs N] [--profile FILE] [--things] [--pack NAME]

The test build (src/pmd85/test.inc) is run in fujinet-go-pmd85-desktop's
pmd85-headless (PMD85_HEADLESS, or the sibling checkout's build) with a pack
of scenes in RAM. It feeds each to the decoder in pieces of any size, and
leaves a sum of the picture's bytes, which must be the reference's; of each
pack's last scene all of video RAM is read and compared, byte by byte. It
says too how long the pictures take to draw.

Model 3 is the PMD 85-3 in its model 2 compatibility, as the FujiNet module
starts the game; 3own is the same machine in its own mode, as a tape would.

--things does the other packs instead: what stands and moves on the pictures
(each wanted after another, as the game would change them), and whole shots
against the server's reference player (view.Play), to where the ball ends.
--pack NAME is one of them, or all of a kind (thing, shot).

--only N is one scene alone; --profile FILE writes where the first pack's
time went (for profile.py). Nothing here depends on the host's speed, so
packs run side by side; but not several of these at once: an emulator that
cannot keep up leaves frames out, and its run is done again.
"""
import argparse
import concurrent.futures
import glob
import os
import re
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
HEADLESS = os.environ.get("PMD85_HEADLESS", os.path.join(
    ROOT, "..", "fujinet-go", "fujinet-go-pmd85-desktop", "build", "core", "pmd85-headless"))
SCENES = os.path.join(ROOT, "build", "pmd85-scenes")
BASE = os.path.join(ROOT, "r2r", "pmd85-test", "golf")
PACK, ROOM, MOST = 0x3000, 0x7300 - 0x3000, 32      # test.inc's TPACK, TSMAX
COLORS = ["bw", "rgbm", "colorace"]
PIC_Y, PIC_H = 24, 192
REAL = 189              # the scenes before this are a round's; then noise, slow to draw


def total(ref):
    """test.inc's TSUM"""
    val = 0
    for line in range(PIC_Y, PIC_Y + PIC_H):
        for byte in ref[line * 48:line * 48 + 48]:
            val = (val << 1 & 0xFFFF | val >> 15) + byte & 0xFFFF
        val = val << 1 & 0xFFFF | val >> 15
    return val


def memory(text):
    """what the debugger's mem commands printed"""
    mem = {}
    for line in text.splitlines():
        match = re.match(r"^([0-9A-F]{4})  ((?:[0-9A-F]{2} +)+)", line)
        if match:
            for idx, byte in enumerate(match.group(2).split()[:16]):
                mem[int(match.group(1), 16) + idx] = int(byte, 16)
    return mem


def dropped(text):
    """the frames the emulator left out: the computer was too busy to keep up"""
    return max([int(num) for num in re.findall(r", (\d+) dropped\)", text)], default=0)


def run(args, syms, mode, pack, profile, tries=3):
    """a pack in the machine: [(scene, problem or None, ms)], exact bytes wrong"""
    blob = bytearray([mode, len(pack), 17 * pack[0] + mode & 0xFF])
    for num in pack:
        raw = open(f"{SCENES}/{num:03d}.scn", "rb").read()
        blob += len(raw).to_bytes(2, "little") + raw
    frames = 100 + sum(130 if num < REAL else 400 for num in pack) + (170 if args.model == "3" else 0)
    with tempfile.TemporaryDirectory() as tmp:
        name = os.path.join(tmp, "pack")
        open(name, "wb").write(blob)
        cmd = ["timeout", str(frames // 50 + 40), HEADLESS, "--no-fujinet", "--model", args.model[0] if args.model == "3own" else args.model,
               "--colors", COLORS[mode], "--load", BASE + ".bin", "--load", f"{name}@{PACK:X}",
               "--frames", str(frames + 20)]
        if args.model == "3":
            # (as a user does it; the tool loads too early for its compat_mode)
            cmd += ["--pc", "FFF0", "--type", "100:JUMP 0000", "--key", "170:EOL"]
        if profile:
            cmd += ["--profile", "0", "--profile-out", profile]
        asks = [(syms["TDONE"], 1), (syms["TLEFT"], 1), (syms["TRES"], 4 * len(pack))]
        asks += [(addr, 256) for addr in range(0xC000, 0x10000, 256)]
        for addr, size in asks:
            cmd += ["--cmd", f"{frames}:mem {addr:04X}h {size}"]
        got = subprocess.run(cmd, capture_output=True, text=True)
    mem = memory(got.stdout)
    if args.model == "3" and tries > 1 and mem.get(syms["TDONE"]) == mem.get(syms["TLEFT"]) == 0:
        print(f"(pack {pack[0]}-{pack[-1]} mode {mode}: never started, a typed key was lost: again)")
        return run(args, syms, mode, pack, profile, tries - 1)
    if tries > 1 and mem.get(syms["TDONE"]) != 1 and dropped(got.stdout):
        print(f"(pack {pack[0]}-{pack[-1]} mode {mode}: {dropped(got.stdout)} frames dropped: again)")
        return run(args, syms, mode, pack, profile, tries - 1)
    if mem.get(syms["TDONE"]) != 1:
        return [(num, f"the run did not end (exit {got.returncode}) {got.stderr[-200:]}", 0) for num in pack], 0
    out = []
    word = lambda addr: mem[addr] | mem[addr + 1] << 8
    for idx, num in enumerate(pack):
        ref = open(f"{SCENES}/{num:03d}.{mode}.ref", "rb").read()
        have, want = word(syms["TRES"] + 4 * idx), total(ref)
        out.append((num, None if have == want else f"sum {have:04X}, not {want:04X}",
                    word(syms["TRES"] + 4 * idx + 2) / 8))
    wrong = [(line, col) for line in range(256) for col in range(64)
             if mem[0xC000 + line * 64 + col] != (ref[line * 48 + col] if col < 48 else 0)]
    if wrong:
        line, col = wrong[0]
        print(f"scene {pack[-1]} mode {mode}: {len(wrong)} bytes wrong, first line {line} byte {col}: "
              f"{mem[0xC000 + line * 64 + col]:02X}")
    return out, len(wrong)


def pack_run(args, syms, mode, name, tries=3):
    """a pack of things or a shot: how many results there were, and what was wrong"""
    blob = bytearray(open(f"{SCENES}/{name}.pack", "rb").read())
    blob[0] |= mode
    want = open(f"{SCENES}/{name}.{mode}.want", "rb").read()
    want = [want[idx] | want[idx + 1] << 8 for idx in range(0, len(want), 2)]
    frames = 200 + len(want) * 27 + (600 if name.startswith("shot") else 0) + (170 if args.model == "3" else 0)
    with tempfile.TemporaryDirectory() as tmp:
        path = os.path.join(tmp, "pack")
        open(path, "wb").write(blob)
        cmd = ["timeout", str(frames // 50 + 40), HEADLESS, "--no-fujinet", "--model", args.model[0] if args.model == "3own" else args.model,
               "--load", BASE + ".bin", "--load", f"{path}@{PACK:X}", "--frames", str(frames + 20)]
        if args.model == "3":
            cmd += ["--pc", "FFF0", "--type", "100:JUMP 0000", "--key", "170:EOL"]
        for addr, size in [(syms["TDONE"], 1), (syms["TLEFT"], 1), (syms["TRES"], 2 * len(want))]:
            cmd += ["--cmd", f"{frames}:mem {addr:04X}h {size}"]
        got = subprocess.run(cmd, capture_output=True, text=True)
    mem = memory(got.stdout)
    if args.model == "3" and tries > 1 and mem.get(syms["TDONE"]) == mem.get(syms["TLEFT"]) == 0:
        return pack_run(args, syms, mode, name, tries - 1)
    if tries > 1 and mem.get(syms["TDONE"]) != 1 and dropped(got.stdout):
        print(f"({name} mode {mode}: {dropped(got.stdout)} frames dropped: again)")
        return pack_run(args, syms, mode, name, tries - 1)
    if mem.get(syms["TDONE"]) != 1:
        return len(want), [f"the run did not end (exit {got.returncode}) {got.stderr[-200:]}"]
    have = [mem[syms["TRES"] + 2 * idx] | mem[syms["TRES"] + 2 * idx + 1] << 8 for idx in range(len(want))]
    return len(want), [f"result {idx}: {one:04X}, not {two:04X}" for idx, (one, two) in enumerate(zip(have, want)) if one != two]


def packs_main(args, syms):
    names = sorted(os.path.basename(name)[:-5] for name in glob.glob(SCENES + "/*.pack"))
    names = [name for name in names if args.pack in ("all", name, name.split("-")[0])]
    modes = [args.mode] if args.mode is not None else [0, 1, 2]
    bad = total = 0
    with concurrent.futures.ThreadPoolExecutor(args.jobs * 2) as pool:
        work = {pool.submit(pack_run, args, syms, mode, name): (name, mode) for name in names for mode in modes}
        for done in concurrent.futures.as_completed(work):
            count, faults = done.result()
            total += count
            bad += len(faults)
            if faults:
                name, mode = work[done]
                print(f"{name} mode {mode}: {len(faults)} of {count} wrong: {'; '.join(faults[:3])}")
    print(f"refcheck: {len(names)} packs of things and shots, {len(modes)} colour modes, model {args.model}: "
          f"{bad} of {total} results wrong")
    sys.exit(bool(bad or not total))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--mode", type=int)
    ap.add_argument("--only", type=int)
    ap.add_argument("--model", default="2A")
    ap.add_argument("--jobs", type=int, default=2 * (os.cpu_count() or 2))  # (each mostly waits)
    ap.add_argument("--profile")
    ap.add_argument("--things", dest="pack", action="store_const", const="all")
    ap.add_argument("--pack")
    args = ap.parse_args()
    syms = {m.group(1): int(m.group(2), 16)
            for m in re.finditer(r"^(TRES|TDONE|TLEFT)\s*= \$([0-9A-F]+)", open(BASE + ".map").read(), re.M)}
    if args.pack:
        packs_main(args, syms)
    nums = sorted(int(os.path.basename(name)[:3]) for name in glob.glob(SCENES + "/*.scn"))
    if args.only is not None:
        nums = [args.only]
    if not nums:
        sys.exit("refcheck.py: no scenes (make pmd85 TEST=1)")
    packs, size = [[]], 3
    for num in nums:
        more = os.path.getsize(f"{SCENES}/{num:03d}.scn") + 2
        slow = 1 if num < REAL else 4       # (packs that take about as long, half a minute)
        if size + more > ROOM or len(packs[-1]) * slow >= 8:
            packs.append([])
            size = 3
        packs[-1].append(num)
        size += more
    packs.sort(key=lambda pack: len(pack) * (1 if pack[0] < REAL else 4), reverse=True)
    modes = [args.mode] if args.mode is not None else [0, 1, 2]
    bad = exact = 0
    times = {}
    with concurrent.futures.ThreadPoolExecutor(args.jobs) as pool:
        work = {pool.submit(run, args, syms, mode, pack, args.profile if not (mode - modes[0] or idx) else None): mode
                for idx, pack in enumerate(packs) for mode in modes}
        for done in concurrent.futures.as_completed(work):
            res, wrong = done.result()
            exact += wrong
            for num, fault, ms in res:
                times[num, work[done]] = ms
                if fault:
                    bad += 1
                    print(f"scene {num} mode {work[done]}: {fault}")
    print(f"refcheck: {len(nums)} scenes, {len(modes)} colour modes, model {args.model}: {bad} pictures wrong; "
          f"{exact} bytes wrong in the {len(work)} screens compared whole")
    real = sorted(ms for (num, _), ms in times.items() if num < REAL) or sorted(times.values())
    print(f"a picture drawn: {real[len(real) // 2]:.0f} ms (median), {real[0]:.0f} to {real[-1]:.0f} ms")
    sys.exit(bool(bad or exact))


if __name__ == "__main__":
    main()
