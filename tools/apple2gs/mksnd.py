#!/usr/bin/env python3
"""mksnd.py -- the Apple IIgs's sounds (gen/apple2gs/gssnd.s): the waves its
Ensoniq chip plays, the shot's and the screens' sounds, the title's tune
(music/title.txt, tools/intv/mus.py).

    tools/apple2gs/mksnd.py music/title.txt gen/apple2gs/gssnd.s

A step is eight bytes, as snd.s plays them: a wave, a volume, what it gains
a sixtieth (signed), the frequency (two bytes), what that gains (two,
signed), the sixtieths it lasts; a wave of $FF ends a sound. With 32
oscillators the chip makes 26320 samples a second: a wave of 256 bytes
sounds at F / 131072 of that, and the noise is read at F / 512 of it.

The tune is four voices: the tune, a quieter echo of it, the bass, the
drums. Each is a list of notes of three bytes: an instrument (a step
without its frequency), a note (tune_freq's), sixtieths; an instrument of
$FF goes round to the start.
"""
import math
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "intv"))
import mus  # noqa: E402

RATE = 894886.25 / 34
SINE, LEAD, BASS, BELL, NOISE = range(5)
END = 0xFF
ECHO = 16                               # sixtieths behind: two sixteenths


def wave(parts):
    """256 bytes of these harmonics ((which, how loud), ...); never 0,
    which stops the chip"""
    raw = [sum(amp * math.sin(2 * math.pi * num * idx / 256) for num, amp in parts) for idx in range(256)]
    top = max(map(abs, raw))
    return [max(1, min(255, 128 + round(127 * val / top))) for val in raw]


WAVES = {
    SINE: wave([(1, 1)]),
    LEAD: wave([(1, 1), (2, .45), (3, .3), (4, .12), (5, .1)]),
    BASS: wave([(1, 1), (2, .7), (3, .45), (4, .3), (5, .2), (6, .12)]),
    BELL: wave([(1, 1), (3, .35), (6, .3), (9, .12)]),
}


def tone(hertz):
    return round(hertz * 131072 / RATE)


def hiss(hertz):
    """the noise, read at so many samples a second"""
    return round(hertz * 512 / RATE)


def note(name):
    return tone(mus.freq(mus.midi(name, name)))


def step(kind, vol, dvol, freq, dfreq, frames):
    return [kind, vol, dvol & 255, freq & 255, freq >> 8, dfreq & 255, dfreq >> 8 & 255, frames]


# The shot's sounds have two voices, the screens' one.
SOUNDS = [
    # the club: a crack and the ball's knock, then it goes
    ("hit", [step(NOISE, 235, -40, hiss(22000), -30, 5), step(NOISE, 50, -2, hiss(5200), -2, 24)],
     [step(LEAD, 240, -34, tone(980), -tone(120), 7)]),
    ("putt", [step(SINE, 200, -44, tone(1250), -tone(60), 4)], [step(NOISE, 70, -30, hiss(9000), 0, 2)]),
    ("bounce", [step(SINE, 235, -26, tone(190), -tone(11), 9)], [step(NOISE, 90, -26, hiss(3800), -2, 4)]),
    ("sand", [step(NOISE, 190, -11, hiss(11000), -5, 17)], [step(NOISE, 120, -5, hiss(3000), -1, 22)]),
    ("splash", [step(NOISE, 225, -14, hiss(16000), -8, 12), step(NOISE, 90, -2, hiss(7500), -2, 44)],
     [step(SINE, 0, 0, tone(300), 0, 5), step(SINE, 150, -14, tone(420), tone(45), 9),
      step(SINE, 0, 0, tone(300), 0, 3), step(SINE, 120, -12, tone(560), tone(60), 9),
      step(SINE, 80, -9, tone(760), tone(70), 8)]),
    ("tree", [step(BASS, 235, -52, tone(330), -tone(14), 4), step(BASS, 180, -50, tone(260), -tone(10), 4)],
     [step(NOISE, 0, 0, hiss(9000), 0, 5)] +
     [step(NOISE, vol, -vol // 5, hiss(rate), 0, 5) for vol, rate in ((110, 9000), (90, 12000), (70, 10000), (40, 13000))]),
    # the cup: the ball round the liner, then a chime
    ("cup", [step(BASS, vol, -vol // 3, tone(freq), 0, 3) for vol, freq in
             ((190, 610), (160, 540), (180, 640), (140, 560), (170, 660), (120, 580))] +
     [step(BELL, 170, -8, note("C6"), 0, 6), step(BELL, 170, -8, note("E6"), 0, 6),
      step(BELL, 170, -8, note("G6"), 0, 6), step(BELL, 190, -4, note("C7"), 0, 46)],
     [step(SINE, 0, 0, note("C5"), 0, 24)] + [step(BELL, 90, -5, note(name), 0, 14) for name in ("C5", "G5", "E6")]),
    None,
    ("tick", [step(LEAD, 90, -26, tone(1050), 0, 3)], None),
    ("select", [step(BELL, 150, -13, note("E6"), 0, 11)], None),
    ("go", [step(BELL, 150, -7, note("C5"), 0, 6), step(BELL, 150, -7, note("E5"), 0, 6),
            step(BELL, 160, -7, note("G5"), 0, 6), step(BELL, 175, -5, note("C6"), 0, 34)], None),
    ("error", [step(BASS, 190, -6, tone(130), 0, 9), step(BASS, 190, -9, tone(98), 0, 18)], None),
    ("turn", [step(BELL, 140, -8, note("G5"), 0, 7), step(BELL, 150, -8, note("C6"), 0, 7),
              step(BELL, 160, -8, note("E6"), 0, 7), step(BELL, 180, -5, note("G6"), 0, 36)], None),
]

# the tune's: wave, volume, its gain, the frequency's gain
I_REST, I_LEAD, I_ECHO, I_BASS, I_KICK, I_HAT, I_SNARE = range(7)
INSTRUMENTS = [
    (SINE, 0, 0, 0), (LEAD, 96, -2, 0), (LEAD, 34, -1, 0), (BASS, 104, -3, 0),
    (SINE, 210, -18, -tone(9)), (NOISE, 40, -13, 0), (NOISE, 90, -12, -20),
]
KICK, HAT, SNARE = 0, 1, 2              # tune_freq's first
FIRST = 3


def tune(path):
    """the four voices' notes, and the frequencies they use"""
    song = mus.parse(path)
    freqs = [tone(118), hiss(24000), hiss(15000)]
    where = {}

    def freq(midi):
        if midi not in where:
            where[midi] = len(freqs)
            freqs.append(tone(mus.freq(midi)))
        return where[midi]

    lead, bass, drums = [], [], []

    def add(voice, inst, pitch):
        voice.append([inst, pitch, 0])

    for voice in (lead, bass, drums):
        add(voice, I_REST, 0)
    for name in song.order:
        for left, right, at in song.patterns[name]:
            cell = list(left)
            if cell and cell[0] in mus.DRUMS:
                drum = cell.pop(0)
                add(drums, {"K": I_KICK, "H": I_HAT, "S": I_SNARE}[drum], {"K": KICK, "H": HAT, "S": SNARE}[drum])
            if cell and cell[0] == "-":
                add(bass, I_REST, 0)
            elif cell and cell[0] != ".":
                add(bass, I_BASS, freq(mus.midi(cell[0], at) + 12))
            cell = list(right)
            if cell == ["-"]:
                add(lead, I_REST, 0)
            elif cell != ["."]:
                add(lead, I_LEAD, freq(mus.midi(cell[1], at)))
            for voice in (lead, bass, drums):
                voice[-1][2] += song.tempo
    lead, bass, drums = ([each for each in voice if each[2]] for voice in (lead, bass, drums))
    # the echo: the tune ECHO later, an octave under, its end round at its start
    echo = [[I_REST, 0, ECHO]] + [[I_ECHO if inst == I_LEAD else inst, pitch, long] for inst, pitch, long in lead]
    left = ECHO
    while left:
        cut = min(left, echo[-1][2])
        echo[-1][2] -= cut
        left -= cut
        if not echo[-1][2]:
            echo.pop()
    voices = []
    for voice in (lead, echo, bass, drums):
        flat = []
        for inst, pitch, long in voice:     # (a length is a byte)
            flat.append([inst, pitch, min(long, 255)])
            while long > 255:
                long -= 255
                flat.append([I_REST, 0, min(long, 255)])
        voices.append(flat)
    if len({sum(each[2] for each in voice) for voice in voices}) != 1:
        raise SystemExit("the tune's voices differ in length")
    return voices, freqs


def main():
    src, out = sys.argv[1:3]
    lines = ["; GENERATED by tools/apple2gs/mksnd.py: do not edit.",
             "        .export snd_waves, sfx_a, sfx_b, tune_at, tune_freq, tune_inst",
             "SND_COUNT = %d" % len(SOUNDS), "        .export SND_COUNT",
             '        .segment "B1DATA"']

    def data(label, vals):
        if label:
            lines.append(label + ":")
        for idx in range(0, len(vals), 16):
            lines.append("        .byte   " + ", ".join("$%02X" % val for val in vals[idx:idx + 16]))

    lines.append("snd_waves:")
    for num in range(4):
        data(None, WAVES[num])
    for num, which in enumerate("ab"):
        lines.append("sfx_%s:  .addr   %s" % (which, ", ".join(
            "snd_%s_%s" % (each[0], which) if each and each[1 + num] else "snd_none" for each in SOUNDS)))
    lines.append("snd_none: .byte %d" % END)
    for each in SOUNDS:
        for num, which in enumerate("ab"):
            if each and each[1 + num]:
                data("snd_%s_%s" % (each[0], which), [val for one in each[1 + num] for val in one] + [END])
    voices, freqs = tune(src)
    lines.append("tune_at: .addr  " + ", ".join("tune_%d" % num for num in range(4)))
    lines.append("tune_freq: .word " + ", ".join(map(str, freqs)))
    data("tune_inst", [val for kind, vol, dvol, dfreq in INSTRUMENTS
                       for val in (kind, vol, dvol & 255, dfreq & 255, dfreq >> 8 & 255, 0, 0, 0)])
    for num, voice in enumerate(voices):
        data("tune_%d" % num, [val for each in voice for val in each] + [END])
    with open(out, "w") as dest:
        dest.write("\n".join(lines) + "\n")
    print("%s: %.1f s, %d bytes of notes" % (src, sum(each[2] for each in voices[0]) / 60,
                                              sum(3 * len(voice) + 1 for voice in voices)))


if __name__ == "__main__":
    main()
