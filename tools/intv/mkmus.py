#!/usr/bin/env python3
"""mkmus.py -- FujiNet Golf's tunes (music/*.txt, tools/intv/mus.py) for the
Intellivision's PSG (src/intv/sound.bas): ch1 on voice A, ch2 on voice C.
FujiBarrage's tools/mkmus_intv.py. Each channel of a pattern is a
subroutine (the same data once), each channel's order a list of calls.

A step is one word: bits 0-6 its code (an index into the period tables, 0
silent; or 112 + n: the voice a noise drum of period n, its tone off),
bits 7-10 the PSG volume, bits 11-15 the jiffies (1-31: a longer note is
several steps). A word with jiffies 0 is a control: code 0 returns, 1
calls and 2 jumps (the word after it says where), 3 ends a tune played
once.

The PSG's tone is f = clock / (16 P): 111861 / P at an NTSC console's
1.79 MHz, 125000 / P at PAL's 2 MHz. Both tables are written, a word a
period (mus_nper, mus_pper).

usage: mkmus.py OUT.bas NAME=music/x.txt ...
  (each tune's channels start at CONST NAME1 and NAME2 in mus_d)"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mus  # noqa: E402

NTSC, PAL = 111861.0, 125000.0
ACLOCK = 63921.0            # the Atari's, whose steps the sweeps and slides copy
RET, CALL, JUMP, END = 0, 1, 2, 3      # a control word's code (its jiffies 0)
MAXN = 31                               # a step's jiffies: 5 bits (a longer one: several)
NOISE0 = 112                            # a step's code from here: noise, period code - NOISE0

# noise periods of the drums (the PSG's, 1-31; lower is brighter)
NOISE = {"S": 10, "H": 3}


def pure(note):
    """the Atari's AUDF of a pure tone (the slides are shaped in them)"""
    return round(ACLOCK / (2 * mus.freq(note))) - 1


def level(age, steps):
    """the volume age jiffies in: steps is ((until, volume), ...)"""
    for until, loud in steps:
        if age < until:
            return loud
    return steps[-1][1]


def psgvol(loud):
    """the Atari's volume (0-15) as the PSG's, whose steps are 3 dB"""
    return 0 if loud == 0 else min(15, loud + 4)


def audf_hz(audf):
    return ACLOCK / (2 * (audf + 1))


def voice(event):
    """(Hz or None, volume, noise period) for one jiffy's event"""
    if event is None:
        return (None, 0, 0)
    kind, note, age = event
    if kind == "K":                     # a falling thump
        return ((150.0, 15, 0), (70.0, 13, 0))[age]
    if kind == "S":
        return (None, psgvol((0xC, 0x6, 0x6)[age]), NOISE["S"])
    if kind == "H":
        return (None, psgvol(6), NOISE["H"])
    if kind == "bass":
        return (mus.freq(note), psgvol(level(age, ((2, 10), (999, 6)))), 0)
    if kind == "blip":
        return (mus.freq(note), psgvol(level(age, ((2, 6), (4, 3), (999, 0)))), 0)
    if kind == "tone":
        return (mus.freq(note), psgvol(level(age, ((2, 6), (999, 4)))), 0)
    if kind in ("arp", "arpmaj", "warble"):
        return (mus.freq(note), psgvol(5), 0)
    age &= ~1                           # slides: a step every other jiffy
    if kind == "sweep":                 # down, fading
        audf = min(255, round((pure(note) + 1) * 1.08 ** age) - 1)
        return (audf_hz(audf), psgvol(max(1, 6 - age // 4)), 0)
    if kind == "rise":
        audf = max(8, round((pure(note) + 1) * 0.96 ** age) - 1)
        return (audf_hz(audf), psgvol(level(age, ((24, 5), (999, 6)))), 0)
    raise SystemExit("no PSG voice for %r" % kind)


def main():
    out = sys.argv[1]
    tunes = [arg.split("=", 1) for arg in sys.argv[2:]]
    pitches = {None: 0}                 # Hz -> table index, all the tunes'
    data = []
    consts = []

    def steps(events):
        """one word a step: the code (a pitch's index, or NOISE0 + the noise's
        period), the volume << 7, the jiffies << 11"""
        runs = []
        for tone, loud, noise in (voice(event) for event in events):
            if tone not in pitches:
                pitches[tone] = len(pitches)
            code = NOISE0 + noise if noise else pitches[tone]
            if runs and runs[-1][0] == code and runs[-1][1] == loud and runs[-1][2] < MAXN:
                runs[-1][2] += 1
            else:
                runs.append([code, loud, 1])
        return [code | loud << 7 | count << 11 for code, loud, count in runs]

    for name, src in tunes:
        song = mus.parse(src)
        subs = [{}, {}]                 # per channel: steps -> label
        order = [[], []]
        for pat in song.order:
            lens = set()
            for chan in (0, 1):
                events = mus.frames(song, pat, chan + 1)
                lens.add(len(events))
                key = tuple(steps(events))
                if key not in subs[chan]:
                    subs[chan][key] = "m%d_%d" % (chan + 1, len(subs[chan]))
                order[chan].append(subs[chan][key])
            if len(lens) != 1:
                raise SystemExit("%s: pattern %s's channels differ in length" % (src, pat))
        # lay out from where the tunes before it ended: channel 1's list,
        # channel 2's, then the subroutines: a word a step, a call or a jump two
        spot, pos, tops = {}, len(data), []
        for chan in (0, 1):
            tops.append(pos)
            pos += 2 * len(order[chan]) + 2
        for chan in (0, 1):
            for key, lab in subs[chan].items():
                spot[(chan, lab)] = pos
                pos += len(key) + 1
        for chan in (0, 1):
            for lab in order[chan]:
                data += [CALL, spot[(chan, lab)]]
            if song.loop is None:
                data += [END, 0]
            else:
                data += [JUMP, tops[chan] + 2 * song.loop]
        for chan in (0, 1):
            for key in subs[chan]:
                data += list(key) + [RET]
        assert len(data) == pos
        consts += [(name.upper() + "1", tops[0]), (name.upper() + "2", tops[1])]
        jiffies = sum(len(song.patterns[pat]) for pat in song.order) * song.tempo
        print("%s: %d bars, %.1f s at 60 Hz, %s" % (src, len(song.order), jiffies / 60,
                                                    "once" if song.loop is None else "loops"))
    assert max(data) < 65536
    if len(pitches) > NOISE0:
        raise SystemExit("%d pitches: past the noise codes" % len(pitches))
    inv = sorted(pitches, key=lambda tone: pitches[tone])
    periods = {"n": [], "p": []}
    for tone in inv:
        for region, clock in (("n", NTSC), ("p", PAL)):
            periods[region].append(1 if tone is None else max(1, min(4095, round(clock / tone))))

    def dump(dest, name, vals, each=16):
        dest.write("%s:\n" % name)
        for first in range(0, len(vals), each):
            dest.write("    DATA %s\n" % ", ".join(map(str, vals[first:first + each])))

    os.makedirs(os.path.dirname(os.path.abspath(out)), exist_ok=True)
    with open(out, "w") as dest:
        dest.write("' GENERATED by tools/intv/mkmus.py from %s: edit those, not this.\n"
                   % ", ".join(src for _, src in tunes))
        dest.write("' A word a step: the code (a period's index, or %d + a noise period), the\n"
                   "' volume << 7, the jiffies << 11. Jiffies 0: a control, its code 0 return,\n"
                   "' 1 call and 2 jump (the next word: where), 3 the end. src/intv/sound.bas\n"
                   "' plays them.\n" % NOISE0)
        for name, value in consts:
            dest.write("    CONST %s = %d\n" % (name, value))
        dump(dest, "mus_nper", periods["n"])
        dump(dest, "mus_pper", periods["p"])
        dump(dest, "mus_d", data, 16)
    print("%s: %d words, %d pitches" % (out, len(data) + 2 * len(inv), len(inv)))


if __name__ == "__main__":
    main()
