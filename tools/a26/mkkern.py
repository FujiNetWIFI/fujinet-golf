#!/usr/bin/env python3
"""mkkern.py OUTDIR -- the Atari 2600 client's picture kernels, generated:
OUTDIR/kernaim.inc and OUTDIR/kernswing.inc (a kernel bank includes one).

THE PICTURE is eighty rows of two scanlines. A row is eight bytes in the
cartridge's planes: COLUBK, COLUPF, then PF0 PF1 PF2 for the left half and
for the right (server/internal/vcs). The planes are three pages; a page's
rows end at its last byte, so the index that walks a page runs out with it:

    zone A   rows  0-23   RA = $1800, X = 64..248
    zone B   rows 24-55   RB = $1900, X =  0..248
    zone C   rows 56-79   RC = $1A00, X = 64..248

X is the row's offset in its page, Y the row's number (the things that
stand on the picture are read through pointers, (ptr),y), A carries every
byte: there is no register to spare, so each store follows its load.

  line A  the row's two colours in the blank (COLUBK from A, loaded on the
          line before), the six playfield stores, each inside its window;
          the pole's missile from the left PF0 byte's bit 1 (the TIA takes
          PF0's high four bits, a missile's enable bit 1); then, in the
          line's last third, what moves
  line B  the six playfield stores again, the next row's player bytes, the
          index, the next row's COLUBK

Every row is 152 cycles and no line waits for the beam (no WSYNC): the
generator counts every instruction and fails if a store leaves its window
or a row is not 152.

Out of a zone's loop the branch is a cycle shorter, and the way into the
next zone has work to do: so a loop's taken branch lands on a few cycles of
padding that the way out does not spend. Zone A's last row loads zone B's
first COLUBK as its "next row's": its index has wrapped to 0, and the byte
at RA+0, one of the client's own, is kept a copy of it.

THE SEAM is the last row of zone B (row 55). Both players are set down
again for the golfer, who stands in zone C: RESP0 on cycle 43 of its second
line and RESP1 on 46 (colour clocks 66 and 75), then an HMOVE written on
cycle 73 of that line (late: no comb, and it moves an object (HM ^ $80) >>
4 clocks LEFT, so every other object holds HM = $80): one clock and two
bring them to 65 and 73. The players become single, and take the golfer's
colour.

Two kernels, a bank each:

  aim     zones A and B: player 1 is the pin's flag, missile 0 the dot (the
          aim mark, or the ball in flight)
  swing   zones A and B: player 0 is the gauge (its row: the fill, exclusive-
          OR the empty gauge, which is solid on the seam's row and so ends
          it; its colour its zone's, loaded for each row), missile 0 its
          falling mark; the flag is not drawn

server/internal/vcs's painter knows when in a row each of these is
written (DotLate, FlagLate): the cycles are checked here.
"""
import os
import sys

# A store completing on cycle c changes the picture at colour clock 3c+2
# (measured in Stella for FujiBarrage's kernel, and what its cartridge
# shows on a console). The left half's stores must land before their first
# pixel and after the right half's last use on the line before; the right
# half's between the two.
WIN = {
    "BK": (1, 22), "INK": (1, 22),
    "PF0L": (1, 21), "PF1L": (1, 27), "PF2L": (1, 37),
    "PF0R": (28, 48), "PF1R": (39, 53), "PF2R": (50, 64),
    "POLE": (1, 26),
    "DOT": (63, 63),         # the model's DotLate
    "FLAG": (58, 58),        # the model's FlagLate
    "LATE": (40, 76),        # a thing at the picture's left: after it is drawn
    "LOWHUE": (72, 72),      # the model's LowLate
    "RESP0": (43, 43), "RESP1": (46, 46),
    "HMOVE": (73, 73),
}
ROW = 152
LINE = 76

BASES = {"A": "RA", "B": "RB", "C": "RC"}


def ins(asm, cyc, win=None, note=""):
    return {"asm": asm, "cyc": cyc, "win": win, "note": note}


def pf(base, off, reg, win):
    return [ins("lda     %s+%d,x" % (base, off), 4), ins("sta     %s" % reg, 3, win)]


def pad(cycles):
    """Cycles that change nothing the kernel keeps (A, X, Y, the carry)."""
    out = []
    if cycles == 1:
        raise ValueError("a pad of one cycle")
    if cycles & 1:
        out.append(ins("bit     MTMP", 3))
        cycles -= 3
    while cycles > 0:
        out.append(ins("nop", 2))
        cycles -= 2
    return out


def line_a(base, pole, tail, over=0):
    """Line A from its cycle 0: A = the row's COLUBK. tail: what moves.
    over: the cycles its last instruction runs into line B."""
    code = [ins("sta     COLUBK", 3, "BK"),
            ins("lda     %s+1,x" % base, 4), ins("sta     COLUPF", 3, "INK"),
            ins("lda     %s+2,x" % base, 4), ins("sta     PF0", 3, "PF0L"),
            ins("sta     %s" % pole, 3, "POLE")]
    code += pf(base, 3, "PF1", "PF1L") + pf(base, 4, "PF2", "PF2L")
    code += pf(base, 5, "PF0", "PF0R") + pf(base, 6, "PF1", "PF1R") + pf(base, 7, "PF2", "PF2R")
    code += tail
    used = sum(item["cyc"] for item in code)
    return code + pad(LINE + over - used)


def walk(name, code, start=0):
    """Check a run of instructions from cycle `start` of a line A; returns
    its end cycle and its lines of assembly."""
    cycle, lines = start, []
    for item in code:
        cycle += item["cyc"]
        ends = cycle % LINE if cycle % LINE else LINE
        if item["win"]:
            low, high = WIN[item["win"]]
            if not low <= ends <= high:
                raise SystemExit("%s: `%s` completes on cycle %d, outside %s %d-%d"
                                 % (name, item["asm"], ends, item["win"], low, high))
        lines.append("        %-28s; %3d %s" % (item["asm"], ends, item["note"]))
    return cycle, lines


def row_loop(name, zone, pole, tail_a, mid_b, tail_b, end, pads):
    """A zone's loop. tail_a: line A's last third. mid_b: line B's stores
    between the right half's PF1 and PF2. tail_b: after the playfield. end:
    the loop's test, before its branch. pads: the cycles the taken branch
    owes."""
    base = BASES[zone]
    code = line_a(base, pole, tail_a)
    code += pf(base, 2, "PF0", "PF0L") + pf(base, 3, "PF1", "PF1L") + pf(base, 4, "PF2", "PF2L")
    code += [ins("lda     %s+5,x" % base, 4), ins("sta     PF0", 3, "PF0R"),
             ins("iny", 2, None, "the next row")]
    # PF1R may not complete before cycle 39: from 30, two cycles to give away
    code += pad(2) + [ins("lda     %s+6,x" % base, 4), ins("sta     PF1", 3, "PF1R")]
    code += mid_b
    used = sum(item["cyc"] for item in code) - LINE
    last = [ins("lda     %s+7,x" % base, 4)]
    need = 50 - (used + 4 + 3)          # PF2R may not complete before 50
    if need > 0:
        last += pad(max(need, 2))
    code += last + [ins("sta     PF2", 3, "PF2R")]
    code += tail_b
    tail = [ins("txa", 2), ins("adc     #8", 2, None, "(the carry is clear)"), ins("tax", 2),
            ins("lda     %s,x" % base, 4, None, "the next row's COLUBK")] + end
    used = sum(item["cyc"] for item in code + tail)
    spare = ROW - used - 3 - pads
    if spare == 1:
        # one cycle cannot be padded: the right half's PF2 store takes four
        for item in code:
            if item["win"] == "PF2R":
                long_store = item
        long_store["asm"], long_store["cyc"] = "DB      $8D,PF2,$00", 4
        long_store["note"] = "sta PF2, the absolute form: a cycle more"
        spare = 0
    if spare < 0:
        raise SystemExit("%s: %d cycles too many with pads %d" % (name, -spare, pads))
    code += pad(spare) + tail
    total, lines = walk(name, code)
    if total + 3 + pads != ROW:
        raise SystemExit("%s: a row of %d cycles" % (name, total + 3 + pads))
    out = ["; ---- %s: rows of zone %s ----" % (name, zone), "%sTOP:" % name]
    out += ["        %-28s; (the taken branch's)" % item["asm"] for item in pad(pads)]
    out.append("%sROW:" % name)
    return out + lines


def seam(name, pole, early, mode):
    """Row 55, zone B's last: entered `early` cycles before its line (the
    loop's branch fell through, its pads unspent). The players are set down
    for the golfer, single and in his colour; the HMOVE that finishes it is
    written on cycle 73 of line B. Leaves X = 64 for zone C, A = its first
    COLUBK, the carry clear, on cycle 0 of row 56.

    The aim kernel's: the dot is written as on every row (a ball may lie
    on this one), and player 0 is single already, its missile as wide as
    the dot is. Player 0 takes the golfer's colour on cycle 72: the dot,
    its missile, has it from colour clock 150 of line A on (the model's
    LowLate). The last store runs a cycle into line B, which has a nop to
    give for it."""
    base = "RB"
    code = pad(early) if early != 1 else []
    if mode == "aim":
        code += line_a(base, pole, [ins("lda     (DOTP),y", 5), ins("sta     ENAM0", 3, "DOT"),
                                    ins("lda     LOWC", 3), ins("sta     COLUP1", 3, "LATE"),
                                    ins("sta     COLUP0", 3, "LOWHUE"),
                                    ins("lda     #$00", 2),
                                    ins("sta     NUSIZ1", 3, None, "(into line B)")], over=1)
        code += pf(base, 2, "PF0", "PF0L") + pf(base, 3, "PF1", "PF1L") + pf(base, 4, "PF2", "PF2L")
        code += [ins("lda     %s+5,x" % base, 4), ins("sta     PF0", 3, "PF0R"),
                 ins("iny", 2, None, "row 56"),
                 ins("lda     %s+6,x" % base, 4),
                 ins("DB      $8D,PF1,$00", 4, "PF1R", "sta PF1, the absolute form")]
    else:
        code += line_a(base, pole, [ins("lda     LOWC", 3), ins("sta     COLUP0", 3, "LATE"),
                                    ins("sta     COLUP1", 3, "LATE"),
                                    ins("lda     #$10", 2), ins("sta     NUSIZ0", 3, "LATE"),
                                    ins("lda     #$00", 2), ins("sta     NUSIZ1", 3, "LATE")])
        code += pf(base, 2, "PF0", "PF0L") + pf(base, 3, "PF1", "PF1L") + pf(base, 4, "PF2", "PF2L")
        code += [ins("lda     %s+5,x" % base, 4), ins("sta     PF0", 3, "PF0R"),
                 ins("iny", 2, None, "row 56")]
        code += pad(2)
        code += [ins("lda     %s+6,x" % base, 4), ins("sta     PF1", 3, "PF1R")]
    code += [ins("DB      $8D,RESP0,$00", 4, "RESP0", "sta RESP0, the absolute form: the golfer's left half"),
             ins("sta     RESP1", 3, "RESP1", "and his right"),
             ins("lda     %s+7,x" % base, 4), ins("sta     PF2", 3, "PF2R"),
             ins("ldx     #ZONEA0", 2), ins("clc", 2),
             ins("lda     RC,x", 4, None, "zone C's first COLUBK")]
    if early == 1:
        # a cycle early cannot be padded: the first store takes four
        code[0] = ins("DB      $8D,COLUBK,$00", 4, "BK", "sta COLUBK, the absolute form: a cycle more")
    used = sum(item["cyc"] for item in code) - early
    fill = 2 * LINE - 3 - 3 - used      # then the HMOVE (ends on 73) and three cycles
    if fill < 0 or fill == 1:
        raise SystemExit("%s: the seam has %d cycles before its HMOVE" % (name, fill))
    code += pad(fill)
    code += [ins("sta     HMOVE", 3, "HMOVE", "late: no comb")] + pad(3)
    total, lines = walk(name, code, start=-early)
    if total != 2 * LINE:
        raise SystemExit("%s: the seam ends on cycle %d" % (name, total))
    return ["; ---- %s: the seam, row 55 ----" % name] + lines


def entry(pads_a):
    """From the cycle after a WSYNC: the blank lifts, and zone A's first row
    begins on cycle 0 of the next line (its pads are spent on the way)."""
    total = LINE - pads_a
    for loops in range(12, 0, -1):
        rest = total - 16 - 5 * loops
        if rest == 0 or rest >= 2:
            break
    code = [ins("lda     #0", 2), ins("sta     VBLANK", 3), ins("ldy     #%d" % loops, 2)]
    lines = ["KENTER:"]
    cycle = 0
    for item in code:
        cycle += item["cyc"]
        lines.append("        %-28s; %3d" % (item["asm"], cycle))
    lines += ["KENT1:  dey", "        bne     KENT1"]
    cycle += 5 * loops - 1
    lines.append("        IF      (KENT1>>8) <> ((*)>>8)")
    lines.append('        ERROR   "the kernel\'s entry delay crosses a page"')
    lines.append("        ENDIF")
    code = [ins("ldx     #ZONEA0", 2), ins("ldy     #0", 2), ins("clc", 2)] + pad(rest)
    code += [ins("lda     RA,x", 4, None, "row 0's COLUBK")]
    for item in code:
        cycle += item["cyc"]
        lines.append("        %-28s; %3d %s" % (item["asm"], cycle, item["note"]))
    if cycle != total:
        raise SystemExit("the entry ends on cycle %d, not %d" % (cycle, total))
    return lines


def kernel(mode):
    dot = [ins("lda     (DOTP),y", 5), ins("sta     ENAM0", 3, "DOT")]
    pads_a, pads_b = 3, 0
    if mode == "aim":
        tail_a = dot
        mid_b = []
        tail_b = [ins("lda     (FLAGP),y", 5), ins("sta     GRP1", 3, "FLAG")]
    else:
        # the mark, then the gauge's colour for this row (the beam is past
        # the gauge: the row's second line has it); the gauge's next row
        # where the playfield has cycles to give away
        tail_a = dot + [ins("lda     GHUE,y", 4), ins("sta     COLUP0", 3, "LATE")]
        mid_b = [ins("lda     (FILLP),y", 5), ins("eor     GEMPTY,y", 4), ins("sta     GRP0", 3, "LATE")]
        tail_b = []
    out = entry(pads_a)
    out += row_loop("KZA", "A", "ENAM1", tail_a, mid_b, tail_b, [], pads_a)
    out.append("        bcc     KZATOP")
    out.append("        clc                         ; (these four cycles and the branch's two")
    out.append("        nop                         ;   are the taken branch's time)")
    if 2 + 4 + pads_b != 3 + pads_a:
        raise SystemExit("zone A's way out is not its taken branch's time")
    # zone B stops a row short: its last row is the seam
    out += row_loop("KZB", "B", "ENAM1", tail_a, mid_b, tail_b, [ins("cpy     #ZONELOW-1", 2)], pads_b)
    out.append("        bne     KZBTOP")
    out += seam("KZS", "ENAM1", pads_b + 1, mode)
    golf0 = [ins("lda     (GOLFP0),y", 5), ins("sta     GRP0", 3, "LATE")]
    golf1 = [ins("lda     (GOLFP1),y", 5), ins("sta     GRP1", 3, "LATE")]
    out += row_loop("KZC", "C", "ENAM1", dot, golf0, golf1, [], 0)
    out.append("        bcc     KZCTOP")
    return out


def main():
    out_dir = sys.argv[1]
    for mode in ("aim", "swing"):
        text = ["; GENERATED by tools/a26/mkkern.py -- do not edit: the `%s` kernel." % mode, ""]
        text += kernel(mode)
        with open(os.path.join(out_dir, "kern%s.inc" % mode), "w") as handle:
            handle.write("\n".join(text) + "\n")


if __name__ == "__main__":
    main()
