#!/usr/bin/env python3
"""timing.py SHOT.txt -- what a traced shot (steps/timing.steps) says: passes
a frame, how the gauge moved, the aim's run, and from the flight's end to
the next picture. Frames are 50 a second."""
import sys

names = "frame mode aim aimhi bar mark ballx bally passes whole scene playing pose".split()
rows = [dict(zip(names, map(int, line.split()))) for line in open(sys.argv[1])]
for row in rows:
    row["aim"] += row["aimhi"] << 8
gaps = [two["frame"] - one["frame"] for one, two in zip(rows, rows[1:])]
print("%d frames, %d not seen by the trace" % (len(rows), sum(gap - 1 for gap in gaps)))


def span(what, part):
    if len(part) < 2:
        print("  %-22s none" % what)
        return
    frames = part[-1]["frame"] - part[0]["frame"]
    late = [((two["passes"] - one["passes"]) & 255, two["frame"] - one["frame"], one["frame"] - part[0]["frame"])
            for one, two in zip(part, part[1:])]
    passes = sum(one for one, _, _ in late)
    missed = [when for one, two, when in late if one < two]
    print("  %-22s %4d frames, %4d passes, short at %s" % (what, frames, passes, missed[:12]))


rising = [row for row in rows if row["mode"] == 2]
down = [row for row in rows if row["mode"] == 3]
flight = [row for row in rows if row["playing"]]
span("the gauge going up", rising)
steps = [two["bar"] - one["bar"] for one, two in zip(rising, rising[1:])]
print("    its rows a frame: %s" % sorted(set(steps)))
span("the mark falling", down)
marks = [((one["mark"] - two["mark"]) + 128) % 256 - 128 for one, two in zip(down, down[1:])]
print("    its rows a frame: %s" % sorted(set(marks)))
span("the flight", flight)
aimed = [row for row in rows if row["mode"] == 1]
runs, start = [], None
for one, two in zip(aimed, aimed[1:]):
    if one["aim"] != two["aim"]:
        start = start or one
        last = two
    elif start and two["frame"] - last["frame"] > 12:
        runs.append((start, last))
        start = None
for one, two in runs:
    print("  the aim held: %d to %d (quarter pixels) in %d frames" % (one["aim"], two["aim"], two["frame"] - one["frame"]))
if flight:
    end = flight[-1]["frame"]
    dark = next((row["frame"] for row in rows if row["frame"] > end and not row["whole"]), None)
    whole = next((row["frame"] for row in rows if dark and row["frame"] > dark and row["whole"]), None)
    if whole:
        print("  the flight's end to the next scene's start %d ms, to all of it %d ms (the picture itself %d ms)" %
              ((dark - end) * 20, (whole - end) * 20, (whole - dark) * 20))
