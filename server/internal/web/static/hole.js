// How a hole is drawn from above, and the geometry under it: the course
// editor and the course viewer both use this, so their maps agree. A place
// on a hole is [x, y] in yards; a view is {x, y, k}: screen = yards * k +
// (x, y), the hole's far end at the top.
"use strict";

const COLORS = { rough: "#2e7a28", fairway: "#58b040", green: "#98d860", sand: "#e8d08c", water: "#2850c0" };

function clamp(v, lo, hi) { return Math.max(lo, Math.min(hi, v)); }

// The server's rounding of an outline (course.roundOff): the same steps, so
// what is drawn here is what is played.
function roundOff(pts) {
  const n = pts.length, out = [];
  for (let i = 0; i < n; i++) {
    const p0 = pts[(i + n - 1) % n], p1 = pts[i], p2 = pts[(i + 1) % n], p3 = pts[(i + 2) % n];
    let steps = Math.floor(Math.hypot(p2[0] - p1[0], p2[1] - p1[1]) / 2) + 1;
    steps = Math.max(2, Math.min(16, steps));
    for (let k = 0; k < steps; k++) {
      const t = k / steps, t2 = t * t, t3 = t2 * t;
      out.push([
        0.5 * (2 * p1[0] + (p2[0] - p0[0]) * t + (2 * p0[0] - 5 * p1[0] + 4 * p2[0] - p3[0]) * t2 + (3 * p1[0] - p0[0] - 3 * p2[0] + p3[0]) * t3),
        0.5 * (2 * p1[1] + (p2[1] - p0[1]) * t + (2 * p0[1] - 5 * p1[1] + 4 * p2[1] - p3[1]) * t2 + (3 * p1[1] - p0[1] - 3 * p2[1] + p3[1]) * t3),
      ]);
    }
  }
  return out;
}

function outline(s) { return s.s ? roundOff(s.p) : s.p; }

function inside(poly, x, y) {
  let c = false;
  for (let i = 0, j = poly.length - 1; i < poly.length; j = i++) {
    if ((poly[i][1] > y) !== (poly[j][1] > y) && x < (poly[j][0] - poly[i][0]) * (y - poly[i][1]) / (poly[j][1] - poly[i][1]) + poly[i][0]) c = !c;
  }
  return c;
}

function groundAt(h, x, y) {
  for (let i = h.shapes.length - 1; i >= 0; i--) if (inside(outline(h.shapes[i]), x, y)) return h.shapes[i].k;
  return "rough";
}

function crown(t) { // a tree's crown radius, as the server has it
  return [0.34, 0.24, 0.7][t[2]] * t[3];
}

function holeYards(h) { return Math.round(Math.hypot(h.pin[0] - h.tee[0], h.pin[1] - h.tee[1])); }

function onMap(h, view, p) { return [view.x + p[0] * view.k, view.y + (h.l - p[1]) * view.k]; }
function offMap(h, view, sx, sy) { return [(sx - view.x) / view.k, h.l - (sy - view.y) / view.k]; }

// fitHole is the view that shows the whole hole in wide by tall, pad around it.
function fitHole(h, wide, tall, pad) {
  const k = Math.max(0.05, Math.min((wide - 2 * pad) / h.w, (tall - 2 * pad) / h.l));
  return { k, x: (wide - h.w * k) / 2, y: (tall - h.l * k) / 2 };
}

// wipe sizes a canvas to its place on the page and clears it.
function wipe(canvas, ctx) {
  const dpr = window.devicePixelRatio || 1;
  const wide = canvas.clientWidth, tall = canvas.clientHeight;
  if (canvas.width !== Math.round(wide * dpr) || canvas.height !== Math.round(tall * dpr)) {
    canvas.width = Math.round(wide * dpr); canvas.height = Math.round(tall * dpr);
  }
  ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
  ctx.fillStyle = "#0d1a12";
  ctx.fillRect(0, 0, wide, tall);
}

function tracePath(ctx, h, view, pts) {
  ctx.beginPath();
  pts.forEach((p, i) => { const s = onMap(h, view, p); i ? ctx.lineTo(s[0], s[1]) : ctx.moveTo(s[0], s[1]); });
  ctx.closePath();
}

function treePath(ctx, h, view, tr) {
  const s = onMap(h, view, tr), r = Math.max(2 * Math.min(1, view.k), crown(tr) * view.k);
  ctx.beginPath();
  if (tr[2] === 1) { ctx.moveTo(s[0], s[1] - r * 1.2); ctx.lineTo(s[0] + r, s[1] + r * 0.8); ctx.lineTo(s[0] - r, s[1] + r * 0.8); ctx.closePath(); }
  else ctx.arc(s[0], s[1], r, 0, 7);
}

// paintHole draws the ground, the trees, the line of play, the tee and the
// pin. small: a thumbnail, with no grid and smaller marks.
function paintHole(ctx, h, view, small) {
  const o = onMap(h, view, [0, h.l]), size = small ? 0.6 : 1;
  ctx.fillStyle = COLORS.rough;
  ctx.fillRect(o[0], o[1], h.w * view.k, h.l * view.k);
  ctx.save();
  ctx.beginPath(); ctx.rect(o[0], o[1], h.w * view.k, h.l * view.k); ctx.clip();
  h.shapes.forEach((s) => { tracePath(ctx, h, view, outline(s)); ctx.fillStyle = COLORS[s.k]; ctx.fill(); });
  ctx.restore();
  if (!small) { // a 50-yard grid
    ctx.strokeStyle = "#ffffff14"; ctx.lineWidth = 1; ctx.beginPath();
    for (let x = 50; x < h.w; x += 50) { const a = onMap(h, view, [x, 0]), b = onMap(h, view, [x, h.l]); ctx.moveTo(a[0], a[1]); ctx.lineTo(b[0], b[1]); }
    for (let y = 50; y < h.l; y += 50) { const a = onMap(h, view, [0, y]), b = onMap(h, view, [h.w, y]); ctx.moveTo(a[0], a[1]); ctx.lineTo(b[0], b[1]); }
    ctx.stroke();
    ctx.strokeStyle = "#ffffff50"; ctx.strokeRect(o[0], o[1], h.w * view.k, h.l * view.k);
  }
  h.trees.forEach((tr) => {
    treePath(ctx, h, view, tr);
    ctx.fillStyle = tr[2] === 1 ? "#0c3820" : tr[2] === 2 ? "#3f6a2a" : "#1c5c30";
    ctx.fill();
  });
  const tee = onMap(h, view, h.tee), pin = onMap(h, view, h.pin);
  ctx.strokeStyle = "#ffffff38"; ctx.lineWidth = 1; ctx.setLineDash([4, 5]); ctx.beginPath(); ctx.moveTo(tee[0], tee[1]); ctx.lineTo(pin[0], pin[1]); ctx.stroke(); ctx.setLineDash([]);
  ctx.fillStyle = "#fff"; ctx.strokeStyle = "#000";
  ctx.fillRect(tee[0] - 5 * size, tee[1] - 3 * size, 10 * size, 6 * size); ctx.strokeRect(tee[0] - 5 * size, tee[1] - 3 * size, 10 * size, 6 * size);
  ctx.beginPath(); ctx.moveTo(pin[0], pin[1]); ctx.lineTo(pin[0], pin[1] - 16 * size); ctx.strokeStyle = "#fff"; ctx.lineWidth = 2 * size; ctx.stroke();
  ctx.beginPath(); ctx.moveTo(pin[0], pin[1] - 16 * size); ctx.lineTo(pin[0] + 10 * size, pin[1] - 12 * size); ctx.lineTo(pin[0], pin[1] - 8 * size); ctx.fillStyle = "#e03020"; ctx.fill();
  ctx.beginPath(); ctx.arc(pin[0], pin[1], 2 * size, 0, 7); ctx.fillStyle = "#000"; ctx.fill();
}

// paintSpot marks where someone stands and which way they look: turn is
// degrees right of the pin.
function paintSpot(ctx, h, view, spot, turn) {
  const at = onMap(h, view, spot);
  const heading = Math.atan2(h.pin[0] - spot[0], h.pin[1] - spot[1]) + turn * Math.PI / 180;
  ctx.save(); ctx.translate(at[0], at[1]); ctx.rotate(heading);
  ctx.beginPath(); ctx.moveTo(0, 0); ctx.lineTo(-11, -26); ctx.lineTo(11, -26); ctx.closePath();
  ctx.fillStyle = "#ffd24a55"; ctx.fill(); ctx.strokeStyle = "#ffd24a"; ctx.lineWidth = 1.5; ctx.stroke(); ctx.restore();
  ctx.beginPath(); ctx.arc(at[0], at[1], 3.5, 0, 7); ctx.fillStyle = "#ffd24a"; ctx.fill();
}
