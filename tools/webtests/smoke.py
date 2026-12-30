# The editor's smoke test: load, draw a pond freehand, plant a row of trees,
# move the pin, look from the fairway, save, test play, publish, reload by
# the edit link.  Run:  tools/webrig.py http://127.0.0.1:PORT/ tools/webtests/smoke.py out
wait("document.getElementById('pas').options.length > 0 && document.getElementById('preview').naturalWidth > 0")
assert js("return course.holes.length") == 1
shot("1-start")

# world yards -> canvas pixels
def at(x, y):
    return js("const s = toScreen([arguments[0], arguments[1]]); return s;", x, y)

# draw a pond right of the fairway by dragging
js("document.querySelector('[data-tool=shape]').click(); document.querySelector('[data-ground=water]').click();")
ring = [at(150 + 18 * __import__('math').sin(a / 10), 240 + 30 * __import__('math').cos(a / 10)) for a in range(0, 63, 2)]
drag(ring)
n = js("return course.holes[0].shapes.length")
assert n == 4, n
assert js("return course.holes[0].shapes[3].k") == "water"
assert js("return groundAt(course.holes[0], 150, 240)") == "water"

# a bunker by clicks, closed with Enter
js("document.querySelector('[data-ground=sand]').click();")
for p in [(70, 380), (78, 392), (70, 402), (62, 392)]:
    click(*at(*p))
key("Enter")
assert js("return course.holes[0].shapes.length") == 5
assert js("return groundAt(course.holes[0], 70, 391)") == "sand"

# a row of trees down the left
js("document.querySelector('[data-tool=tree]').click();")
drag([at(45, y) for y in range(120, 360, 6)])
trees = js("return course.holes[0].trees.length")
assert 8 <= trees <= 40, trees

# undo takes the trees away, redo brings them back
key("z", True)
assert js("return course.holes[0].trees.length") == 0
key("y", True)
assert js("return course.holes[0].trees.length") == trees

# move the pin with the pin tool; select the green and nudge a point
js("document.querySelector('[data-tool=pin]').click();")
click(*at(104, 404))
assert js("return course.holes[0].pin") == [104, 404]
js("document.querySelector('[data-tool=select]').click();")
click(*at(100, 395))
assert js("return sel && sel.type") == "shape"
p0 = js("return course.holes[0].shapes[sel.i].p[0]")
drag([at(*p0), at(p0[0] + 1, p0[1] + 2), at(p0[0] + 2, p0[1] + 4)])
p1 = js("return course.holes[0].shapes[sel.i].p[0]")
assert abs(p1[0] - p0[0] - 2) < 0.6 and abs(p1[1] - p0[1] - 4) < 0.6, (p0, p1)

# the course's name, a second hole, par
js("const n = document.getElementById('cname'); n.focus(); n.value = 'rig test!'; n.dispatchEvent(new Event('input')); n.blur();")
assert js("return course.name") == "RIG TEST"
js("const n = document.getElementById('cauthor'); n.focus(); n.value = 'RIG'; n.dispatchEvent(new Event('input')); n.blur();")
js("document.getElementById('addhole').click();")
assert js("return [course.holes.length, cur]") == [2, 1]
js("document.getElementById('par').value = '5'; document.getElementById('par').dispatchEvent(new Event('change'));")
assert js("return course.holes[1].par") == 5
js("document.getElementById('par').value = '4'; document.getElementById('par').dispatchEvent(new Event('change'));")
js("document.querySelectorAll('#holes button')[0].click();")

# the green's fall: chevrons on every green, an arrow and its label at the pin
js("""window.marks = (x, y, r) => { // how many of the map's pixels near a place on a green are not its plain colour
        const s = toScreen([x, y]), d = window.devicePixelRatio || 1;
        const p = ctx.getImageData((s[0] - r) * d, (s[1] - r) * d, 2 * r * d, 2 * r * d).data;
        let n = 0;
        for (let i = 0; i < p.length; i += 4) if ([152, 216, 96].some((v, j) => Math.abs(v - p[i + j]) > 14)) n++;
        return n; };
      window.arrow = (deg) => { // yellow where its shaft would be
        const s = toScreen(hole().pin), d = window.devicePixelRatio || 1, a = deg * Math.PI / 180;
        const p = ctx.getImageData((s[0] + 18 * Math.sin(a)) * d, (s[1] - 18 * Math.cos(a)) * d, 1, 1).data;
        return p[0] > 180 && p[1] > 140 && p[2] < 120; };""")
def fall(deg, pct):
    for name, value in (("sdir", deg), ("spct", pct)):
        js("const n = document.getElementById(arguments[0]); n.value = arguments[1]; n.dispatchEvent(new Event('change'));", name, value)
def chevrons(x, y):
    return js("return marks(arguments[0], arguments[1], 9)", x, y)
key("Escape")
js("sel = null; hole().shapes.push({k: 'green', s: 1, p: blob(40, 60, 12, 12, 10)}); refresh();")
assert chevrons(40, 60) == 0 and not js("return arrow(90)"), chevrons(40, 60)
fall(90, 2)
assert js("return hole().slope") == {"dir": 90, "pct": 2}
assert js("return [arrow(90), arrow(0), arrow(180), arrow(270)]") == [True, False, False, False]
some = chevrons(40, 60)
assert some > 20 and chevrons(97, 392) > 20, (some, chevrons(97, 392))
shot("9-fall")
fall(90, 4)
assert chevrons(40, 60) > some, "steeper is not closer"
fall(180, 4)
assert js("return [arrow(90), arrow(180)]") == [False, True]
fall(135, 0)                               # the direction is kept, dim
assert js("return hole().slope") == {"dir": 135, "pct": 0}
assert chevrons(40, 60) == 0 and js("return document.getElementById('sdir').value") == "135"
shot("9-fall-flat")
wait("document.getElementById('status').className.includes('good')")   # the server takes 0%
key("z", True)
key("z", True)
assert js("return hole().slope") == {"dir": 180, "pct": 4} and chevrons(40, 60) > some
for deg, pct, k in ((45, 1, 9), (300, 3.5, 24)):
    fall(deg, pct)
    js("view.k = arguments[0]; const p = hole().pin; view.x = canvas.clientWidth / 2 - p[0] * view.k; view.y = canvas.clientHeight / 2 - (hole().l - p[1]) * view.k; draw();", k)
    shot("9-fall-near-%d" % k)
js("fitView(); hole().shapes.pop();")
fall(0, 0)
assert js("return hole().slope === undefined") and not js("return arrow(0)")

# look from the fairway: the preview becomes that spot's
js("document.querySelector('[data-tool=look]').click();")
before = js("return document.getElementById('preview').src")
click(*at(100, 200))
wait("document.getElementById('preview').src !== arguments[0]".replace("arguments[0]", repr(before)))
wait("document.getElementById('status').className.includes('good')")
shot("2-drawn")

# every machine's preview comes back
for name in js("return [...document.getElementById('pas').options].map(o => o.value)"):
    before = js("return document.getElementById('preview').src")
    js("const s = document.getElementById('pas'); s.value = arguments[0]; s.dispatchEvent(new Event('change'));", name)
    wait("document.getElementById('preview').src !== " + repr(before))
js("const s = document.getElementById('pas'); s.value = 'intv'; s.dispatchEvent(new Event('change'));")
js("const s = document.getElementById('pkind'); s.value = 'view'; s.dispatchEvent(new Event('change'));")
import time
time.sleep(1)
shot("3-intv")

# the preview in a window of its own
def opened(n):
    end = time.time() + 10
    while len(windows()) != n:
        assert time.time() < end, "windows: %s, not %d" % (windows(), n)
        time.sleep(0.1)
def pick(menu, value):
    js("const s = document.getElementById(arguments[0]); s.value = arguments[1]; s.dispatchEvent(new Event('change'));", menu, value)
def detach():
    press("#detach")
    opened(2)
    window([h for h in windows() if h != editor][0])
    wait("document.getElementById('preview') && document.getElementById('preview').naturalWidth > 0")
SRC = "document.getElementById('preview').src"
DOCKED = "!away && !document.getElementById('preview').hidden && document.getElementById('away').hidden && document.getElementById('detach').textContent === 'Detach'"

js("window.realOpen = window.open; window.open = () => null;")
press("#detach")
assert "blocked" in js("return document.getElementById('status').textContent")
assert js("return " + DOCKED)
js("window.open = window.realOpen;")

editor = windows()[0]
detach()
pop = [h for h in windows() if h != editor][0]
assert js("return [document.getElementById('pas').value, document.getElementById('pkind').value]") == ["intv", "view"]
for name, w, h in [("small", 460, 320), ("wide", 1300, 420), ("tall", 480, 900)]:
    src = js("return " + SRC)
    size(w, h)
    time.sleep(0.5)
    assert js("return " + SRC) == src, "resizing asked for a picture"
    assert js("return document.documentElement.scrollWidth <= innerWidth && document.documentElement.scrollHeight <= innerHeight")
    shot("6-window-" + name)
print("screen", js("return [screen.availWidth, screen.availHeight]"))
size(500, 600)                             # one that fits the headless screen, to be kept
time.sleep(0.5)
kept = js("return [innerWidth, innerHeight]")
assert js("return JSON.parse(localStorage.getItem('fujinet-golf-preview'))") == kept
src = js("return " + SRC)
pick("pas", "atari")                       # the window's menu moves the panel's
wait(SRC + " !== " + repr(src))
src = js("return " + SRC)
window(editor)
assert js("return document.getElementById('pas').value") == "atari"
assert "blocked" not in js("return document.getElementById('status').textContent")
assert js("return document.getElementById('preview').hidden && !document.getElementById('away').hidden")
shot("7-detached")
pick("pkind", "map")                       # and the panel's the window's
window(pop)
wait("document.getElementById('pkind').value === 'map' && " + SRC + " !== " + repr(src))
src = js("return " + SRC)
window(editor)
key("z", True)                             # an edit shows in the window
window(pop)
wait(SRC + " !== " + repr(src))
src = js("return " + SRC)
window(editor)
key("y", True)
window(pop)
wait(SRC + " !== " + repr(src))
js("location.reload()")                    # reloaded, it connects again
time.sleep(1)
wait("document.getElementById('preview').naturalWidth > 0 && document.getElementById('pkind').value === 'map'")
window(editor)
assert js("return !!away && !away.closed")
window(pop)
js("setTimeout(() => document.getElementById('dock').click(), 50)")
opened(1)
window(editor)
wait(DOCKED)
detach()                                   # closed by hand, it docks; the size was kept
assert js("return [innerWidth, innerHeight]") == kept, (js("return [innerWidth, innerHeight]"), kept)
close()
window(editor)
wait(DOCKED)
detach()                                   # the panel's Dock closes it
window(editor)
press("#detach")
opened(1)
wait(DOCKED)
pick("pkind", "view")

# save, test play, publish
js("document.getElementById('save').click();")
wait("draft.id && location.hash.length > 20")
link = js("return location.href")
js("document.getElementById('try').click();")
wait("document.getElementById('status').textContent.includes('finished every hole')", 60)
js("document.getElementById('publish').click();")
wait("draft.num >= 100", 60)
num = js("return draft.num")
shot("4-published")

# leaving the editor closes the preview's window
detach()
window(editor)
go(url + "view.html")
opened(1)

# the edit link opens the same course again
go(link)
wait("typeof draft !== 'undefined' && draft.num === " + str(num) + " && course.name === 'RIG TEST'")
assert js("return course.holes[0].trees.length") == trees
# and the Open dialog lists it
js("document.getElementById('open').click();")
wait("[...document.querySelectorAll('#courselist button')].some(b => b.textContent.includes('RIG TEST'))")
shot("5-open")
js("document.getElementById('openclose').click();")

# started at the plain address, as an installed app is, it has the course
# and its edit link still
KEPT = "typeof draft !== 'undefined' && draft.num === " + str(num) + " && course.name === 'RIG TEST'"
LINK = "JSON.parse(localStorage.getItem('fujinet-golf-link'))"
go(url + "view.html")
go(url)
wait(KEPT)
assert js("return location.href") == link
# a change made just before it was closed is not lost, and reaches the server
js("commit(); course.author = 'LATE'; changed();")
assert js("return " + LINK + ".unsaved") is True
go(url + "view.html")
go(url)
wait(KEPT + " && course.author === 'LATE' && !dirty")
assert js("return " + LINK + ".unsaved") is False
js("localStorage.clear()")
go(url + "view.html")
go(link)
wait(KEPT + " && course.author === 'LATE'")
# a new course forgets the link; the Open dialog takes it back
js("document.getElementById('new').click();")
assert js("return [draft.id, location.hash, " + LINK + "]") == ["", "", None]
def paste(text):
    js("document.getElementById('open').click(); document.getElementById('linktext').value = arguments[0]; document.getElementById('linkform').requestSubmit();", text)
paste("nonsense")
assert "not an edit link" in js("return document.getElementById('linkerr').textContent")
js("document.getElementById('openclose').click();")
paste(link[:-1] + ("a" if link[-1] != "a" else "b"))
wait("document.getElementById('linkerr').textContent.includes('did not open')")
assert js("return draft.id") == ""
shot("8-link")
js("document.getElementById('openclose').click();")
paste(link)
wait(KEPT + " && !document.getElementById('opendlg').open")
assert js("return location.href") == link
# a server that does not answer costs neither the course nor its link; one
# that no longer has the course gives it up
js("window.realFetch = window.fetch; window.fetch = () => Promise.reject(new Error('offline')); history.replaceState(null, '', location.pathname); start();")
wait("document.getElementById('status').textContent.includes('did not open your course')")
assert js("return [draft.id + '.' + draft.key, course.name]") == [link.split("#")[1], "RIG TEST"]
js("window.fetch = window.realFetch; localStorage.setItem('fujinet-golf-link', JSON.stringify({id: 'gone', key: 'gone'})); history.replaceState(null, '', location.pathname); start();")
wait("document.getElementById('status').textContent.includes('no longer has')")
assert js("return [draft.id, course.name]") == ["", "RIG TEST"]
print("editor smoke test: ok, course", num, "trees", trees)
