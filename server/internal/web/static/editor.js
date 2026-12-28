// FujiNet Golf course editor. No framework, no build step: one canvas, the
// course as plain JSON, and the server for everything that must agree with
// the game (the checks, the previews, the library). How a hole is drawn is
// hole.js, which the course viewer shares.
"use strict";

const LIMITS = { minW: 60, maxW: 500, minL: 60, maxL: 800, maxPts: 200, maxShapes: 64, maxTrees: 250, maxHoles: 18 };
const $ = (id) => document.getElementById(id);
const canvas = $("map");
const ctx = canvas.getContext("2d");

let course = null;
let cur = 0;                 // the hole being edited
let tool = "select";
let ground = "fairway";
let sel = null;              // {type: "shape"|"tree"|"tee"|"pin", i, pt}
let view = { x: 0, y: 0, k: 2 }; // screen = world * k + (x, y), the hole's far end at the top
let drawing = null;          // points of the shape being drawn
let free = false;            // ...by dragging
let drag = null;
let spot = null;             // where the Look tool looks from
let undo = [], redo = [];
let draft = { id: "", key: "", num: 0, version: 0 };
let dirty = false;
let mouse = null;

// ---- the course ----------------------------------------------------------

function round1(v) { return Math.round(v * 10) / 10; }

function blob(x, y, rx, ry, n) {
  const p = [];
  for (let i = 0; i < n; i++) {
    const a = 2 * Math.PI * i / n;
    p.push([round1(x + rx * Math.sin(a)), round1(y + ry * Math.cos(a))]);
  }
  return p;
}

function newHole() {
  return {
    par: 4, w: 200, l: 440, tee: [100, 28], pin: [100, 400],
    shapes: [
      { k: "fairway", s: 1, p: [[82, 95], [80, 200], [84, 300], [90, 378], [110, 378], [116, 300], [120, 200], [118, 95]] },
      { k: "fairway", p: [[95, 22], [105, 22], [105, 35], [95, 35]] },
      { k: "green", s: 1, p: blob(100, 400, 13, 12, 10) },
    ],
    trees: [],
  };
}

function newCourse() {
  return { name: "MY COURSE", author: "ME", holes: [newHole()] };
}

function hole() { return course.holes[cur]; }

function tidy(c) {
  // whatever was loaded: make it the shape the editor expects
  c.name = String(c.name || "").toUpperCase().slice(0, 16);
  c.author = String(c.author || "").toUpperCase().slice(0, 8);
  if (!Array.isArray(c.holes) || !c.holes.length) c.holes = [newHole()];
  c.holes = c.holes.slice(0, LIMITS.maxHoles);
  for (const h of c.holes) {
    h.par = [3, 4, 5].includes(h.par) ? h.par : 4;
    h.w = clamp(+h.w || 200, LIMITS.minW, LIMITS.maxW);
    h.l = clamp(+h.l || 440, LIMITS.minL, LIMITS.maxL);
    if (!Array.isArray(h.tee)) h.tee = [h.w / 2, 28];
    if (!Array.isArray(h.pin)) h.pin = [h.w / 2, h.l - 40];
    h.shapes = (Array.isArray(h.shapes) ? h.shapes : []).filter((s) => s && COLORS[s.k] && Array.isArray(s.p) && s.p.length >= 3);
    h.trees = (Array.isArray(h.trees) ? h.trees : []).filter((t) => Array.isArray(t) && t.length === 4);
  }
  return c;
}

function commit() {
  // call before changing the course: remembers it for undo
  undo.push(JSON.stringify({ course, cur }));
  if (undo.length > 120) undo.shift();
  redo = [];
}

function changed() {
  dirty = true;
  keep();
  refresh();
  later("check", check, 700);
  later("preview", preview, 450);
  later("save", autosave, 4000);
}

// keep leaves the course in this browser with its edit link, for the next
// time: an installed app always starts at the plain address.
function keep() {
  try {
    localStorage.setItem("fujinet-golf-course", JSON.stringify(course));
    if (draft.id) localStorage.setItem("fujinet-golf-link", JSON.stringify({ id: draft.id, key: draft.key, unsaved: dirty }));
    else localStorage.removeItem("fujinet-golf-link");
  } catch (e) { /* full or off */ }
}

function kept(name) {
  try { return JSON.parse(localStorage.getItem("fujinet-golf-" + name)); } catch (e) { return null; }
}

function step(from, to) {
  if (!from.length) return;
  to.push(JSON.stringify({ course, cur }));
  const s = JSON.parse(from.pop());
  course = s.course;
  cur = clamp(s.cur, 0, course.holes.length - 1);
  sel = null; drawing = null;
  changed();
}

const timers = {};
function later(name, fn, ms) {
  clearTimeout(timers[name]);
  timers[name] = setTimeout(fn, ms);
}

// ---- geometry ------------------------------------------------------------

// Ramer-Douglas-Peucker: a freehand line as few points.
function simplify(pts, tol) {
  if (pts.length < 3) return pts;
  let far = 0, at = 0;
  const a = pts[0], b = pts[pts.length - 1];
  const len = Math.hypot(b[0] - a[0], b[1] - a[1]) || 1e-9;
  for (let i = 1; i < pts.length - 1; i++) {
    const d = Math.abs((b[0] - a[0]) * (a[1] - pts[i][1]) - (a[0] - pts[i][0]) * (b[1] - a[1])) / len;
    if (d > far) { far = d; at = i; }
  }
  if (far <= tol) return [a, b];
  return simplify(pts.slice(0, at + 1), tol).slice(0, -1).concat(simplify(pts.slice(at), tol));
}

// ---- drawing -------------------------------------------------------------

function toScreen(p) { return onMap(hole(), view, p); }
function toWorld(sx, sy) { return offMap(hole(), view, sx, sy); }
function fitView() { view = fitHole(hole(), canvas.clientWidth, canvas.clientHeight, 20); }

function draw() {
  wipe(canvas, ctx);
  const h = hole();
  paintHole(ctx, h, view);
  if (sel && sel.type === "tree" && h.trees[sel.i]) {
    treePath(ctx, h, view, h.trees[sel.i]); ctx.strokeStyle = "#ffd24a"; ctx.lineWidth = 2; ctx.stroke();
  }
  if (sel && sel.type === "shape" && h.shapes[sel.i]) {
    const s = h.shapes[sel.i];
    tracePath(ctx, h, view, outline(s)); ctx.strokeStyle = "#ffd24a"; ctx.lineWidth = 2; ctx.stroke();
    s.p.forEach((p, i) => {
      const q = toScreen(p);
      ctx.beginPath(); ctx.arc(q[0], q[1], 5, 0, 7);
      ctx.fillStyle = sel.pt === i ? "#ffd24a" : "#fff"; ctx.fill(); ctx.strokeStyle = "#000"; ctx.lineWidth = 1; ctx.stroke();
    });
  }
  if (drawing && drawing.length) {
    ctx.beginPath();
    drawing.forEach((p, i) => { const q = toScreen(p); i ? ctx.lineTo(q[0], q[1]) : ctx.moveTo(q[0], q[1]); });
    if (mouse && !free) { const q = toScreen(mouse); ctx.lineTo(q[0], q[1]); }
    ctx.strokeStyle = "#fff"; ctx.lineWidth = 2; ctx.stroke();
    if (!free) drawing.forEach((p, i) => { const q = toScreen(p); ctx.beginPath(); ctx.arc(q[0], q[1], i ? 4 : 6, 0, 7); ctx.fillStyle = COLORS[ground]; ctx.fill(); ctx.strokeStyle = "#fff"; ctx.stroke(); });
  }
  if (spot) paintSpot(ctx, h, view, spot, 0);
}

// ---- the panels ----------------------------------------------------------

function refresh() {
  const h = hole();
  if ($("cname") !== document.activeElement) $("cname").value = course.name;
  if ($("cauthor") !== document.activeElement) $("cauthor").value = course.author;
  const holes = $("holes");
  holes.textContent = "";
  course.holes.forEach((_, i) => {
    const b = document.createElement("button");
    b.textContent = i + 1;
    if (i === cur) b.className = "on";
    b.onclick = () => { cur = i; sel = null; drawing = null; spot = null; fitView(); refresh(); preview(); };
    holes.appendChild(b);
  });
  $("holeno").textContent = cur + 1;
  $("par").value = h.par;
  if ($("hw") !== document.activeElement) $("hw").value = h.w;
  if ($("hl") !== document.activeElement) $("hl").value = h.l;
  if ($("sdir") !== document.activeElement) $("sdir").value = h.slope ? h.slope.dir : 0;
  if ($("spct") !== document.activeElement) $("spct").value = h.slope ? h.slope.pct : 0;
  $("yards").textContent = holeYards(h);
  document.querySelectorAll("[data-tool]").forEach((b) => b.classList.toggle("on", b.dataset.tool === tool));
  document.querySelectorAll("[data-ground]").forEach((b) => b.classList.toggle("on", b.dataset.ground === ground));
  $("shapeopts").classList.toggle("show", tool === "shape");
  $("treeopts").classList.toggle("show", tool === "tree" || (sel && sel.type === "tree"));
  const hasSel = !!sel && (sel.type === "shape" || sel.type === "tree");
  $("selopts").classList.toggle("show", hasSel && tool === "select");
  $("selshape").style.display = sel && sel.type === "shape" ? "" : "none";
  if (sel && sel.type === "shape" && h.shapes[sel.i]) {
    $("seltitle").textContent = "Shape " + (sel.i + 1) + " of " + h.shapes.length;
    $("selground").value = h.shapes[sel.i].k;
    $("selsmooth").checked = !!h.shapes[sel.i].s;
  } else if (sel && sel.type === "tree" && h.trees[sel.i]) {
    $("seltitle").textContent = "Tree";
    $("treekind").value = h.trees[sel.i][2];
    $("treeh").value = h.trees[sel.i][3];
    $("treehv").textContent = h.trees[sel.i][3];
  }
  $("undo").disabled = !undo.length;
  $("redo").disabled = !redo.length;
  $("delhole").disabled = course.holes.length < 2;
  $("addhole").disabled = $("duphole").disabled = course.holes.length >= LIMITS.maxHoles;
  $("hint").textContent = {
    select: "Drag a point, a shape, a tree, the tee or the pin. Double-click a shape's edge to add a point. Drag the background to move the map; the wheel zooms.",
    shape: "Click to place points, then press Enter or click the first point. Or hold the button and draw.",
    tree: "Click to plant a tree; drag to plant a row.",
    tee: "Click where the tee is.",
    pin: "Click where the pin is. It must stand on a green.",
    look: "Click a spot to see the hole from there.",
  }[tool];
  showLink();
  draw();
}

function say(text, kind) {
  const s = $("status");
  s.textContent = text;
  s.className = "status " + (kind || "");
}

function showLink() {
  const l = $("link");
  l.textContent = "";
  if (draft.id) {
    const a = document.createElement("a");
    a.href = "#" + draft.id + "." + draft.key;
    a.textContent = "your edit link";
    l.append("Keep ", a, " to change this course later. Anyone who has it can change it.");
    if (draft.num) l.append(" Course number " + draft.num + " (version " + draft.version + ").");
  }
}

// ---- the server ----------------------------------------------------------

// key: a course's edit key, sent as a header so it is in no server's log
async function api(method, url, body, raw, key) {
  const headers = body === undefined ? {} : { "Content-Type": "application/json" };
  if (key) headers["X-Golf-Key"] = key;
  const r = await fetch(url, { method, body: body === undefined ? undefined : JSON.stringify(body), headers });
  if (raw && r.ok) return r.blob();
  const j = await r.json().catch(() => ({ error: r.statusText }));
  if (!r.ok) throw Object.assign(new Error(j.error || r.statusText), { code: r.status });
  return j;
}

async function check() {
  try {
    const r = await api("POST", "api/check", course);
    if (r.ok) say("Par " + r.par + ", " + r.yards.reduce((a, b) => a + b, 0) + " yards. Ready to test play.", "good");
    else say(r.error, "bad");
  } catch (e) { say(e.message, "bad"); }
}

let previewUrl = "";
async function preview() {
  syncPreview();
  const kind = $("pkind").value;
  const body = { hole: hole(), as: $("pas").value || "atari", kind: kind === "spot" ? "view" : kind };
  if (kind === "spot") {
    if (!spot) return;
    body.at = spot;
    if (groundAt(hole(), spot[0], spot[1]) === "green") body.kind = "putt";
  }
  try {
    const blob = await api("POST", "api/preview", body, true);
    if (previewUrl) URL.revokeObjectURL(previewUrl);
    previewUrl = URL.createObjectURL(blob);
    $("preview").src = previewUrl;
    syncPreview();
  } catch (e) { /* the status line already says what is wrong */ }
}

// ---- the preview's own window --------------------------------------------

let away = null;             // the window the preview is in, when detached
let awayTimer = 0;
const BLOCKED = "The browser blocked the preview's window. Allow pop-ups for this page, then Detach again.";

function detachPreview() {
  let size = null;
  try { size = JSON.parse(localStorage.getItem("fujinet-golf-preview")); } catch (e) { /* nothing kept */ }
  const [w, h] = Array.isArray(size) && size[0] >= 200 && size[1] >= 150 ? size : [720, 560];
  if (!window.open("preview.html", "_blank", "popup,width=" + Math.round(w) + ",height=" + Math.round(h))) {
    say(BLOCKED, "bad");
  }
}

// preview.js calls this from the new window, and again if it is reloaded.
function adoptPreview(win) {
  if (away && away !== win) away.close();
  away = win;
  const d = win.document;
  for (const id of ["pas", "pkind"]) {
    d.getElementById(id).onchange = (e) => { $(id).value = e.target.value; preview(); };
  }
  d.getElementById("dock").onclick = dockPreview;
  clearInterval(awayTimer);
  awayTimer = setInterval(() => { if (away.closed) dockPreview(); }, 300);
  if ($("status").textContent === BLOCKED) say("");
  showAway();
  syncPreview();
  return true;
}

function dockPreview() {
  clearInterval(awayTimer);
  const win = away;
  away = null;
  if (win) win.close();
  showAway();
}

function showAway() {
  $("preview").hidden = !!away;
  $("away").hidden = !away;
  $("detach").textContent = away ? "Dock" : "Detach";
  $("detach").title = away ? "Put the preview back here" : "Show the preview in a window of its own";
}

// syncPreview gives the window the panel's menus and picture.
function syncPreview() {
  if (!away || away.closed) return;
  const d = away.document;
  for (const id of ["pas", "pkind"]) {
    const to = d.getElementById(id);
    if (!to) return; // closing or reloading: it asks again
    if (to.options.length !== $(id).options.length) to.innerHTML = $(id).innerHTML;
    to.value = $(id).value;
  }
  if (previewUrl) d.getElementById("preview").src = previewUrl;
  d.title = "Hole " + (cur + 1) + " preview - FujiNet Golf course editor";
}

// saved notes what the server has now; the course may have changed, or
// another been opened, while it was on its way.
function saved(id, sent) {
  if (draft.id !== id) return;
  dirty = JSON.stringify(course) !== sent;
  keep();
}

async function autosave() {
  if (!draft.id || !dirty) return;
  const id = draft.id, sent = JSON.stringify(course);
  try {
    await api("PUT", "api/drafts/" + id, course, false, draft.key);
    saved(id, sent);
  } catch (e) { say("Not saved: " + e.message, "bad"); }
}

async function save() {
  const sent = JSON.stringify(course);
  try {
    if (!draft.id) {
      const r = await api("POST", "api/drafts", course);
      draft = { id: r.id, key: r.key, num: 0, version: 0 };
      history.replaceState(null, "", "#" + r.id + "." + r.key);
    } else {
      await api("PUT", "api/drafts/" + draft.id, course, false, draft.key);
    }
    saved(draft.id, sent);
    say("Saved. Bookmark or copy your edit link, below.", "good");
    showLink();
    return true;
  } catch (e) { say("Not saved: " + e.message, "bad"); return false; }
}

async function testPlay() {
  say("A bot is playing every hole\u2026");
  try {
    const r = await api("POST", "api/check?play=1", course);
    if (r.ok) say("A bot finished every hole. Par " + r.par + ".", "good");
    else say(r.error, "bad");
  } catch (e) { say(e.message, "bad"); }
}

async function publish() {
  if (!(await save())) return;
  say("Checking the course\u2026");
  try {
    const r = await api("POST", "api/drafts/" + draft.id + "/publish", undefined, false, draft.key);
    draft.num = r.num; draft.version = r.version;
    say("Published: course number " + r.num + ". A host types " + r.num + " in the waiting room to play it.", "good");
    showLink();
  } catch (e) { say("Not published: " + e.message, "bad"); }
}

async function openList() {
  const list = $("courselist");
  $("linktext").value = ""; $("linkerr").textContent = "";
  list.textContent = "Loading\u2026";
  $("opendlg").showModal();
  try {
    const courses = await api("GET", "api/courses");
    list.textContent = "";
    for (const c of courses) {
      const b = document.createElement("button");
      const name = document.createElement("span");
      name.textContent = c.num + "  " + c.name;
      const info = document.createElement("small");
      info.textContent = c.author + " \u00b7 " + c.holes + " holes \u00b7 par " + c.par;
      b.append(name, info);
      b.onclick = async () => {
        try {
          load(await api("GET", "api/courses/" + c.num), true);
          $("opendlg").close();
        } catch (e) { say(e.message, "bad"); }
      };
      list.appendChild(b);
    }
  } catch (e) { list.textContent = e.message; }
}

// openDraft opens the course an edit link names. Changes this browser made
// to it and could not send are kept, and sent.
async function openDraft(id, key) {
  const r = await api("GET", "api/drafts/" + id, undefined, false, key);
  const link = kept("link"), mine = kept("course");
  const unsent = !!(link && link.id === id && link.unsaved && mine && mine.holes);
  draft = { id, key, num: r.num, version: r.version };
  load(unsent ? mine : r.draft, false);
  if (unsent) { dirty = true; keep(); autosave(); }
}

// openLink opens the edit link pasted into the Open dialog: an installed
// app has no address bar to put it in.
async function openLink() {
  const m = /(?:^|#)([a-z0-9]+)\.([a-z0-9]+)$/.exec($("linktext").value.trim());
  if (!m) { $("linkerr").textContent = "That is not an edit link."; return; }
  if (dirty && !draft.id && !confirm("Open that course? The one open here has not been saved.")) return;
  await autosave();
  try {
    await openDraft(m[1], m[2]);
    $("opendlg").close();
  } catch (e) { $("linkerr").textContent = "That edit link did not open: " + e.message; }
}

function load(c, fresh) {
  course = tidy(c);
  cur = 0; sel = null; drawing = null; spot = null; undo = []; redo = [];
  if (fresh) draft = { id: "", key: "", num: 0, version: 0 };
  history.replaceState(null, "", draft.id ? "#" + draft.id + "." + draft.key : location.pathname + location.search);
  fitView();
  changed();
  dirty = false;
  keep();
}

// ---- the mouse -----------------------------------------------------------

function pos(e) {
  const r = canvas.getBoundingClientRect();
  return [e.clientX - r.left, e.clientY - r.top];
}

function near(p, q, px) {
  const a = toScreen(p), b = toScreen(q);
  return Math.hypot(a[0] - b[0], a[1] - b[1]) <= px;
}

function hit(w) {
  const h = hole();
  if (sel && sel.type === "shape" && h.shapes[sel.i]) {
    const pts = h.shapes[sel.i].p;
    for (let i = 0; i < pts.length; i++) if (near(pts[i], w, 8)) return { type: "shape", i: sel.i, pt: i };
  }
  if (near(h.pin, w, 9)) return { type: "pin" };
  if (near(h.tee, w, 9)) return { type: "tee" };
  for (let i = h.trees.length - 1; i >= 0; i--) {
    if (Math.hypot(h.trees[i][0] - w[0], h.trees[i][1] - w[1]) <= Math.max(crown(h.trees[i]), 5 / view.k)) return { type: "tree", i };
  }
  for (let i = h.shapes.length - 1; i >= 0; i--) if (inside(outline(h.shapes[i]), w[0], w[1])) return { type: "shape", i, pt: -1 };
  return null;
}

function inHole(w) { const h = hole(); return [round1(clamp(w[0], 0, h.w)), round1(clamp(w[1], 0, h.l))]; }

function plant(w) {
  const h = hole();
  if (h.trees.length >= LIMITS.maxTrees) { say("A hole has at most " + LIMITS.maxTrees + " trees.", "bad"); return false; }
  const p = inHole(w);
  h.trees.push([p[0], p[1], +$("treekind").value, +$("treeh").value]);
  return true;
}

function closeShape() {
  const h = hole();
  let pts = drawing;
  drawing = null;
  if (free) pts = simplify(pts, 1.6);
  free = false;
  if (!pts || pts.length < 3) { draw(); return; }
  if (h.shapes.length >= LIMITS.maxShapes) { say("A hole has at most " + LIMITS.maxShapes + " shapes.", "bad"); draw(); return; }
  commit();
  h.shapes.push({ k: ground, s: $("smooth").checked ? 1 : 0, p: pts.slice(0, LIMITS.maxPts).map((p) => [round1(p[0]), round1(p[1])]) });
  sel = { type: "shape", i: h.shapes.length - 1, pt: -1 };
  changed();
}

canvas.addEventListener("pointerdown", (e) => {
  try { canvas.setPointerCapture(e.pointerId); } catch (err) { /* not a real pointer */ }
  const s = pos(e), w = toWorld(s[0], s[1]), h = hole();
  if (e.button === 1 || e.button === 2) { drag = { pan: true, sx: s[0], sy: s[1], vx: view.x, vy: view.y }; return; }
  switch (tool) {
    case "select": {
      const t = hit(w);
      sel = t;
      if (!t) { drag = { pan: true, sx: s[0], sy: s[1], vx: view.x, vy: view.y }; break; }
      drag = { item: t, from: w, moved: false };
      break;
    }
    case "shape":
      if (drawing && drawing.length >= 3 && near(drawing[0], w, 9)) { closeShape(); break; }
      if (!drawing) drawing = [];
      drawing.push(w);
      drag = { draw: true, sx: s[0], sy: s[1], n: drawing.length };
      break;
    case "tree":
      commit();
      if (plant(w)) { drag = { spray: true, last: w }; changed(); } else undo.pop();
      break;
    case "tee": commit(); h.tee = inHole(w); changed(); break;
    case "pin": commit(); h.pin = inHole(w); changed(); break;
    case "look": spot = inHole(w); $("pkind").value = "spot"; draw(); preview(); break;
  }
  refresh();
});

canvas.addEventListener("pointermove", (e) => {
  const s = pos(e), w = toWorld(s[0], s[1]), h = hole();
  mouse = w;
  $("coords").textContent = Math.round(w[0]) + ", " + Math.round(w[1]) + " yd  \u00b7  " + (w[0] < 0 || w[1] < 0 || w[0] > h.w || w[1] > h.l ? "out of bounds" : groundAt(h, w[0], w[1]));
  if (!drag) { if (drawing) draw(); return; }
  if (drag.pan) { view.x = drag.vx + s[0] - drag.sx; view.y = drag.vy + s[1] - drag.sy; draw(); return; }
  if (drag.draw) {
    // a drag while drawing is a freehand line
    if (!free && Math.hypot(s[0] - drag.sx, s[1] - drag.sy) > 6 && drawing.length === drag.n) free = true;
    if (free) { const l = drawing[drawing.length - 1]; if (Math.hypot(l[0] - w[0], l[1] - w[1]) * view.k > 3) drawing.push(w); draw(); }
    return;
  }
  if (drag.spray) {
    if (Math.hypot(w[0] - drag.last[0], w[1] - drag.last[1]) > Math.max(7, +$("treeh").value * 0.7)) { if (plant(w)) drag.last = w; draw(); }
    return;
  }
  if (drag.item) {
    const dx = w[0] - drag.from[0], dy = w[1] - drag.from[1];
    if (!drag.moved) { if (Math.hypot(dx, dy) * view.k < 3) return; commit(); drag.moved = true; }
    const t = drag.item;
    if (t.type === "tee") h.tee = inHole(w);
    else if (t.type === "pin") h.pin = inHole(w);
    else if (t.type === "tree") { const p = inHole(w); h.trees[t.i][0] = p[0]; h.trees[t.i][1] = p[1]; }
    else if (t.pt >= 0) h.shapes[t.i].p[t.pt] = [round1(w[0]), round1(w[1])];
    else { h.shapes[t.i].p = h.shapes[t.i].p.map((p) => [round1(p[0] + dx), round1(p[1] + dy)]); drag.from = w; }
    draw();
  }
});

canvas.addEventListener("pointerup", () => {
  const d = drag;
  drag = null;
  if (!d) return;
  if (d.draw && free) closeShape();
  if (d.spray || (d.item && d.moved)) changed();
});

canvas.addEventListener("dblclick", (e) => {
  const s = pos(e), w = toWorld(s[0], s[1]), h = hole();
  if (tool === "shape" && drawing) { drawing.pop(); closeShape(); refresh(); return; }
  if (tool !== "select" || !sel || sel.type !== "shape") return;
  // add a point on the nearest edge of the selected shape
  const pts = h.shapes[sel.i].p;
  if (pts.length >= LIMITS.maxPts) return;
  let best = -1, bd = 1e9;
  for (let i = 0; i < pts.length; i++) {
    const a = pts[i], b = pts[(i + 1) % pts.length];
    const l2 = (b[0] - a[0]) ** 2 + (b[1] - a[1]) ** 2 || 1e-9;
    const t = clamp(((w[0] - a[0]) * (b[0] - a[0]) + (w[1] - a[1]) * (b[1] - a[1])) / l2, 0, 1);
    const d = Math.hypot(a[0] + t * (b[0] - a[0]) - w[0], a[1] + t * (b[1] - a[1]) - w[1]);
    if (d < bd) { bd = d; best = i; }
  }
  commit();
  pts.splice(best + 1, 0, [round1(w[0]), round1(w[1])]);
  sel.pt = best + 1;
  changed();
});

canvas.addEventListener("wheel", (e) => {
  e.preventDefault();
  const s = pos(e), w = toWorld(s[0], s[1]);
  view.k = clamp(view.k * (e.deltaY < 0 ? 1.15 : 1 / 1.15), 0.4, 40);
  view.x = s[0] - w[0] * view.k;
  view.y = s[1] - (hole().l - w[1]) * view.k;
  draw();
}, { passive: false });

canvas.addEventListener("contextmenu", (e) => e.preventDefault());

function removeSel() {
  const h = hole();
  if (!sel) return;
  if (sel.type === "shape") {
    commit();
    if (sel.pt >= 0 && h.shapes[sel.i].p.length > 3) { h.shapes[sel.i].p.splice(sel.pt, 1); sel.pt = -1; }
    else { h.shapes.splice(sel.i, 1); sel = null; }
    changed();
  } else if (sel.type === "tree") { commit(); h.trees.splice(sel.i, 1); sel = null; changed(); }
}

window.addEventListener("keydown", (e) => {
  if (["INPUT", "SELECT", "TEXTAREA"].includes(document.activeElement.tagName)) return;
  const k = e.key.toLowerCase();
  if ((e.ctrlKey || e.metaKey) && k === "z") { e.preventDefault(); e.shiftKey ? step(redo, undo) : step(undo, redo); return; }
  if ((e.ctrlKey || e.metaKey) && k === "y") { e.preventDefault(); step(redo, undo); return; }
  if (k === "delete" || k === "backspace") { e.preventDefault(); removeSel(); return; }
  if (k === "enter" && drawing) { closeShape(); refresh(); return; }
  if (k === "escape") { drawing = null; free = false; sel = null; refresh(); return; }
  const t = { v: "select", s: "shape", t: "tree", l: "look" }[k];
  if (t) { setTool(t); }
});

function setTool(t) { tool = t; drawing = null; free = false; refresh(); }

// ---- the buttons ---------------------------------------------------------

document.querySelectorAll("[data-tool]").forEach((b) => b.onclick = () => setTool(b.dataset.tool));
document.querySelectorAll("[data-ground]").forEach((b) => b.onclick = () => { ground = b.dataset.ground; refresh(); });
$("treeh").oninput = () => {
  $("treehv").textContent = $("treeh").value;
  if (sel && sel.type === "tree") { commit(); hole().trees[sel.i][3] = +$("treeh").value; changed(); }
};
$("treekind").onchange = () => { if (sel && sel.type === "tree") { commit(); hole().trees[sel.i][2] = +$("treekind").value; changed(); } };
$("selground").onchange = () => { if (sel && sel.type === "shape") { commit(); hole().shapes[sel.i].k = $("selground").value; changed(); } };
$("selsmooth").onchange = () => { if (sel && sel.type === "shape") { commit(); hole().shapes[sel.i].s = $("selsmooth").checked ? 1 : 0; changed(); } };
function reorder(d) {
  if (!sel || sel.type !== "shape") return;
  const s = hole().shapes, j = sel.i + d;
  if (j < 0 || j >= s.length) return;
  commit();
  [s[sel.i], s[j]] = [s[j], s[sel.i]];
  sel.i = j;
  changed();
}
$("raise").onclick = () => reorder(1);
$("lower").onclick = () => reorder(-1);
$("del").onclick = removeSel;
$("undo").onclick = () => step(undo, redo);
$("redo").onclick = () => step(redo, undo);
function upper(el, set) {
  el.oninput = () => {
    const v = el.value.toUpperCase().replace(/[^A-Z0-9 \-'.]/g, "");
    if (v !== el.value) el.value = v;
    set(v);
    changed();
  };
  el.onfocus = commit;
}
upper($("cname"), (v) => course.name = v);
upper($("cauthor"), (v) => course.author = v);
$("par").onchange = () => { commit(); hole().par = +$("par").value; changed(); };
function size(el, key, lo, hi) {
  el.onchange = () => { commit(); hole()[key] = clamp(Math.round(+el.value || lo), lo, hi); fitView(); changed(); };
}
size($("hw"), "w", LIMITS.minW, LIMITS.maxW);
size($("hl"), "l", LIMITS.minL, LIMITS.maxL);
function slope() {
  commit();
  const pct = clamp(+$("spct").value || 0, 0, 4), dir = ((+$("sdir").value || 0) % 360 + 360) % 360;
  if (pct > 0) hole().slope = { dir, pct }; else delete hole().slope;
  changed();
}
$("sdir").onchange = slope;
$("spct").onchange = slope;
$("addhole").onclick = () => { commit(); course.holes.splice(cur + 1, 0, newHole()); cur++; sel = null; spot = null; fitView(); changed(); };
$("duphole").onclick = () => { commit(); course.holes.splice(cur + 1, 0, JSON.parse(JSON.stringify(hole()))); cur++; sel = null; changed(); };
$("delhole").onclick = () => { if (course.holes.length < 2) return; commit(); course.holes.splice(cur, 1); cur = Math.min(cur, course.holes.length - 1); sel = null; spot = null; fitView(); changed(); };
function moveHole(d) {
  const j = cur + d;
  if (j < 0 || j >= course.holes.length) return;
  commit();
  [course.holes[cur], course.holes[j]] = [course.holes[j], course.holes[cur]];
  cur = j;
  changed();
}
$("holeup").onclick = () => moveHole(-1);
$("holedown").onclick = () => moveHole(1);
$("new").onclick = () => { if (!dirty || confirm("Start a new course? This one stays in your edit link, if you saved it.")) load(newCourse(), true); };
$("open").onclick = openList;
$("openclose").onclick = () => $("opendlg").close();
$("linkform").onsubmit = (e) => { e.preventDefault(); openLink(); };
$("save").onclick = save;
$("try").onclick = testPlay;
$("publish").onclick = publish;
$("export").onclick = () => {
  const a = document.createElement("a");
  a.href = URL.createObjectURL(new Blob([JSON.stringify(course)], { type: "application/json" }));
  a.download = (course.name || "course").toLowerCase().replace(/[^a-z0-9]+/g, "-") + ".json";
  a.click();
  URL.revokeObjectURL(a.href);
};
$("import").onclick = () => $("file").click();
$("file").onchange = async () => {
  const f = $("file").files[0];
  if (!f) return;
  try { load(JSON.parse(await f.text()), true); } catch (e) { say("That file is not a course.", "bad"); }
  $("file").value = "";
};
$("pas").onchange = preview;
$("pkind").onchange = preview;
$("detach").onclick = () => { away ? dockPreview() : detachPreview(); };
window.addEventListener("pagehide", () => { if (away) away.close(); });
window.addEventListener("resize", () => { fitView(); draw(); });
window.addEventListener("beforeunload", (e) => { if (dirty && !draft.id) e.preventDefault(); });

// ---- start ---------------------------------------------------------------

async function start() {
  try {
    const presets = await api("GET", "api/presets");
    for (const p of presets) {
      const o = document.createElement("option");
      o.value = p.name; o.textContent = p.label + " (" + p.w + "\u00d7" + p.h + ")";
      $("pas").appendChild(o);
    }
  } catch (e) { say("The server did not answer: " + e.message, "bad"); }
  const m = /^#([a-z0-9]+)\.([a-z0-9]+)$/.exec(location.hash);
  let trouble = "";
  if (m) {
    try { await openDraft(m[1], m[2]); return; } catch (e) { trouble = "That edit link did not open: " + e.message; }
  }
  const last = kept("course"), link = kept("link");
  const copy = /^#copy=(\d+)$/.exec(location.hash); // the viewer's "Copy to the editor"
  if (copy) {
    const mine = last && last.holes && JSON.stringify(last) !== JSON.stringify(newCourse());
    if (!mine || confirm("Start a copy of course " + copy[1] + "? It replaces the course open in this browser, " + (last.name || "unnamed") + ", unless you have its edit link or a file of it.")) {
      try {
        load(await api("GET", "api/courses/" + copy[1]), true);
        say("A copy of course " + copy[1] + ". Saving it makes a new course of your own.");
        return;
      } catch (e) { say("Course " + copy[1] + " did not open: " + e.message, "bad"); }
    }
  }
  let gone = !link;
  if (link) {
    try {
      await openDraft(link.id, link.key);
    } catch (e) {
      gone = e.code === 403 || e.code === 404;
      trouble = trouble || (gone ? "The server no longer has this course; Save keeps it as a new one." : "The server did not open your course: " + e.message);
      if (!gone && last && last.holes) { // it may answer later: keep the link
        draft = { id: link.id, key: link.key, num: 0, version: 0 };
        load(last, false);
        dirty = !!link.unsaved;
        keep();
      } else gone = true;
    }
  }
  if (gone) load(last && last.holes ? last : newCourse(), true);
  if (trouble) { clearTimeout(timers.check); say(trouble, "bad"); }
}

course = newCourse();
fitView();
refresh();
start();
