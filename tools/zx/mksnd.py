#!/usr/bin/env python3
"""mksnd.py -- FujiNet Golf's sounds for the ZX Spectrum
(src/zxspectrum/sound.asm): the cues, the Atari's (src/atari/sound.c) made
for an AY-3-8912 by hand, and the title's tune (music/title.txt through
tools/intv/mus.py, as every port has it).

    mksnd.py OUT.inc

A cue is steps, each a tone, a noise or both on the cue's one channel:

    byte 0   $80 a noise, $40 a tone, the volume (0 ends the cue)
    byte 1   the tone's period, low
    byte 2   its frames (sixtieths) << 4 | the period's high bits
    byte 3   the noise's period, when there is one

A bare 48K's beeper plays the same steps, a burst a frame: its pitch from
the same period, its length from the volume (sound.asm).

The tune is two lists: the melody a byte an event, its rows << 5 | the note
(0 a rest, 31 the last one held on), 0 ends it and it goes round; the
bass a byte every BASS_ROWS rows, $80 a kick, $40 a hat, and a note. A
note's tables: the AY's period, what the beeper's loop adds, and a frame of it.
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "intv"))
import mus  # noqa: E402

CHIP = 1773400 / 16.0       # the 128's AY; a period P is CHIP / P Hz
CPU = 3500000.0
LOOP = 118.8                # the beeper's loop (tu_loop), T-states with the ULA's waits
FRAME = 69888 / CPU
HOLD = 31


def period(freq):
    return max(1, min(4095, round(CHIP / freq)))


def adds(freq):
    """what the beeper's loop adds each turn"""
    return round(freq * 65536 * LOOP / CPU)


def frame(freq):
    """how far into its cycle a wave gets in a frame (65536ths)"""
    return round(freq * 65536 * FRAME) & 65535


def pokey(audf):
    """a pure POKEY tone's pitch at the 64 kHz clock (the Atari's numbers)"""
    return 63921.0 / (2 * (audf + 1))


def tone(freq, vol, frames, noise=0):
    return (freq, vol, frames, noise)


def sweep(one, two, count, vol0, vol1, frames=1, noise=0):
    out = []
    for num in range(count):
        part = num / max(1, count - 1)
        out.append(tone(one * (two / one) ** part, round(vol0 + (vol1 - vol0) * part), frames, noise))
    return out


def noise(per, vol, frames):
    return (0, vol, frames, per)


SHOT = {        # SND_* (src/proto.h), in order
    "none": [],
    "hit": [noise(4, 15, 1), tone(1500, 14, 1, 6)] + sweep(900, 300, 5, 12, 5),                 # a crack
    "putt": [tone(pokey(40), 12, 1), tone(pokey(80), 9, 1), tone(pokey(80), 6, 1)],             # a tap
    "bounce": [tone(170, 13, 2, 24), tone(140, 11, 2), tone(118, 8, 2)],                        # a thud
    "sand": [noise(16, 11, 2), noise(20, 9, 3), noise(25, 7, 4), noise(31, 5, 5)],              # a puff
    "splash": [noise(6, 14, 2), noise(10, 14, 3), noise(15, 12, 4), noise(20, 11, 5), noise(25, 9, 6),
               noise(29, 7, 8), noise(31, 4, 10)],
    "tree": [tone(320, 13, 2, 14), tone(230, 11, 2), noise(9, 9, 3), noise(13, 7, 4), noise(18, 5, 6)],  # a knock, leaves
    "cup": [tone(pokey(per), vol, frames) for per, vol, frames in                               # a rattle, a chime
            ((60, 11, 2), (90, 9, 2), (60, 11, 2), (120, 9, 3), (80, 7, 3), (40, 12, 4), (30, 14, 6), (30, 11, 6),
             (30, 7, 6))],
    "roll": [],
}
SCREENS = {     # UI_* (sound.h), in order
    "tick": [tone(pokey(60), 9, 1)],
    "select": [tone(pokey(47), 11, 3)],
    "go": [tone(pokey(47), 12, 6), tone(pokey(35), 12, 6), tone(pokey(29), 12, 6), tone(pokey(29), 9, 6)],
    "error": [tone(110, 12, 5, 20), tone(98, 11, 5, 20)],
    "turn": [tone(pokey(per), vol, frames) for per, vol, frames in
             ((60, 11, 5), (47, 12, 5), (40, 13, 5), (30, 15, 8), (30, 11, 5), (30, 7, 4))],
}


def cue_lines(kind, cues):
    lines = ["sn_%s:" % kind, "        defw    " + ", ".join("sn_%s_%s" % (kind, name) if steps else "0"
                                                             for name, steps in cues.items()),
             "        defc    SN_%s_N = %d" % (kind.upper(), len(cues))]
    size = 2 * len(cues)
    for name, steps in cues.items():
        if not steps:
            continue
        lines.append("sn_%s_%s:" % (kind, name))
        for freq, vol, frames, hiss in steps:
            assert 1 <= vol <= 15 and 1 <= frames <= 15 and 0 <= hiss <= 31, (name, vol, frames, hiss)
            per = period(freq) if freq else 0
            data = [(0x80 if hiss else 0) | (0x40 if freq else 0) | vol, per & 255, frames << 4 | per >> 8]
            if hiss:
                data.append(hiss)
            lines.append("        defb    " + ", ".join(str(val) for val in data))
            size += len(data)
        lines.append("        defb    0")
        size += 1
    return lines, size


def tune(song):
    melody, bass = [], []       # (note or 0 or HOLD, rows); (drum bits, note)
    base = []
    for pat in song.order:
        for left, right, where in song.patterns[pat]:
            if right == ["."]:
                if melody:
                    melody[-1][1] += 1
                else:
                    melody.append([0, 1])
            elif right == ["-"]:
                melody.append([0, 1])
            else:
                assert right[0] == "t", where
                melody.append([mus.midi(right[1], where), 1])
            base.append((left, where))
    rows = 2
    for num in range(0, len(base), rows):
        cell, where = base[num]
        assert all(more == ["."] for more, _ in base[num + 1:num + rows]), where
        bits, cell = 0, list(cell)
        if cell[0] in ("K", "H"):
            bits = 0x80 if cell.pop(0) == "K" else 0x40
        note = mus.midi(cell[0], where) if cell and cell[0] not in ("-", ".") else 0
        assert not (cell and cell[0] == "."), where
        bass.append((bits, note + 12 if note else 0))       # (an octave up: a television's loudspeaker)
    return melody, bass, rows


def main():
    song = mus.parse(os.path.join(HERE, "..", "..", "music", "title.txt"))
    assert song.loop == 0
    melody, bass, rows = tune(song)
    notes = sorted({note for note, _ in melody if note} | {note for _, note in bass if note})
    assert len(notes) < HOLD
    index = {note: num + 1 for num, note in enumerate(notes)}
    index[0] = 0
    lines = ["; GENERATED by tools/zx/mksnd.py (the cues are in it; the tune is music/title.txt). Do not edit.", "",
             "        defc    TU_TEMPO = %d" % song.tempo, "        defc    TU_BASS = %d" % (song.tempo * rows),
             "        defc    TU_HOLD = %d" % HOLD]
    for num, freq in ((1, 150.0), (2, 100.0)):      # (the kick's two sixtieths)
        lines += ["        defc    TU_KICK_AY%d = %d" % (num, period(freq)),
                  "        defc    TU_KICK_ADD%d = %d" % (num, adds(freq)),
                  "        defc    TU_KICK_FRAME%d = %d" % (num, frame(freq))]
    size = 0
    for kind, cues in (("shot", SHOT), ("ui", SCREENS)):
        more, count = cue_lines(kind, cues)
        lines += more
        size += count
    data = []
    for note, length in melody:
        what = index[note]
        while length:
            part = min(7, length)
            data.append(part << 5 | what)
            length -= part
            what = HOLD if note else 0
    data.append(0)
    beats = [bits | index[note] for bits, note in bass]
    for label, values in (("tu_melody", data), ("tu_bass", beats)):
        lines.append("%s:" % label)
        for pos in range(0, len(values), 16):
            lines.append("        defb    " + ", ".join(str(val) for val in values[pos:pos + 16]))
        size += len(values)
    lines.append("tu_notes:                               ; the AY's period; the beeper's step a turn, and a frame")
    for note in notes:
        lines.append("        defw    %d, %d, %d" % (period(mus.freq(note)), adds(mus.freq(note)),
                                                          frame(mus.freq(note))))
        size += 6
    with open(sys.argv[1], "w") as out:
        out.write("\n".join(lines) + "\n")
    print("%s: %d bytes of sound data" % (sys.argv[1], size))


if __name__ == "__main__":
    main()
