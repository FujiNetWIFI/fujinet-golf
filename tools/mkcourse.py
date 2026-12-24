#!/usr/bin/env python3
"""Draft a course from a table of holes: the starting point for the courses
in courses/, which are then finished in the editor.

    tools/mkcourse.py sio-springs > server/courses/sio-springs.json

Each hole is a line of the table: par, yards, how far its middle bends
(yards: negative left), water (none, pondl, pondr, creek, front), bunkers by
the green, fairway bunkers, the green's fall (heading degrees, per cent).
The names and the layouts are our own: no real course is copied.
"""
import json
import math
import random
import sys

COURSES = {
    "sio-springs": ("SIO SPRINGS", "FUJINET", 1986, [
        (4, 372, 0, "none", 2, 1, (90, 1.0)),
        (5, 512, -45, "pondl", 2, 2, (200, 1.5)),
        (3, 158, 0, "front", 1, 0, (0, 0)),
        (4, 405, 38, "none", 3, 1, (270, 2.0)),
        (4, 348, -28, "creek", 1, 0, (135, 1.0)),
        (3, 187, 0, "none", 3, 0, (45, 2.5)),
        (5, 538, 55, "pondr", 2, 2, (180, 1.0)),
        (4, 388, -18, "none", 2, 2, (300, 1.5)),
        (4, 426, 24, "front", 2, 1, (0, 0)),
        (4, 361, 30, "none", 2, 1, (225, 1.5)),
        (3, 142, 0, "pondr", 2, 0, (90, 2.0)),
        (5, 496, -60, "creek", 3, 1, (0, 1.0)),
        (4, 414, 0, "pondl", 1, 2, (315, 2.0)),
        (4, 337, 42, "none", 3, 0, (160, 2.5)),
        (3, 203, 0, "none", 2, 0, (270, 1.0)),
        (4, 395, -35, "pondr", 2, 1, (60, 1.5)),
        (5, 548, 30, "front", 3, 2, (0, 0)),
        (4, 432, -22, "creek", 2, 2, (200, 2.0)),
    ]),
    "cartridge-creek": ("CARTRIDGE CREEK", "FUJINET", 5200, [
        (4, 318, 0, "none", 1, 0, (0, 0)),
        (3, 134, 0, "none", 1, 0, (90, 1.0)),
        (4, 352, 26, "creek", 1, 1, (0, 0)),
        (5, 468, -34, "none", 2, 1, (180, 1.0)),
        (3, 166, 0, "pondl", 1, 0, (0, 0)),
        (4, 341, -20, "none", 2, 0, (270, 1.5)),
        (4, 376, 32, "pondr", 1, 1, (0, 0)),
        (3, 121, 0, "front", 0, 0, (45, 1.0)),
        (5, 482, 20, "creek", 2, 1, (135, 1.5)),
    ]),
}


def blob(rng, x, y, rx, ry, n=9, wobble=0.18, turn=0.0):
    pts = []
    for i in range(n):
        a = 2 * math.pi * i / n
        k = 1 + rng.uniform(-wobble, wobble)
        px, py = rx * k * math.sin(a), ry * k * math.cos(a)
        pts.append([round(x + px * math.cos(turn) - py * math.sin(turn), 1),
                    round(y + px * math.sin(turn) + py * math.cos(turn), 1)])
    return pts


def hole(rng, par, yards, bend, water, greenside, fairway_b, slope):
    margin = 82
    w = 2 * margin + abs(bend)
    length = yards + 70
    tx = margin + (abs(bend) if bend < 0 else 0)
    tee = (tx, 28.0)
    green = (tx + rng.uniform(-6, 6), 28.0 + yards)
    ctl = (tx + 2 * bend, 28.0 + yards * rng.uniform(0.5, 0.6))

    def path(t):
        a, b, c = (1 - t) ** 2, 2 * t * (1 - t), t * t
        return (a * tee[0] + b * ctl[0] + c * green[0], a * tee[1] + b * ctl[1] + c * green[1])

    # the path by distance
    steps = [path(i / 400) for i in range(401)]
    dist = [0.0]
    for i in range(1, 401):
        dist.append(dist[-1] + math.dist(steps[i - 1], steps[i]))

    def at(d):
        d = max(0.0, min(dist[-1], d))
        for i in range(1, 401):
            if dist[i] >= d:
                k = (d - dist[i - 1]) / max(1e-9, dist[i] - dist[i - 1])
                p, q = steps[i - 1], steps[i]
                n = math.dist(p, q) or 1
                return (p[0] + (q[0] - p[0]) * k, p[1] + (q[1] - p[1]) * k), ((q[0] - p[0]) / n, (q[1] - p[1]) / n)
        return steps[-1], (0.0, 1.0)

    total = dist[-1]
    gr = rng.uniform(10, 14)
    shapes = []
    phase = rng.uniform(0, 6)

    def half(d):
        return 17 + 5 * math.sin(d / 55 + phase) + (3 if par == 5 else 0)

    # the fairway: a ribbon along the path
    start = 62 if par > 3 else total - 34
    end = total - gr + 3
    left, right = [], []
    d = start
    while d <= end:
        (px, py), (dx, dy) = at(d)
        hw = half(d) * (0.55 if par == 3 else 1)
        taper = min(1.0, (d - start) / 14 + 0.45, (end - d) / 14 + 0.6)
        hw *= taper
        left.append([round(px - dy * hw, 1), round(py + dx * hw, 1)])
        right.append([round(px + dy * hw, 1), round(py - dx * hw, 1)])
        d += 16
    shapes.append({"k": "fairway", "s": 1, "p": left + right[::-1]})
    # the tee box
    shapes.append({"k": "fairway", "p": [[tee[0] - 5, tee[1] - 6], [tee[0] + 5, tee[1] - 6], [tee[0] + 5, tee[1] + 7], [tee[0] - 5, tee[1] + 7]]})

    keep = []  # (x, y, r): trees stay clear of these

    # water
    if water in ("pondl", "pondr"):
        side = -1 if water == "pondl" else 1
        d = total * rng.uniform(0.5, 0.72) if par > 3 else total * 0.6
        (px, py), (dx, dy) = at(d)
        off = half(d) + rng.uniform(10, 16) if par > 3 else gr + 14
        rx, ry = rng.uniform(13, 19), rng.uniform(20, 32)
        cx, cy = px + side * dy * (off + rx * 0.5), py - side * dx * (off + rx * 0.5)
        shapes.append({"k": "water", "s": 1, "p": blob(rng, cx, cy, rx, ry, 10, 0.2)})
        keep.append((cx, cy, max(rx, ry) + 6))
    elif water == "creek":
        d = total * rng.uniform(0.42, 0.52)
        (px, py), (dx, dy) = at(d)
        span = half(d) + 60
        pts_a, pts_b = [], []
        for i in range(7):
            u = -span + 2 * span * i / 6
            wob = 6 * math.sin(i * 1.7 + phase)
            wid = 4.5 + 1.5 * math.sin(i * 2.3)
            cx, cy = px + dy * u + dx * wob, py - dx * u + dy * wob
            pts_a.append([round(cx + dx * wid, 1), round(cy + dy * wid, 1)])
            pts_b.append([round(cx - dx * wid, 1), round(cy - dy * wid, 1)])
            keep.append((cx, cy, 9))
        shapes.append({"k": "water", "s": 1, "p": pts_a + pts_b[::-1]})
    elif water == "front":
        d = total - gr - rng.uniform(22, 30)
        (px, py), (dx, dy) = at(d)
        shapes.append({"k": "water", "s": 1, "p": blob(rng, px, py, rng.uniform(24, 34), rng.uniform(9, 12), 10, 0.15, math.atan2(dx, dy) * -1)})
        keep.append((px, py, 34))

    # the green and its bunkers
    turn = rng.uniform(0, 3)
    shapes.append({"k": "green", "s": 1, "p": blob(rng, green[0], green[1], gr, gr * rng.uniform(0.8, 1.1), 10, 0.14, turn)})
    keep.append((green[0], green[1], gr + 9))
    keep.append((tee[0], tee[1], 16))
    spots = [a for a in (-2.2, -1.2, 1.2, 2.2, 3.14)]
    rng.shuffle(spots)
    for a in spots[:greenside]:
        r = rng.uniform(4, 6.5)
        bx, by = green[0] + math.sin(a) * (gr + r + 3.5), green[1] + math.cos(a) * (gr + r + 3.5)
        shapes.append({"k": "sand", "s": 1, "p": blob(rng, bx, by, r, r * rng.uniform(0.7, 1.2), 8, 0.2)})
        keep.append((bx, by, r + 5))
    for i in range(fairway_b):
        d = min(total - 70, max(start + 30, (250 if i == 0 else 215) + rng.uniform(-20, 20))) if par > 3 else total * 0.5
        (px, py), (dx, dy) = at(d)
        side = rng.choice((-1, 1))
        r = rng.uniform(4.5, 7)
        off = half(d) + r * 0.2
        bx, by = px + side * dy * off, py - side * dx * off
        shapes.append({"k": "sand", "s": 1, "p": blob(rng, bx, by, r, r * rng.uniform(1.0, 1.6), 8, 0.2)})
        keep.append((bx, by, r + 6))

    # the pin: on the green, off its middle
    a, r = rng.uniform(0, 6.28), rng.uniform(0, gr * 0.42)
    pin = (round(green[0] + math.sin(a) * r, 1), round(green[1] + math.cos(a) * r, 1))

    # trees down both sides and behind the green
    trees = []

    def plant(x, y):
        if not (4 < x < w - 4 and 4 < y < length - 4):
            return
        for kx, ky, kr in keep:
            if math.hypot(x - kx, y - ky) < kr:
                return
        for tx_, ty_, _, _ in trees:
            if math.hypot(x - tx_, y - ty_) < 5:
                return
        k = rng.choices((0, 1, 2), (55, 35, 10))[0]
        h = (rng.uniform(9, 17), rng.uniform(10, 20), rng.uniform(3, 4.5))[k]
        trees.append([round(x, 1), round(y, 1), k, round(h, 1)])

    d = 20.0
    while d < total + 10:
        (px, py), (dx, dy) = at(d)
        for side in (-1, 1):
            if rng.random() < 0.3:
                continue
            off = (half(d) if par > 3 or d > start else 12) + rng.uniform(11, 46)
            plant(px + side * dy * off + rng.uniform(-3, 3), py - side * dx * off + rng.uniform(-3, 3))
        d += rng.uniform(7, 12)
    for i in range(7):
        plant(green[0] + rng.uniform(-50, 50), green[1] + gr + rng.uniform(12, 32))

    h = {"par": par, "w": round(w, 1), "l": round(length, 1), "tee": [tee[0], tee[1]], "pin": list(pin),
         "shapes": shapes, "trees": trees}
    if slope[1] > 0:
        h["slope"] = {"dir": slope[0], "pct": slope[1]}
    return h


def main():
    name = sys.argv[1]
    title, author, seed, table = COURSES[name]
    rng = random.Random(seed)
    course = {"name": title, "author": author, "holes": [hole(rng, *row) for row in table]}
    out = json.dumps(course, separators=(",", ":"))
    out = out.replace('{"par"', '\n{"par"').replace('"shapes":[', '\n "shapes":[\n  ').replace('},{"k"', '},\n  {"k"').replace('"trees":[', '\n "trees":[')
    print(out)


if __name__ == "__main__":
    main()
