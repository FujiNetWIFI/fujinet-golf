// FujiNet Golf course viewer: the published courses, read only. The page's
// address says what is shown:
//
//   view.html                 every course
//   view.html#102             course 102
//   view.html#102/3           its third hole
//   ...#102/3?as=nes&kind=view&at=80,210&turn=-15   as a NES draws it from there
//
// The maps are drawn here (hole.js, the editor's too); the machines'
// pictures are the server's own renderer's.
"use strict";

const $ = (id) => document.getElementById(id);
const canvas = $("map"), ctx = canvas.getContext("2d");
const KINDS = ["view", "putt", "map"];

let list = null;             // the published courses
let machines = [];           // what a picture can be drawn as
let course = null, info = null; // the one shown, and its line in the list
let cur = 0;                 // the hole shown
let look = { as: "atari", kind: "view", at: null, turn: 0 }; // at: null is the tee
let box = null;              // the map's view of the hole
let routed = 0;              // counts addresses, so a slow answer to an old one is dropped

try { look.as = localStorage.getItem("fujinet-golf-machine") || look.as; } catch (err) { /* off */ }

async function ask(url, body) {
  const resp = await fetch(url, body === undefined ? {} : { method: "POST", headers: { "Content-Type": "application/json" }, body: JSON.stringify(body) });
  if (!resp.ok) {
    const why = await resp.json().catch(() => ({}));
    throw Object.assign(new Error(why.error || resp.statusText || "the server did not answer"), { code: resp.status });
  }
  return resp;
}

function make(tag, text, cls) {
  const elem = document.createElement(tag);
  if (text !== undefined) elem.textContent = text;
  if (cls) elem.className = cls;
  return elem;
}

function say(text, bad) {
  $("status").textContent = text;
  $("status").hidden = !text;
  $("status").className = bad ? "bad" : "";
}

function show(page) {
  for (const id of ["listpage", "coursepage", "holepage"]) $(id).hidden = id !== page;
}

function count(num, word) { return num + " " + word + (num === 1 ? "" : "s"); }
function madeOn(when) {
  const day = new Date(when);
  return day.getFullYear() < 2000 ? "built in" : day.toLocaleDateString(undefined, { year: "numeric", month: "short", day: "numeric" });
}

// ---- every course --------------------------------------------------------

function showList() {
  const want = $("search").value.trim().toUpperCase(), order = $("sort").value;
  const found = list.filter((one) => !want || (one.num + " " + one.name + " " + one.author).toUpperCase().includes(want));
  found.sort((one, two) => (order === "name" ? one.name.localeCompare(two.name) : order === "new" ? new Date(two.updated) - new Date(one.updated) : 0) || one.num - two.num);
  const rows = found.map((one) => {
    const row = make("a", undefined, "course"), name = make("span"), facts = make("span", undefined, "facts");
    row.href = "#" + one.num;
    name.append(make("strong", one.name), " ", make("small", "by " + one.author));
    facts.append(make("small", count(one.holes, "hole") + ", par " + one.par + ", " + one.yards.toLocaleString() + " yards, " + madeOn(one.updated)));
    row.append(make("b", one.num), name, facts);
    return row;
  });
  $("courselist").replaceChildren(...(rows.length ? rows : [make("p", "No course matches that search.", "note")]));
}
$("search").oninput = showList;
$("sort").onchange = showList;

// ---- one course ----------------------------------------------------------

function sum(holes, value) { return holes.reduce((total, one) => total + value(one), 0); }

// scorecard is a table of some holes in a row, the first numbered from.
function scorecard(holes, from, label) {
  const table = make("table"), top = make("tr"), pars = make("tr"), yards = make("tr");
  top.append(make("th", "Hole")); pars.append(make("th", "Par")); yards.append(make("th", "Yards"));
  holes.forEach((one, idx) => {
    top.append(make("th", from + idx)); pars.append(make("td", one.par)); yards.append(make("td", holeYards(one)));
  });
  top.append(make("th", label));
  pars.append(make("td", sum(holes, (one) => one.par), "sum"));
  yards.append(make("td", sum(holes, holeYards).toLocaleString(), "sum"));
  table.append(top, pars, yards);
  return table;
}

function showCourse() {
  const holes = course.holes;
  $("cname").textContent = course.name;
  $("cinfo").textContent = "By " + course.author + ". " + count(holes.length, "hole") + ", par " + sum(holes, (one) => one.par) + ", " + sum(holes, holeYards).toLocaleString() + " yards.";
  $("cnum").textContent = info.num;
  $("copy").href = "./#copy=" + info.num;
  const cards = make("div", undefined, "cards");
  if (holes.length > 9) cards.append(scorecard(holes.slice(0, 9), 1, "Out"), scorecard(holes.slice(9), 10, "In"));
  else cards.append(scorecard(holes, 1, "Total"));
  $("card").replaceChildren(cards);
  $("thumbs").replaceChildren(...holes.map((one, idx) => {
    const link = make("a"), small = make("canvas");
    link.href = "#" + info.num + "/" + (idx + 1);
    link.append(make("strong", "Hole " + (idx + 1)), make("br"), make("small", "Par " + one.par + ", " + holeYards(one) + " yards"), small);
    return link;
  }));
  show("coursepage");
  paintThumbs();
}

function paintThumbs() {
  document.querySelectorAll("#thumbs canvas").forEach((small, idx) => {
    const pen = small.getContext("2d"), one = course.holes[idx];
    wipe(small, pen);
    paintHole(pen, one, fitHole(one, small.clientWidth, small.clientHeight, 6), true);
  });
}

$("download").onclick = () => {
  const link = make("a");
  link.href = URL.createObjectURL(new Blob([JSON.stringify(course)], { type: "application/json" }));
  link.download = course.name.toLowerCase().replace(/[^a-z0-9]+/g, "-") + ".json";
  link.click();
  setTimeout(() => URL.revokeObjectURL(link.href), 1000);
};

// ---- one hole ------------------------------------------------------------

function hole() { return course.holes[cur]; }
function standing() { return look.at || hole().tee; }
function yardsTo(from, to) { return Math.round(Math.hypot(to[0] - from[0], to[1] - from[1])); }

function describe(spot, lead) {
  return lead + yardsTo(hole().tee, spot) + " yards from the tee, " + yardsTo(spot, hole().pin) + " to the pin, on " + { rough: "the rough", fairway: "the fairway", green: "the green", sand: "sand", water: "water" }[groundAt(hole(), spot[0], spot[1])] + ".";
}

function showHole() {
  const one = hole();
  $("toCourse").textContent = course.name;
  $("toCourse").href = "#" + info.num;
  $("hname").textContent = "Hole " + (cur + 1);
  $("hinfo").textContent = "Par " + one.par + ", " + holeYards(one) + " yards.";
  $("prev").disabled = cur === 0;
  $("next").disabled = cur === course.holes.length - 1;
  const used = new Set(one.shapes.map((shape) => shape.k));
  const key = Object.keys(COLORS).filter((kind) => kind === "rough" || used.has(kind)).map((kind) => [COLORS[kind], kind[0].toUpperCase() + kind.slice(1)]);
  [["#1c5c30", "Broadleaf tree"], ["#0c3820", "Pine"], ["#3f6a2a", "Bush"]].forEach((tree, idx) => { if (one.trees.some((each) => each[2] === idx)) key.push(tree); });
  const parts = key.map(([color, name]) => {
    const part = make("span"), swatch = make("i");
    swatch.style.background = color;
    part.append(swatch, name);
    return part;
  });
  parts.push(make("span", one.slope && one.slope.pct ? "The arrow shows which way the green falls: " + one.slope.pct + "%." : "The green is flat."));
  $("key").replaceChildren(...parts);
  show("holepage");
  near.fit(); snap.fit();
  update();
}

// update redraws the hole's page after the spot, the turn or the machine changed.
function update() {
  $("machine").value = look.as;
  $("kind").value = look.kind;
  $("turn").value = look.turn;
  $("turned").textContent = look.turn ? Math.abs(look.turn) + "\u00b0 " + (look.turn < 0 ? "left" : "right") : "At the pin";
  $("turning").hidden = look.kind !== "view";
  $("ahead").hidden = look.kind !== "view";
  $("ahead").disabled = !look.turn;
  $("totee").disabled = !look.at;
  $("where").textContent = look.at ? describe(look.at, "Standing ") : "Standing on the tee.";
  paintMap();
  snap.hold();
  picture();
}

function paintMap() {
  const one = hole();
  wipe(canvas, ctx);
  const whole = fitHole(one, canvas.clientWidth, canvas.clientHeight, 26);
  box = { k: whole.k * near.k, x: whole.x * near.k + near.x, y: whole.y * near.k + near.y };
  paintHole(ctx, one, box);
  if (one.slope && one.slope.pct) { // the way a putt runs off, beside the pin
    const pin = onMap(one, box, one.pin);
    ctx.save(); ctx.translate(pin[0], pin[1]); ctx.rotate(one.slope.dir * Math.PI / 180);
    ctx.beginPath(); ctx.moveTo(0, -6); ctx.lineTo(0, -30); ctx.moveTo(-5, -23); ctx.lineTo(0, -30); ctx.lineTo(5, -23);
    ctx.strokeStyle = "#000"; ctx.lineWidth = 5; ctx.stroke(); ctx.strokeStyle = "#ffd24a"; ctx.lineWidth = 2; ctx.stroke();
    ctx.restore();
  }
  if (look.kind === "view") paintSpot(ctx, one, box, standing(), look.turn);
  else if (look.at) paintSpot(ctx, one, box, look.at, 0);
  // the scale
  const yards = box.k > 4 ? 10 : 50, long = yards * box.k, tall = canvas.clientHeight - 9;
  ctx.fillStyle = "#fff"; ctx.fillRect(12, tall - 2, long, 2); ctx.fillRect(12, tall - 7, 2, 7); ctx.fillRect(10 + long, tall - 7, 2, 7);
  ctx.font = "12px system-ui, sans-serif"; ctx.fillText(yards + " yards", 18 + long, tall);
}

let shown = "";
// picture asks for the machine's picture of what is looked at now.
const picture = makeFilm(async () => {
  const body = { hole: hole(), as: look.as, kind: look.kind };
  if (look.kind === "view") body.turn = look.turn;
  // a putt starts on the green: from elsewhere, the server's own spot
  if (look.at && (look.kind !== "putt" || groundAt(hole(), look.at[0], look.at[1]) === "green")) body.at = look.at;
  const machine = machines.find((one) => one.name === look.as);
  const alt = "Hole " + (cur + 1) + " as drawn by: " + (machine ? machine.label : look.as);
  return { blob: await (await ask("api/preview", body)).blob(), alt };
}, ({ blob, alt }) => {
  if (shown) URL.revokeObjectURL(shown);
  shown = URL.createObjectURL(blob);
  $("picture").src = shown;
  $("picture").alt = alt;
  $("picnote").textContent = "";
}, (err) => { $("picnote").textContent = "No picture: " + err.message; });

// address is the page's address for a hole as it is being looked at.
function address(num) {
  const parts = ["as=" + look.as, "kind=" + look.kind];
  if (look.at && num === cur) parts.push("at=" + look.at.join(","));
  if (look.turn && num === cur) parts.push("turn=" + look.turn);
  return "#" + info.num + "/" + (num + 1) + "?" + parts.join("&");
}

function change(what) {
  Object.assign(look, what);
  if (what.as) try { localStorage.setItem("fujinet-golf-machine", what.as); } catch (err) { /* off */ }
  history.replaceState(null, "", address(cur));
  update();
}

function toHole(num) { if (course && num >= 0 && num < course.holes.length) location.hash = address(num); }
function turnTo(deg) { change({ turn: deg > 180 ? deg - 360 : deg < -180 ? deg + 360 : deg }); }

$("prev").onclick = () => toHole(cur - 1);
$("next").onclick = () => toHole(cur + 1);
$("machine").onchange = () => change({ as: $("machine").value });
$("kind").onchange = () => change({ kind: $("kind").value });
$("turn").oninput = () => turnTo(+$("turn").value);
$("left").onclick = () => turnTo(look.turn - 15);
$("right").onclick = () => turnTo(look.turn + 15);
$("ahead").onclick = () => turnTo(0);
$("totee").onclick = () => change({ at: null, turn: 0 });

// how far the map and the picture are zoomed
const near = makeZoom(canvas, 16, () => { if (course && !$("holepage").hidden) paintMap(); }, true);
const snap = zoomPicture($("frame"), $("picture"), true, makeCamera({
  ready: () => look.kind === "view",
  where: () => ({ hole: hole(), at: standing(), turn: look.turn }),
  go(at, turn) { look.at = at; look.turn = turn; update(); },
  done() { history.replaceState(null, "", address(cur)); }, // not at each step: Safari allows a hundred in thirty seconds
}));

function spotAt(at) {
  const one = hole(), spot = offMap(one, box, at[0], at[1]);
  return spot[0] < 0 || spot[1] < 0 || spot[0] > one.w || spot[1] > one.l ? null : spot.map((val) => Math.round(val * 10) / 10);
}
function under(event) {
  const rect = canvas.getBoundingClientRect();
  return spotAt([event.clientX - rect.left, event.clientY - rect.top]);
}
function stand(spot) { if (spot) change({ at: spot, turn: 0 }); }
canvas.addEventListener("click", (event) => { if (!near.moved && !near.finger) stand(under(event)); });
near.onTap = (at) => stand(spotAt(at)); // Chromium sends no click after some taps
canvas.addEventListener("mousemove", (event) => { const spot = under(event); if (spot) $("where").textContent = describe(spot, ""); });
canvas.addEventListener("mouseleave", () => { $("where").textContent = look.at ? describe(look.at, "Standing ") : "Standing on the tee."; });

window.addEventListener("keydown", (event) => {
  if ($("holepage").hidden || event.ctrlKey || event.altKey || event.metaKey || /^(INPUT|SELECT)$/.test(event.target.tagName || "")) return;
  if (event.key === "ArrowLeft") toHole(cur - 1);
  if (event.key === "ArrowRight") toHole(cur + 1);
});
window.addEventListener("resize", () => {
  if (!$("coursepage").hidden) paintThumbs();
});

// ---- the address ---------------------------------------------------------

async function route() {
  const mine = ++routed;
  const want = /^#(\d+)(?:\/(\d+))?(?:\?(.*))?$/.exec(location.hash);
  say("");
  try {
    if (!want) {
      document.title = "FujiNet Golf courses";
      if (!list) say("Loading the courses\u2026");
      const fresh = await (await ask("api/courses")).json();
      if (mine !== routed) return;
      list = fresh;
      say("");
      show("listpage");
      showList();
      return;
    }
    const num = +want[1];
    if (!info || info.num !== num) {
      show("");
      say("Loading course " + num + "\u2026");
      const got = await (await ask("api/courses/" + num)).json();
      if (mine !== routed) return;
      got.holes.forEach((one) => { one.shapes = one.shapes || []; one.trees = one.trees || []; });
      course = got;
      info = { num };
      say("");
    }
    if (!want[2]) {
      document.title = course.name + " - FujiNet Golf";
      showCourse();
    } else {
      cur = +want[2] - 1;
      if (!course.holes[cur]) throw new Error(course.name + " has " + count(course.holes.length, "hole") + ".");
      const opts = new URLSearchParams(want[3] || ""), one = hole();
      const spot = (opts.get("at") || "").split(",").map(parseFloat);
      if (machines.some((each) => each.name === opts.get("as"))) look.as = opts.get("as");
      look.kind = KINDS.includes(opts.get("kind")) ? opts.get("kind") : "view";
      look.at = spot.length === 2 && spot.every(isFinite) ? [clamp(spot[0], 0, one.w), clamp(spot[1], 0, one.l)] : null;
      look.turn = clamp(Math.round(+opts.get("turn")) || 0, -180, 180);
      document.title = course.name + ", hole " + (cur + 1) + " - FujiNet Golf";
      showHole();
    }
  } catch (err) {
    if (mine !== routed) return;
    show("");
    say(err.code === 404 ? "There is no course " + want[1] + ". It may have been taken off the list." : err.message, true);
  }
}

async function start() {
  try {
    machines = await (await ask("api/presets")).json();
    $("machine").replaceChildren(...machines.map((one) => {
      const opt = make("option", one.label + " (" + one.w + "\u00d7" + one.h + ")");
      opt.value = one.name;
      return opt;
    }));
    if (!machines.some((one) => one.name === look.as)) look.as = machines[0].name;
  } catch (err) { /* the list and the maps still work */ }
  window.addEventListener("hashchange", route);
  route();
}
start();
