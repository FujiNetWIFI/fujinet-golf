# The editor, its preview and the viewer by finger, at a phone's and a
# tablet's size: every tool, a pinch in the middle of things, a touch the
# browser takes away, a turned screen.
# Run:  COARSE=1 tools/webrig.py http://127.0.0.1:PORT/ tools/webtests/touch.py out
import math
import time

HOLE = "course.holes[0]"


def at(xpos, ypos):
    return js("return toScreen([arguments[0], arguments[1]])", xpos, ypos)


def near(one, two, slack=0.01):
    assert all(abs(left - right) <= slack for left, right in zip(one, two)), (one, two)


def tool(name):
    js("document.querySelector('[data-tool=' + arguments[0] + ']').click()", name)


def state():
    return js("return JSON.stringify([course, undo.length, redo.length, drawing, spot, free])")


def spread(target="map"):
    """Two fingers from 40 to 80 pixels apart around one place."""
    wide, tall = js("const elem = document.getElementById(arguments[0]); return [elem.clientWidth, elem.clientHeight]", target)
    mid, row = wide / 2, tall / 2
    pinch([(mid - 20, row), (mid - 30, row), (mid - 40, row)], [(mid + 20, row), (mid + 30, row), (mid + 40, row)], target)
    return mid, row


def resized(wide, tall):
    size(wide, tall)
    time.sleep(0.6)


def fits():
    assert js("return document.documentElement.scrollWidth <= innerWidth && document.documentElement.scrollHeight <= innerHeight"), "the page scrolls"


wait("document.getElementById('pas').options.length > 0 && document.getElementById('preview').naturalWidth > 0")
assert js("return matchMedia('(pointer: coarse)').matches"), "run with COARSE=1"
js("load(newCourse(), true)")
resized(460, 900)
print("phone", js("return [innerWidth, innerHeight, canvas.clientWidth, canvas.clientHeight]"))
fits()
assert js("return canvas.clientWidth === innerWidth && canvas.clientHeight > innerHeight / 2")
assert js("return getComputedStyle(document.getElementById('side')).display") == "none"
assert js("return document.getElementById('status').parentElement.id") == "stage"
shot("t1-phone")

# two fingers zoom about their middle, and change nothing else
was, before = state(), js("return view.k")
mid, row = js("return [canvas.clientWidth / 2, canvas.clientHeight / 2]")
under = js("return toWorld(arguments[0], arguments[1])", mid, row)
spread()
assert abs(js("return view.k") / before - 2) < 0.01
near(js("return toWorld(arguments[0], arguments[1])", mid, row), under, 0.1)
assert state() == was
# and move the map; the finger left behind goes on moving it
old = js("return [view.x, view.y]")
finger("down", 0, 100, 100), finger("down", 1, 160, 100)
finger("move", 0, 110, 120), finger("move", 1, 170, 120)
finger("up", 1, 170, 120)
finger("move", 0, 115, 120)
finger("up", 0, 115, 120)
near(js("return [view.x, view.y]"), [old[0] + 15, old[1] + 20], 0.6)

# a turned screen keeps the zoom and the middle
under, zoom = js("return [toWorld(canvas.clientWidth / 2, canvas.clientHeight / 2), view.k]")
resized(700, 460)
fits()
near(js("return toWorld(canvas.clientWidth / 2, canvas.clientHeight / 2)"), under, 0.6)
assert js("return view.k") == zoom
shot("t2-turned")
resized(460, 900)
js("document.getElementById('fit').click()")
near([js("return view.k")], [before])

# every tool: a second finger takes back what the first began
for name in ("shape", "tree", "tee", "pin", "look", "select"):
    tool(name)
    was = state()
    spot = at(100, 200)
    finger("down", 0, *spot)
    for step in range(1, 5):
        finger("move", 0, spot[0], spot[1] + 12 * step)
    finger("down", 1, spot[0] + 50, spot[1])
    assert state() == was, name
    finger("up", 1, spot[0] + 50, spot[1]), finger("up", 0, *spot)
    assert state() == was, name
    # and so does the browser, taking the finger away
    finger("down", 0, *spot), finger("move", 0, spot[0] + 30, spot[1]), finger("cancel", 0, *spot)
    assert state() == was and js("return drag") is None, name
    js("fitView(); draw()")

# a bunker by taps, with a pinch in the middle of it, then Finish
tool("shape")
js("document.querySelector('[data-ground=sand]').click()")
shapes = js("return " + HOLE + ".shapes.length")
corners = [(40, 200), (70, 200), (70, 230), (40, 230)]
for corner in corners[:2]:
    tap(*at(*corner))
    time.sleep(0.4)
assert js("return document.getElementById('finish').disabled")
spread()
assert js("return drawing.length") == 2
for corner in corners[2:]:
    tap(*at(*corner))
    time.sleep(0.4)
shot("t3-drawing")
press("#finish")
assert js("return " + HOLE + ".shapes.length") == shapes + 1
assert js("return groundAt(" + HOLE + ", 55, 215)") == "sand"
assert js("return document.getElementById('drawing').hidden")
press("#fit")
# Cancel drops one
tap(*at(150, 200))
press("#cancel")
assert js("return [drawing, " + HOLE + ".shapes.length]") == [None, shapes + 1]
# a pond by finger
js("document.querySelector('[data-ground=water]').click()")
swipe([at(160 + 20 * math.sin(step / 8), 300 + 30 * math.cos(step / 8)) for step in range(0, 51, 2)])
assert js("return groundAt(" + HOLE + ", 160, 300)") == "water"

# trees, the tee, the pin, a look
tool("tree")
swipe([at(20, place) for place in range(100, 300, 6)])
trees = js("return " + HOLE + ".trees.length")
assert trees > 5, trees
tool("tee")
tap(*at(104, 30))
near(js("return " + HOLE + ".tee"), [104, 30], 0.11)
tool("pin")
tap(*at(104, 402))
near(js("return " + HOLE + ".pin"), [104, 402], 0.11)
tool("look")
tap(*at(100, 200))
near(js("return spot"), [100, 200], 0.11)

# select the pond; a finger 15 pixels off a point takes it, and it does not jump
tool("select")
tap(*at(160, 300))
assert js("return " + HOLE + ".shapes[sel.i].k") == "water"
spread()
far = js("""const pts = hole().shapes[sel.i].p; let best = 0;
            pts.forEach((one, idx) => { if (one[0] > pts[best][0]) best = idx; }); return [best, pts[best]]""")
idx, point = far
spot = at(*point)
swipe([(spot[0] + 15, spot[1]), (spot[0] + 25, spot[1]), (spot[0] + 45, spot[1])])
zoom = js("return view.k")
near(js("return hole().shapes[sel.i].p[arguments[0]]", idx), [point[0] + 30 / zoom, point[1]], 0.11)
# a double tap on an edge adds a point there
time.sleep(0.5)
middle = js("""const pts = hole().shapes[sel.i].p; let best = null, long = 0;
               pts.forEach((one, idx) => { const two = pts[(idx + 1) % pts.length], gap = Math.hypot(two[0] - one[0], two[1] - one[1]);
                 if (gap > long) { long = gap; best = [(one[0] + two[0]) / 2, (one[1] + two[1]) / 2]; } }); return best""")
js("view.k = 12; view.x = canvas.clientWidth / 2 - arguments[0] * 12; view.y = canvas.clientHeight / 2 - (hole().l - arguments[1]) * 12; fitted = false; sel.pt = -1; draw()", *middle)
spot = js("return toScreen(edgeSpot(outline(hole().shapes[sel.i]), arguments).at)", *middle)
points = js("return hole().shapes[sel.i].p.length")
tap(*spot), tap(*spot)
assert js("return hole().shapes[sel.i].p.length") == points + 1
shot("t4-selected")
press("#del")
assert js("return hole().shapes[sel.i].p.length") == points
press("#fit")

# the sheet: one part at a time
for part in ("course", "hole", "preview"):
    js("document.querySelector('[data-tab=' + arguments[0] + ']').click()", part)
    assert js("return [...document.querySelectorAll('#side section')].filter((one) => one.offsetHeight).map((one) => one.dataset.part)") == [part]
    fits()
    shot("t5-" + part)

# the preview over the screen, zoomed; Back closes it
press("#detach")
wait("document.getElementById('full') && document.getElementById('full').contentDocument.getElementById('preview') && document.getElementById('full').contentDocument.getElementById('preview').naturalWidth > 0")
assert len(windows()) == 1
TOUCH = """const doc = document.getElementById('full').contentDocument, elem = doc.getElementById('screen');
  const send = (kind, num, xpos, ypos) => { const rect = elem.getBoundingClientRect(); elem.dispatchEvent(new (doc.defaultView.PointerEvent)('pointer' + kind,
    {clientX: rect.left + xpos, clientY: rect.top + ypos, pointerId: 10 + num, pointerType: 'touch', isPrimary: num === 0, bubbles: true})); };
  const shown = () => doc.getElementById('preview').style.transform;"""
zoomed = js(TOUCH + """send('down', 0, 200, 300); send('down', 1, 240, 300); send('move', 0, 180, 300); send('move', 1, 260, 300);
  send('up', 1, 260, 300); send('up', 0, 180, 300); return shown()""")
assert "scale(2)" in zoomed, zoomed
js("const menu = document.getElementById('full').contentDocument.getElementById('pas'); menu.value = 'nes'; menu.dispatchEvent(new Event('change'))")
time.sleep(1.5)
assert js(TOUCH + "return shown()") == zoomed, "a new machine lost the zoom"
assert js("return document.getElementById('pas').value") == "nes"
shot("t6-full")
assert js(TOUCH + "for (let num = 0; num < 2; num++) { send('down', 0, 50, 50); send('up', 0, 50, 50); } return shown()") == ""
js("history.back()")
wait("!document.getElementById('full') && !away && !document.getElementById('preview').hidden")
press("#detach")
wait("document.getElementById('full') && away")
js("setTimeout(() => document.getElementById('full').contentDocument.getElementById('dock').click(), 0)")
wait("!document.getElementById('full') && !away")
js("document.getElementById('shut').click()")
assert js("return document.getElementById('side').offsetHeight") == 0

# a tablet, both ways up
resized(1180, 760)
fits()
assert js("return document.getElementById('side').offsetWidth > 0 && document.getElementById('status').parentElement.id === 'side'")
assert js("return document.getElementById('detach').textContent") == "Detach"
shot("t7-tablet")
resized(800, 1100)
print("tablet upright", js("return [innerWidth, innerHeight]"))

# the viewer
resized(460, 900)
go(url + "view.html#1/3")
wait("document.getElementById('picture') && document.getElementById('picture').naturalWidth > 0")
time.sleep(0.5)
assert js("return [canvas.style.touchAction, document.getElementById('frame').style.touchAction]") == ["pan-y", "pan-y"]
whole = js("return box.k")
spread()
near([js("return box.k / arguments[0]", whole)], [2])
assert js("return look.at") is None
assert js("return canvas.style.touchAction") == "none"
old = js("return [box.x, box.y]")
swipe([(200, 200), (185, 215), (170, 230)])
js("canvas.dispatchEvent(new MouseEvent('click', {clientX: 200, clientY: 300, bubbles: true}))")
assert js("return look.at") is None, "a drag stood somewhere"
assert js("return [box.x, box.y]") != old
swipe([(200, 200), (3000, 3000)])         # never off its place
assert js("return near.x <= 0 && near.y <= 0")
finger("down", 0, 150, 250), finger("up", 0, 150, 250)
want = js("const rect = canvas.getBoundingClientRect(); const spot = offMap(hole(), box, 150, 250); canvas.dispatchEvent(new MouseEvent('click', {clientX: rect.left + 150, clientY: rect.top + 250, bubbles: true})); return spot")
near(js("return look.at"), want, 0.4)  # a click is at a whole pixel
spread("frame")
assert "scale(2)" in js("return document.getElementById('picture').style.transform")
time.sleep(1)
shot("t8-viewer")
tap(100, 100, "frame"), tap(100, 100, "frame")
assert js("return document.getElementById('picture').style.transform") == ""
print("touch test: ok, trees", trees)
