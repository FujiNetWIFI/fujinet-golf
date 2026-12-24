#!/usr/bin/env python3
"""refcheck.py -- the Intellivision's screen against the server's, word for word.

    tools/intvsim/refcheck.py [OUTDIR]

Builds the TEST=1 ROM if it is not there (`make fixture-intv` first, then
`make intv TEST=1`), runs it in jzIntv once for each of the fixture's scenes
(tools/intvsim/intvsim.py), dumps the STIC's memory when the scene is drawn
and its things are placed, and compares it with src/intv/test/fixture.bas.N.stic
(what refview says the client's screen holds): the display words of the
picture's ten rows, GRAM's cards for the picture, the golfer, the ball, the
aim mark and the pin, and the eight MOBs' registers. Prints what differs: 0
is the gate. Scene 1 is also run with the drive's script (16 + 1): it must
end with the ball where the reference player leaves it (fixture.bas.end).
PAL=1 runs it all on a PAL console; RANDRAM=1 with the cartridge's RAM as a
console leaves it.
"""
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
ROM = os.path.join(ROOT, "r2r", "intv-test", "golf.rom")
FIXTURE = os.path.join(ROOT, "src", "intv", "test", "fixture.bas")
PIC_FIRST, PIC_LAST = 20, 220           # the picture's display words: rows 1 to 10
GOLFER, BALL, AIM, FLAG, POLE, POOL = 0, 4, 7, 8, 10, 24   # GRAM's cards (gen/intv/tab.bas)
FIXED = [GOLFER, GOLFER + 1, GOLFER + 2, GOLFER + 3, BALL, BALL + 1, BALL + 2, AIM, FLAG, POLE, POLE + 1]
VISIBLE = 0x0200


def load(path):
    """(display words, GRAM bytes, MOB registers, the rest of the lines as numbers)"""
    lines = open(path).read().splitlines()
    return ([int(word, 16) for word in lines[0].split()], [int(byte, 16) for byte in lines[1].split()],
            [int(word, 16) for word in lines[2].split()], [int(line) for line in lines[3:]])


def run(scene, out, script_too=False):
    name = "scene%d%s" % (scene, "s" if script_too else "")
    steps = ["test %d" % (scene + (16 if script_too else 0)),
             "untilvar test_done %d 3000" % (2 if script_too else 1),
             "wait 10",
             "dump " + name,
             "snap " + name,
             "vars test_done view_whole"]
    path = os.path.join(out, name + ".txt")
    open(path, "w").write("\n".join(steps) + "\n")
    done = subprocess.run([sys.executable, os.path.join(HERE, "intvsim.py"), ROM, path, out],
                          capture_output=True, text=True, timeout=600)
    log = done.stdout + done.stderr
    open(os.path.join(out, name + ".log"), "w").write(log)
    if "TIMEOUT" in log or done.returncode:
        print(log[-1500:])
        sys.exit("%s: the scene did not come to its end" % name)
    return os.path.join(out, name + ".stic")


def compare(scene, got_path):
    """how many words of the scene's screen differ from the reference's"""
    want_words, want_gram, want_mobs, more = load("%s.%d.stic" % (FIXTURE, scene))
    got_words, got_gram, got_mobs, _ = load(got_path)
    cards = more[1]
    wrong = 0
    for spot in range(PIC_FIRST, PIC_LAST):
        if want_words[spot] != got_words[spot]:
            if wrong < 8:
                print("  scene %d: the card at column %d, row %d is %04X, not %04X"
                      % (scene, spot % 20, spot // 20, got_words[spot], want_words[spot]))
            wrong += 1
    for card in FIXED + list(range(POOL, POOL + cards)):
        want_card, got_card = want_gram[card * 8:card * 8 + 8], got_gram[card * 8:card * 8 + 8]
        if card in (FLAG, POLE, POLE + 1) and not want_mobs[4] & VISIBLE:
            continue                    # (no pin in sight: its cards are whatever they were)
        if card < GOLFER + 4 and not want_mobs[5] & VISIBLE:
            continue                    # (no golfer)
        if want_card != got_card:
            if wrong < 8:
                print("  scene %d: GRAM card %d is %s, not %s" % (scene, card, bytes(got_card).hex(), bytes(want_card).hex()))
            wrong += 1
    for mob in range(8):
        want_reg = [want_mobs[mob], want_mobs[8 + mob], want_mobs[16 + mob]]
        got_reg = [got_mobs[mob], got_mobs[8 + mob], got_mobs[16 + mob]]
        if not want_reg[0] & VISIBLE:
            if got_reg[0] & VISIBLE and got_reg[0] & 0xFF:
                print("  scene %d: MOB %d shows (%04X %04X %04X)" % ((scene, mob) + tuple(got_reg)))
                wrong += 1
            continue
        if want_reg != got_reg:
            print("  scene %d: MOB %d is %04X %04X %04X, not %04X %04X %04X" % ((scene, mob) + tuple(got_reg) + tuple(want_reg)))
            wrong += 1
    return wrong


def main():
    out = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, "build", "refcheck-intv"))
    os.makedirs(out, exist_ok=True)
    if not os.path.exists(ROM):
        subprocess.check_call(["make", "-C", ROOT, "intv", "TEST=1"])
    scenes = 0
    while os.path.exists("%s.%d.stic" % (FIXTURE, scenes + 1)):
        scenes += 1
    wrong = 0
    for scene in range(1, scenes + 1):
        differ = compare(scene, run(scene, out))
        print("scene %d: %d words differ" % (scene, differ))
        wrong += differ
    # the drive: the ball where the reference player leaves it
    _, _, mobs, _ = load(run(1, out, script_too=True))
    end_x, end_y, end_size, frames = [int(part) for part in open(FIXTURE + ".end").read().split()]
    ball_x, ball_y = (mobs[0] & 0xFF) - 8, (mobs[8] & 0x7F) - 16 + 3
    size = (mobs[16] >> 3 & 63) - BALL + 1 if mobs[0] & VISIBLE else 0
    if (ball_x, ball_y, size) != (end_x, end_y, end_size):
        print("the drive: the ball ends at %d,%d size %d, not %d,%d size %d (%d frames)"
              % (ball_x, ball_y, size, end_x, end_y, end_size, frames))
        wrong += 1
    else:
        print("the drive: the ball ends at %d,%d size %d, as the reference's" % (ball_x, ball_y, size))
    sys.exit(1 if wrong else 0)


if __name__ == "__main__":
    main()
