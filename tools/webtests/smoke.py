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

# the edit link opens the same course again
go(url)
go(link)
js("location.reload()")
wait("typeof draft !== 'undefined' && draft.num === " + str(num) + " && course.name === 'RIG TEST'")
assert js("return course.holes[0].trees.length") == trees
# and the Open dialog lists it
js("document.getElementById('open').click();")
wait("[...document.querySelectorAll('#courselist button')].some(b => b.textContent.includes('RIG TEST'))")
shot("5-open")
print("editor smoke test: ok, course", num, "trees", trees)
