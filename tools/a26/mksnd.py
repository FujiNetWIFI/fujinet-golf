#!/usr/bin/env python3
"""mksnd.py OUTDIR [PAL] -- FujiNet Golf's sounds for the TIA: OUTDIR/snd.inc
(the tables, the sound bank's) and OUTDIR/snddefs.inc (the ids, every
bank's). FujiBarrage's tools/a26/mksnd.py, with golf's cues.

Voice 0, the effects: a step every other frame (AUDC << 4 | AUDV, AUDF);
SNDE is the step in play (0: none), an AUDC/AUDV byte of $FF ends one. The
ids are the effects' first steps: SFX_*. They are the Atari's cues, read
out of src/atari/sound.c (POKEY steps of AUDF, AUDC, frames) and said
again for the TIA: a pure tone its nearest pitch, noise the TIA's white noise, a buzz
its low buzz.

The title tune (music/title.txt, tools/intv/mus.py) is two voices: ch2's
melody on voice 1, ch1's bass on voice 0 while no effect plays (its drums
are left out: the TIA has no third voice). A voice's notes are (pitch,
frames); the next note's index and its frames left are the sound bank's
cells. A note's last two frames are silent: notes stay apart. A pitch byte:
bits 5-7 a TIA tone (0: AUDC 4, 1: AUDC 12, 2: AUDC 1, 3: AUDC 6), bits 0-4
AUDF; $FF a rest, $FE the end, $FD a loop (its frames byte: where to).
MUS_TITLE and BAS_TITLE are the voices' first notes.
"""
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "intv"))
import mus  # noqa: E402

TIA_NTSC = 31399.5      # the audio clock: two samples a scanline
TIA_PAL = 31200.0
POKEY = 63921.0
# TIA tones a note may be: (AUDC, the divisor of the clock, the pitch byte's bits)
TONES = ((4, 2, 0x00), (12, 6, 0x20), (1, 15, 0x40), (6, 31, 0x60))


def nearest(want, clock, tones=TONES):
    """the TIA's nearest to want Hz: (AUDC, AUDF, bits, cents off)"""
    best = None
    for audc, div, bits in tones:
        for audf in range(32):
            cents = 1200 * math.log2(clock / (div * (audf + 1)) / want)
            if best is None or abs(cents) < abs(best[3]):
                best = (audc, audf, bits, cents)
    return best


def pokey(steps, clock):
    """the Atari's steps (AUDF, AUDC, frames) as the TIA's, two frames each"""
    out = []
    for audf, audc, frames in steps:
        loud, kind = audc & 15, audc >> 4
        rate = POKEY / (2 * (audf + 1))
        if kind == 0xA:                     # a pure tone
            tia = nearest(rate, clock, TONES[:2])[:2]
        elif kind == 0x8:                   # noise: the brighter, the higher
            tia = (8, max(0, min(31, round(audf / 3))))
        else:                               # a buzz ($C): a low rasp
            tia = (6 if rate < 400 else 12, max(0, min(31, nearest(rate, clock, TONES[1:2])[1])))
            if rate < 400:
                tia = (6, max(0, min(31, round(clock / 31 / rate) - 1)))
        out += [(tia[0], tia[1], loud)] * max(1, (frames + 1) // 2)
    return out


def cues():
    """the Atari's cues, out of src/atari/sound.c: (NAME, steps) in the order
    of its tables (the shot's, by OP_SOUND's ids; then the screens')"""
    import re
    src = open(os.path.join(HERE, "..", "..", "src", "atari", "sound.c")).read()
    steps = {}
    for name, body in re.findall(r"static const uint8_t (s_\w+)\[\]\s*=\s*\{([^}]*)\}", src):
        vals = [int(val, 0) for val in re.findall(r"0x[0-9A-Fa-f]+|\d+", body.split("END")[0])]
        assert len(vals) % 3 == 0, name
        steps[name] = [tuple(vals[pos:pos + 3]) for pos in range(0, len(vals), 3)]
    out = []
    for table in ("shot", "ui"):
        body = re.search(r"\*const %s\[\d*\]\s*=\s*\{([^}]*)\}" % table, src).group(1)
        for name in (word.strip() for word in body.split(",")):
            if name and name != "0":
                out.append((name[2:].upper(), steps[name]))
    return out


def voice(song, chan, clock, rate):
    """a channel's notes as (pitch byte, frames, the jiffy it begins on),
    and the worst pitch error in cents. Drums are rests."""
    events = []
    loop_at = None
    for num, pat in enumerate(song.order):
        if num == song.loop:
            loop_at = len(events)
        events += mus.frames(song, pat, chan)
    notes, pos, worst = [], 0, 0.0
    while pos < len(events):
        event, end = events[pos], pos + 1
        silent = event is None or event[1] is None
        if silent:
            while end < len(events) and (events[end] is None or events[end][1] is None):
                end += 1
            notes.append((0xFF, end - pos, pos))
        else:
            while end < len(events) and events[end] is not None and events[end][1] is not None and events[end][2] != 0:
                end += 1
            _, audf, bits, cents = nearest(mus.freq(event[1]), clock)
            worst = max(worst, abs(cents))
            notes.append((bits | audf, end - pos, pos))
        pos = end
    # jiffies are sixtieths: a PAL console's frames are longer
    scale = rate / 60.0
    out, carry = [], 0.0
    for pitch, count, begin in notes:
        exact = count * scale + carry
        frames = max(1, round(exact))
        carry = exact - frames
        while frames > 255:
            out.append((pitch, 255, begin))
            frames -= 255
        out.append((pitch, frames, begin))
    return out, loop_at, worst, len(events)


def stream(notes, loop_at, first):
    pitch, dur, index = [], [], {}
    for note, frames, begin in notes:
        index.setdefault(begin, first + len(pitch))
        pitch.append(note)
        dur.append(frames)
    pitch.append(0xFD)
    dur.append(index.get(loop_at, first))
    return pitch, dur


def main():
    out_dir = sys.argv[1]
    pal = len(sys.argv) > 2 and sys.argv[2] not in ("", "0")
    clock, rate = (TIA_PAL, 50) if pal else (TIA_NTSC, 60)
    loud_tab, freq_tab = [0xFF], [0]
    defs = ["; GENERATED by tools/a26/mksnd.py -- do not edit."]
    for name, steps in cues():
        defs.append("SFX_%-9s EQU     %d" % (name, len(loud_tab)))
        for audc, audf, loud in pokey(steps, clock):
            loud_tab.append((audc << 4) | max(0, min(15, loud)))
            freq_tab.append(max(0, min(31, audf)))
        loud_tab.append(0xFF)
        freq_tab.append(0)
    assert len(loud_tab) <= 255, len(loud_tab)
    song = mus.parse(os.path.join(HERE, "..", "..", "music", "title.txt"))
    tune, tune_loop, worst1, jiffies = voice(song, 2, clock, rate)
    bass, bass_loop, worst2, _ = voice(song, 1, clock, rate)
    tune_notes, tune_durs = stream(tune, tune_loop, 1)
    bass_notes, bass_durs = stream(bass, bass_loop, 1)
    assert len(tune_notes) < 255 and len(bass_notes) < 255, (len(tune_notes), len(bass_notes))
    defs.append("MUS_TITLE     EQU     1")
    defs.append("BAS_TITLE     EQU     1")
    lines = ["; GENERATED by tools/a26/mksnd.py -- do not edit.",
             "SNDCV:  db      " + ",".join("$%02X" % val for val in loud_tab),
             "SNDFR:  db      " + ",".join(str(val) for val in freq_tab),
             "TNOTE:  db      0," + ",".join("$%02X" % val for val in tune_notes),
             "TDUR:   db      0," + ",".join(str(val) for val in tune_durs),
             "BNOTE:  db      0," + ",".join("$%02X" % val for val in bass_notes),
             "BDUR:   db      0," + ",".join(str(val) for val in bass_durs)]
    open(os.path.join(out_dir, "snd.inc"), "w").write("\n".join(lines) + "\n")
    open(os.path.join(out_dir, "snddefs.inc"), "w").write("\n".join(defs) + "\n")
    print("mksnd: %d effect steps; the title: %d + %d notes, %.1f s, worst %.0f and %.0f cents"
          % (len(loud_tab), len(tune), len(bass), jiffies / 60, worst1, worst2))


if __name__ == "__main__":
    main()
