# The course viewer's test: the list, a search, a course, a hole, every
# machine's picture, standing elsewhere, a shared address, a missing course,
# a copy in the editor.
# Run:  tools/webrig.py http://127.0.0.1:PORT/view.html tools/webtests/viewer.py out
import time


def text(name):
    return js("return document.getElementById(arguments[0]).textContent", name)


def press(name):
    js("document.getElementById(arguments[0]).click()", name)


def choose(name, value):
    js("const s = document.getElementById(arguments[0]); s.value = arguments[1]; s.dispatchEvent(new Event('change'));", name, value)


def picture():
    return js("return document.getElementById('picture').src")


def newer(before):
    wait("document.getElementById('picture').src !== " + repr(before) + " && document.getElementById('picture').complete && document.getElementById('picture').naturalWidth > 0", 20)
    assert text("picnote") == "", text("picnote")


# the list, a search, a sort
wait("document.querySelectorAll('#courselist .course').length >= 2")
assert "SIO SPRINGS" in text("courselist") and "built in" in text("courselist")
shot("v1-list")
js("const s = document.getElementById('search'); s.value = 'creek'; s.dispatchEvent(new Event('input'));")
assert js("return document.querySelectorAll('#courselist .course').length") == 1
js("const s = document.getElementById('search'); s.value = 'zzz'; s.dispatchEvent(new Event('input'));")
assert "No course matches" in text("courselist")
js("const s = document.getElementById('search'); s.value = ''; s.dispatchEvent(new Event('input'));")
choose("sort", "name")
assert js("return document.querySelector('#courselist strong').textContent") == "CARTRIDGE CREEK"

# a course: its card and a map for each hole
js("[...document.querySelectorAll('#courselist .course')].find((row) => row.textContent.includes('SIO SPRINGS')).click()")
wait("!document.getElementById('coursepage').hidden")
assert text("cnum") == "1" and "par 72" in text("cinfo") and "6,653" in text("cinfo"), text("cinfo")
assert js("return document.querySelectorAll('#thumbs canvas').length") == 18
shot("v2-course")

# a hole, by its map
js("document.querySelectorAll('#thumbs a')[2].click()")
wait("!document.getElementById('holepage').hidden")
assert text("hname") == "Hole 3"
newer("")
shot("v3-hole")

# the way the green falls: as steep as the course says, and nothing on a flat one
MARKED = """const kept = hole().slope, prints = [];
  for (const slope of [kept, undefined, {dir: 90, pct: 2}, {dir: 90, pct: 0}]) { hole().slope = slope; paintMap(); prints.push(canvas.toDataURL()); }
  hole().slope = kept; paintMap(); return [prints[1] !== prints[2], prints[1] === prints[3], prints[0] === canvas.toDataURL()];"""
assert js(MARKED) == [True, True, True]
js("window.kept = hole().slope; hole().slope = {dir: 225, pct: 2.5}; paintMap();")
shot("v3-hole-fall")
js("hole().slope = window.kept; paintMap();")

# standing elsewhere, turned: the picture and the address follow
before = picture()
spot = js("return onMap(hole(), box, [hole().w / 2, hole().l / 2])")
js("""const r = canvas.getBoundingClientRect();
      canvas.dispatchEvent(new MouseEvent('click', {clientX: r.left + arguments[0], clientY: r.top + arguments[1], bubbles: true}));""", *spot)
newer(before)
assert "at=" in js("return location.hash") and "Standing" in text("where")
before = picture()
press("right")
newer(before)
assert "turn=15" in js("return location.hash")
shared = js("return location.href")

# every machine draws the golfer's eye from there
names = js("return [...document.getElementById('machine').options].map((one) => one.value)")
assert len(names) >= 25, names
for name in names:
    if name == js("return look.as"):
        continue
    before = picture()
    choose("machine", name)
    newer(before)
choose("machine", "nes")
time.sleep(1)
shot("v4-turned-nes")
for kind in ("putt", "map"):
    before = picture()
    choose("kind", kind)
    newer(before)

# the arrow keys, and the machine kept from hole to hole
key("ArrowRight")
wait("document.getElementById('hname').textContent === 'Hole 4'")
assert js("return look.as") == "nes"
assert js("return look.at") is None
js("history.back()")
wait("document.getElementById('hname').textContent === 'Hole 3'")

# the shared address opens the same view on a fresh page
go(url + "?fresh")
js("location.href = arguments[0]", shared)
wait("typeof look !== 'undefined' && look.turn === 15 && look.at && document.getElementById('picture').naturalWidth > 0")

# what is not there says so
js("location.hash = '#99999'")
wait("document.getElementById('status').textContent.includes('no course 99999')")
js("location.hash = '#2/40'")
wait("document.getElementById('status').textContent.includes('has 9 holes')")

# a phone's width
phone = js("""const f = document.createElement('iframe'); f.id = 'phone'; f.style.cssText = 'position:fixed;inset:0;width:390px;height:844px;border:0;z-index:9;background:#000';
              f.src = arguments[0].replace('?', '?phone&'); document.body.appendChild(f); return f.src""", url + "?#1/3")
wait("document.getElementById('phone').contentDocument.getElementById('picture') && document.getElementById('phone').contentDocument.getElementById('picture').naturalWidth > 0")
for name, where in (("v5-phone-hole", "#1/3"), ("v6-phone-course", "#1"), ("v7-phone-list", "#")):
    js("document.getElementById('phone').contentWindow.location.hash = arguments[0]", where)
    time.sleep(1)
    wide = js("return document.getElementById('phone').contentDocument.documentElement.scrollWidth")
    assert wide <= 390, (name, wide)
    shot(name)

# a copy in the editor
go(url.replace("view.html", "") + "#copy=2")
wait("typeof course !== 'undefined' && course && course.name === 'CARTRIDGE CREEK' && course.holes.length === 9")
assert js("return draft.id") == ""
print("viewer test: ok,", len(names), "machines")
