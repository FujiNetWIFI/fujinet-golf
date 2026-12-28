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
    } else tapped = tap;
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
// called with it when it changes. scrolls: until it is zoomed, one finger scrolls
// the page.
function makeZoom(elem, most, redraw, scrolls) {
  const zoom = { x: 0, y: 0, k: 1, moved: false, fit, hold };
  let from = null;

  function set(next) {
    Object.assign(zoom, next);
    hold();
  }
  // hold keeps the picture on its place, also after that changed size
  function hold() {
    zoom.x = clamp(zoom.x, elem.clientWidth * (1 - zoom.k), 0);
    zoom.y = clamp(zoom.y, elem.clientHeight * (1 - zoom.k), 0);
    elem.style.touchAction = scrolls && zoom.k === 1 ? "pan-y" : "none";
    elem.classList.toggle("zoomed", zoom.k > 1);
    redraw(zoom);
  }
  function fit() { set({ x: 0, y: 0, k: 1 }); }

  watchPointers(elem, {
    begin(at, event) { zoom.moved = false; from = event.button ? null : at; },
    move(at, event, held) {
      if (!held || !from) return;
      if (!zoom.moved && Math.hypot(at[0] - from[0], at[1] - from[1]) < (event.pointerType === "touch" ? STILL_PX : 4)) return;
      zoom.moved = true; // the click that follows is not one
      if (zoom.k > 1) set({ x: zoom.x + at[0] - from[0], y: zoom.y + at[1] - from[1] });
      from = at;
    },
    end() { from = null; },
    cancel() { from = null; },
    pinch(was, now, scale) { zoom.moved = true; set(zoomed(zoom, was, now, scale, 1, most)); },
    twice() { if (elem.dataset.twice !== "no") fit(); },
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
function zoomPicture(frame, img, scrolls) {
  img.draggable = false;
  img.style.transformOrigin = "0 0";
  return makeZoom(frame, 16, (zoom) => {
    img.style.transform = zoom.k === 1 ? "" : "translate(" + zoom.x + "px, " + zoom.y + "px) scale(" + zoom.k + ")";
  }, scrolls);
}
