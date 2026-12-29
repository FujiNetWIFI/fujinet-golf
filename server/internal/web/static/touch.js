// Fingers, pen and mouse on a map or a picture: the course editor, its
// preview and the course viewer all use this. One finger acts, as the mouse
// does; two move and zoom.
"use strict";

const TWICE_MS = 350, TWICE_PX = 30, STILL_PX = 10;

// watchPointers tells on what happens on elem, places in its own pixels:
//   begin(at, event)        a button or the first finger went down
//   move(at, event, held)   it moved; held: false for a mouse passing over
//   end(event)              it went up
//   cancel()                it never was: a second finger landed, or the
//                           browser took the finger to scroll the page
//   pinch(from, to, scale)  two fingers moved, their middle going from-to
//   tap(at, event)          a finger touched and left (if there is one)
//   twice(at, event)        a double click or a double tap
function watchPointers(elem, on) {
  const down = new Map();    // fingers and buttons: id -> place
  let mode = "";             // "one", "pinch"
  let last = null;           // the pair's middle and spread
  let start = null;          // where and when a finger landed
  let tapped = null;         // the last tap, for a second one
  let touched = -1e9;        // when a finger last went up

  function place(event) {
    const rect = elem.getBoundingClientRect();
    return [event.clientX - rect.left, event.clientY - rect.top];
  }
  function pair() {
    const [one, two] = [...down.values()];
    if (!two) return { mid: one, gap: 0 };
    return { mid: [(one[0] + two[0]) / 2, (one[1] + two[1]) / 2], gap: Math.hypot(one[0] - two[0], one[1] - two[1]) };
  }

  elem.addEventListener("pointerdown", (event) => {
    const at = place(event), finger = event.pointerType === "touch";
    try { elem.setPointerCapture(event.pointerId); } catch (err) { /* not a real pointer */ }
    if (finger && event.isPrimary) { // a new touch: whatever was left over is gone
      if (mode === "one") on.cancel();
      down.clear(); mode = "";
    }
    if (mode && !finger) return;
    down.set(event.pointerId, at);
    if (down.size > 1) {
      if (mode === "one") on.cancel();
      mode = "pinch"; start = tapped = null; last = pair();
      return;
    }
    mode = "one";
    start = finger ? { at, when: event.timeStamp } : null;
    on.begin(at, event);
  });
  elem.addEventListener("pointermove", (event) => {
    const at = place(event);
    if (!down.has(event.pointerId)) { if (!mode && event.pointerType !== "touch") on.move(at, event, false); return; }
    down.set(event.pointerId, at);
    if (mode === "one") {
      if (start && Math.hypot(at[0] - start.at[0], at[1] - start.at[1]) > STILL_PX) start = null;
      on.move(at, event, true);
      return;
    }
    const next = pair();
    on.pinch(last.mid, next.mid, last.gap > 0 && next.gap > 0 ? next.gap / last.gap : 1);
    last = next;
  });
  function lift(event, lost) {
    if (!down.delete(event.pointerId)) return;
    if (event.pointerType === "touch") touched = event.timeStamp;
    if (mode === "pinch") {
      if (down.size) last = pair(); else mode = "";
      return;
    }
    mode = "";
    if (lost) { tapped = null; on.cancel(); return; }
    on.end(event);
    if (event.pointerType !== "touch") return;
    const tap = start && event.timeStamp - start.when < TWICE_MS ? { at: start.at, when: event.timeStamp } : null;
    if (tap && tapped && tap.when - tapped.when < TWICE_MS && Math.hypot(tap.at[0] - tapped.at[0], tap.at[1] - tapped.at[1]) < TWICE_PX) {
      tapped = null;
      on.twice(tap.at, event);
    } else {
      tapped = tap;
      if (tap && on.tap) on.tap(tap.at, event);
    }
  }
  elem.addEventListener("pointerup", (event) => lift(event, false));
  elem.addEventListener("pointercancel", (event) => lift(event, true));
  elem.addEventListener("dblclick", (event) => { // some browsers send it after a double tap too
    if (event.timeStamp - touched > 1000) on.twice(place(event), event);
  });
}

// zoomed is a view {x, y, k} scaled, what was at from going to to.
function zoomed(view, from, to, scale, least, most) {
  const next = clamp(view.k * scale, least, most), by = next / view.k;
  return { k: next, x: to[0] - (from[0] - view.x) * by, y: to[1] - (from[1] - view.y) * by };
}

// makeZoom lets a picture that fills elem be zoomed and moved about, never
// off its place. The {x, y, k} it returns starts as 0, 0, 1; redraw is
// called with it when it changes; a finger's taps go to its onTap. scrolls: until it is zoomed, one finger scrolls
// the page. camera: until it is zoomed, a drag moves that instead.
function makeZoom(elem, most, redraw, scrolls, camera) {
  const zoom = { x: 0, y: 0, k: 1, moved: false, finger: false, onTap: null, fit, hold };
  let from = null;
  let drive = null;          // the drag that moves the camera: where from, which way

  function set(next) {
    Object.assign(zoom, next);
    hold();
  }
  // hold keeps the picture on its place, also after that changed size
  function hold() {
    zoom.x = clamp(zoom.x, elem.clientWidth * (1 - zoom.k), 0);
    zoom.y = clamp(zoom.y, elem.clientHeight * (1 - zoom.k), 0);
    const ready = !!camera && zoom.k === 1 && camera.ready();
    elem.style.touchAction = scrolls && zoom.k === 1 && !ready ? "pan-y" : "none";
    elem.classList.toggle("camera", ready);
    elem.classList.toggle("zoomed", zoom.k > 1);
    redraw(zoom);
  }
  function fit() { set({ x: 0, y: 0, k: 1 }); }

  watchPointers(elem, {
    begin(at, event) {
      zoom.moved = false;
      zoom.finger = event.pointerType === "touch";
      from = event.button ? null : at;
      drive = from && camera && zoom.k === 1 && camera.ready() ? { at, axis: "" } : null;
    },
    move(at, event, held) {
      if (!held || !from) return;
      if (!zoom.moved && Math.hypot(at[0] - from[0], at[1] - from[1]) < (event.pointerType === "touch" ? STILL_PX : 4)) return;
      zoom.moved = true; // the click that follows is not one
      if (drive) { // sideways or along, whichever it began as
        const across = at[0] - drive.at[0], down = at[1] - drive.at[1];
        if (!drive.axis) { drive.axis = Math.abs(across) > Math.abs(down) ? "turn" : "walk"; camera.start(); }
        camera.move(drive.axis, drive.axis === "turn" ? across / elem.clientWidth : down / elem.clientHeight);
      } else if (zoom.k > 1) set({ x: zoom.x + at[0] - from[0], y: zoom.y + at[1] - from[1] });
      from = at;
    },
    end() {
      if (drive && drive.axis) camera.done();
      from = drive = null;
    },
    cancel() {
      if (drive && drive.axis) { camera.move(drive.axis, 0); camera.done(); }
      from = drive = null;
    },
    pinch(was, now, scale) { zoom.moved = true; set(zoomed(zoom, was, now, scale, 1, most)); },
    tap(at) { if (zoom.onTap) zoom.onTap(at); },
    twice() {
      if (elem.dataset.twice === "no") return;
      if (zoom.k === 1 && camera && camera.ready()) camera.face(); else fit();
    },
  });
  elem.addEventListener("wheel", (event) => {
    if (event.deltaY > 0 && !event.ctrlKey && zoom.k === 1) return; // nothing left to zoom: the page scrolls
    event.preventDefault();
    const rect = elem.getBoundingClientRect(), at = [event.clientX - rect.left, event.clientY - rect.top];
    set(zoomed(zoom, at, at, event.deltaY < 0 ? 1.15 : 1 / 1.15, 1, most));
  }, { passive: false });
  new ResizeObserver(hold).observe(elem);
  return zoom;
}

// zoomPicture is makeZoom for an <img> that fills its frame.
function zoomPicture(frame, img, scrolls, camera) {
  img.draggable = false;
  img.style.transformOrigin = "0 0";
  return makeZoom(frame, 16, (zoom) => {
    img.style.transform = zoom.k === 1 ? "" : "translate(" + zoom.x + "px, " + zoom.y + "px) scale(" + zoom.k + ")";
  }, scrolls, camera);
}

const ANGLE = 46;            // a picture's width in degrees (FovH, project/camera.go)
const WALK = 80;             // yards for a drag of the picture's height

// makeCamera moves whoever looks at the picture as it is dragged: the
// ground goes with the finger. ready() says whether the picture is one to
// move in; where() is {hole, at, turn}, turn in degrees right of the pin;
// go(at, turn) puts them there; done() is called when the drag ends.
function makeCamera({ ready, where, go, done }) {
  let from = null;
  const bearing = (one, at) => Math.atan2(one.pin[0] - at[0], one.pin[1] - at[1]) * 180 / Math.PI;
  const around = (deg) => Math.round(((deg % 360 + 540) % 360 - 180) * 2) / 2;
  return {
    ready,
    done,
    start() {
      from = where();
      from.heading = bearing(from.hole, from.at) + from.turn;
    },
    move(axis, part) { // part of the picture's width or height
      if (!part) { go(from.at, from.turn); return; }
      if (axis === "turn") { go(from.at, around(from.turn - part * ANGLE)); return; }
      const far = part * WALK, way = from.heading * Math.PI / 180;
      const at = [clamp(from.at[0] + Math.sin(way) * far, 0, from.hole.w), clamp(from.at[1] + Math.cos(way) * far, 0, from.hole.l)].map((val) => Math.round(val * 10) / 10);
      go(at, around(from.heading - bearing(from.hole, at))); // still looking the same way
    },
    face() { go(where().at, 0); done(); },
  };
}

// makeFilm keeps a picture up with what it shows as that changes: the
// function it returns asks for a new one, ten a second at the most, and an
// older one is never shown after a newer. take() gives the promise of a
// picture of how things are now, or null.
function makeFilm(take, show, failed) {
  let asked = 0, shown = 0, busy = 0, due = 0, timer = 0, stale = false;
  function next() {
    if (!stale || timer || busy > 2) return;
    const early = due - performance.now();
    if (early > 0) { timer = setTimeout(() => { timer = 0; next(); }, early); return; }
    stale = false;
    const taken = take();
    if (!taken) return;
    const mine = ++asked;
    due = performance.now() + 100;
    busy++;
    taken.then((got) => {
      if (mine > shown) { shown = mine; show(got); }
    }, (err) => {
      if (mine !== asked) return;
      if (err.code === 429) { stale = true; due = performance.now() + 700; } else failed(err);
    }).finally(() => { busy--; next(); });
  }
  return () => { stale = true; next(); };
}
