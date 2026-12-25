#!/usr/bin/env python3
"""mksnd.py -- FujiNet Golf's sounds for the NES (src/nes/snd.s): the cues,
the Atari's (src/atari/sound.c) made for the 2A03 by hand, and the title's
tune (music/title.txt through tools/intv/mus.py, as every port has it).

    mksnd.py OUT.s

A cue is steps, on the second pulse, the triangle and the noise channel:

    byte 0   $80 a pulse, $40 a noise, $20 the triangle; its jiffies (1-31)
             (0 ends the cue)
    a pulse's three: $4004's (its width, its volume), then the timer
    a noise's two: $400C's volume, $400E's rate
    the triangle's two: the timer (it has no volume)

The tune is two lists. The melody, a byte an event: its rows << 5 | the note
(0 a rest, 31 the last one held on); 0 ends it and it goes round. The bass, a
byte every two rows: $80 a kick, $40 a hat, and a note. The notes' timers are
in two tables, a 60 Hz console's and a PAL one's, whose chip is slower (the
triangle's note is an octave under the pulses' for a timer).
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "intv"))
import mus  # noqa: E402

NTSC, PAL = 1789773.0, 1662607.0
HOLD = 31
THIN, WIDE, SQUARE = 0, 1, 2        # a pulse's width: an eighth, a quarter, a half


def timer(freq, clock=NTSC, chan=16):
    return max(8, min(2047, round(clock / (chan * freq)) - 1))


def pokey(audf):
    """a pure POKEY tone's pitch at the 64 kHz clock (the Atari's numbers)"""
    return 63921.0 / (2 * (audf + 1))


def step(frames, tone=None, hiss=None, low=None):
    """tone: (Hz, volume, width); hiss: (rate 0-15, volume); low: Hz"""
    out = [(0x80 if tone else 0) | (0x40 if hiss else 0) | (0x20 if low else 0) | frames]
    if tone:
        per = timer(tone[0])
        out += [tone[2] << 6 | 0x30 | tone[1], per & 255, per >> 8]
    if hiss:
        out += [0x30 | hiss[1], hiss[0]]
    if low:
        per = timer(low, chan=32)
        out += [per & 255, per >> 8]
    return out


def chime(freq, vol, last, frames):
    """a bell's note, dying away"""
    count = max(1, frames // 2)
    return [step(2, tone=(freq, round(vol + (last - vol) * num / max(1, count - 1)), SQUARE)) for num in range(count)]


SHOT = {        # SND_* (src/proto.h), in order
    "none": [],
    "hit": [step(1, hiss=(2, 15), low=700), step(1, tone=(1500, 13, WIDE), hiss=(4, 11), low=380),     # a crack
            step(1, tone=(900, 9, WIDE), hiss=(6, 7), low=210), step(2, tone=(600, 5, WIDE), hiss=(8, 4)),
            step(3, hiss=(9, 2))],
    "putt": [step(1, tone=(1100, 9, SQUARE), low=520), step(1, tone=(790, 5, SQUARE), low=390), step(1, tone=(790, 2, SQUARE))],
    "bounce": [step(1, hiss=(11, 7), low=190), step(2, hiss=(12, 4), low=140), step(2, low=100)],      # a thud
    "sand": [step(2, hiss=(5, 9)), step(3, hiss=(6, 7)), step(4, hiss=(8, 4)), step(5, hiss=(9, 2))],  # a puff
    "splash": [step(1, hiss=(3, 13), low=260), step(3, hiss=(5, 13), low=180), step(4, hiss=(7, 10)), step(5, hiss=(8, 8)),
               step(6, hiss=(9, 6)), step(8, hiss=(10, 4)), step(10, hiss=(11, 2)),
               step(2, tone=(620, 4, SQUARE)), step(2, tone=(820, 3, SQUARE))],
    "tree": [step(1, tone=(420, 10, SQUARE), hiss=(8, 8), low=320), step(2, tone=(300, 6, SQUARE), low=230),    # a knock, leaves
             step(3, hiss=(4, 5)), step(2, tone=(260, 5, SQUARE), low=200), step(4, hiss=(5, 4)), step(6, hiss=(6, 2))],
    "cup": [step(2, tone=(1040, 9, WIDE), low=520), step(2, tone=(700, 6, WIDE), low=350),             # a rattle, a chime
            step(2, tone=(1040, 8, WIDE), low=520), step(3, tone=(520, 6, WIDE), low=260), step(3, tone=(780, 3, WIDE))]
           + chime(mus.freq(72), 9, 6, 6) + chime(mus.freq(76), 10, 7, 6) + chime(mus.freq(79), 11, 8, 6)
           + chime(mus.freq(84), 12, 1, 24),
    "roll": [],
}
SCREENS = {     # UI_* (sound.h), in order
    "tick": [step(1, tone=(pokey(60), 6, WIDE)), step(1, tone=(pokey(60), 2, WIDE))],
    "select": [step(2, tone=(pokey(47), 8, WIDE)), step(2, tone=(pokey(47), 3, WIDE))],
    "go": chime(mus.freq(76), 10, 7, 6) + chime(mus.freq(81), 10, 7, 6) + chime(mus.freq(84), 11, 1, 16),
    "error": [step(5, tone=(110, 9, SQUARE), hiss=(12, 5)), step(2), step(6, tone=(98, 9, SQUARE), hiss=(13, 5))],
    "turn": chime(mus.freq(72), 8, 7, 6) + chime(mus.freq(76), 9, 8, 6) + chime(mus.freq(79), 10, 9, 6)     # our turn
            + chime(mus.freq(84), 12, 1, 20),
}


def tune(song):
    melody, bass, base = [], [], []     # (note or 0, rows); (drum bits, note)
    for pat in song.order:
        for left, right, where in song.patterns[pat]:
            if right == ["."] and melody:
                melody[-1][1] += 1
            elif right in (["-"], ["."]):
                melody.append([0, 1])
            else:
                assert right[0] == "t", where
                melody.append([mus.midi(right[1], where), 1])
            base.append((left, where))
    for num in range(0, len(base), 2):
        cell, where = list(base[num][0]), base[num][1]
        assert base[num + 1][0] == ["."], where
        bits = 0
        if cell[0] in ("K", "H"):
            bits = 0x80 if cell.pop(0) == "K" else 0x40
        note = mus.midi(cell[0], where) if cell and cell[0] not in ("-", ".") else 0
        assert cell != ["."], where
        bass.append((bits, note + 12 if note else 0))       # (an octave up: a television's loudspeaker)
    return melody, bass


def main():
    song = mus.parse(os.path.join(HERE, "..", "..", "music", "title.txt"))
    assert song.loop == 0
    melody, bass = tune(song)
    notes = sorted({note for note, _ in melody if note} | {note for _, note in bass if note})
    assert len(notes) < HOLD
    index = {note: num + 1 for num, note in enumerate(notes)}
    index[0] = 0
    lines = ["; GENERATED by tools/nes/mksnd.py (the cues are in it; the tune is music/title.txt). Do not edit.",
             "        .export sn_shot, sn_ui, tu_melody, tu_bass, tu_lo, tu_hi, tu_palo, tu_pahi, tu_lolo, tu_lohi, tu_lopalo, tu_lopahi",
             "        .exportzp TU_TEMPO, SN_SHOTS, SN_SCREENS",
             "TU_TEMPO = %d" % song.tempo, "SN_SHOTS = %d" % len(SHOT), "SN_SCREENS = %d" % len(SCREENS),
             '        .segment "SOUND"']
    size = 0

    def table(label, values):
        nonlocal size
        lines.append("%s:" % label)
        for pos in range(0, len(values), 16):
            lines.append("        .byte   " + ",".join(str(val) for val in values[pos:pos + 16]))
        size += len(values)

    for kind, cues in (("shot", SHOT), ("ui", SCREENS)):
        lines.append("sn_%s:  .word   " % kind + ", ".join("sn_%s_%s" % (kind, name) if steps else "0" for name, steps in cues.items()))
        size += 2 * len(cues)
        for name, steps in cues.items():
            if steps:
                data = sum(steps, []) + [0]
                assert all(0 <= val < 256 for val in data) and len(data) < 256 and all(0 < one[0] & 31 for one in steps), name
                table("sn_%s_%s" % (kind, name), data)
    data = []
    for note, length in melody:
        what = index[note]
        while length:
            part = min(7, length)
            data.append(part << 5 | what)
            length -= part
            what = HOLD if note else 0
    assert len(data) < 256
    table("tu_melody", data + [0])
    table("tu_bass", [bits | index[note] for bits, note in bass])
    assert len(bass) in (64, 128), len(bass)
    lines.append("        .export TU_BEATS : absolute\nTU_BEATS = %d" % len(bass))
    for label, clock, chan in (("tu_", NTSC, 16), ("tu_pa", PAL, 16), ("tu_lo", NTSC, 32), ("tu_lopa", PAL, 32)):
        pers = [0] + [timer(mus.freq(note), clock, chan) for note in notes]
        table(label + "lo", [per & 255 for per in pers])
        table(label + "hi", [per >> 8 for per in pers])
    with open(sys.argv[1], "w") as out:
        out.write("\n".join(lines) + "\n")
    print("%s: %d bytes of sound data" % (sys.argv[1], size))


if __name__ == "__main__":
    main()
