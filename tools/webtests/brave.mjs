// The touch gestures as Chromium itself delivers them (touch-action, taps
// that become clicks, a scroll that takes the finger), at each device's
// size; all the devices at once.
// Run:  node tools/webtests/brave.mjs http://127.0.0.1:PORT/ out [browser]
import { spawn } from "node:child_process";
import { mkdtempSync, rmSync, writeFileSync, mkdirSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";
import assert from "node:assert";

const [url, out, browser = "brave"] = process.argv.slice(2);
const DEVICES = {
  razr: [412, 915], small: [360, 640], sideways: [844, 390], tablet: [1180, 820], upright: [820, 1180],
};
const nap = (time) => new Promise((done) => setTimeout(done, time));
mkdirSync(out, { recursive: true });
const home = mkdtempSync(join(tmpdir(), "brave-touch-"));
const child = spawn(browser, ["--headless=new", "--remote-debugging-port=0", "--user-data-dir=" + home, "--no-first-run", "about:blank"], { stdio: ["ignore", "ignore", "pipe"] });
const where = await new Promise((done, fail) => {
  let text = "";
  child.stderr.on("data", (part) => { text += part; const got = /listening on (ws:\S+)/.exec(text); if (got) done(got[1]); });
  child.on("exit", () => fail(new Error("the browser ended: " + text)));
  setTimeout(() => fail(new Error("the browser did not start")), 30000);
});
const socket = new WebSocket(where);
await new Promise((done) => { socket.onopen = done; });
let count = 0;
const waiting = new Map(), faults = [];
socket.onmessage = (event) => {
  const msg = JSON.parse(event.data);
  if (msg.method === "Runtime.exceptionThrown") faults.push(msg.params.exceptionDetails.exception?.description || msg.params.exceptionDetails.text);
  const one = waiting.get(msg.id);
  if (!one) return;
  waiting.delete(msg.id);
  msg.error ? one.fail(new Error(msg.error.message)) : one.done(msg.result);
};
function send(method, params = {}, sessionId) {
  return new Promise((done, fail) => {
    const id = ++count, late = setTimeout(() => { waiting.delete(id); fail(new Error(method + " " + (params.type || params.expression || "") + ": no answer")); }, 15000);
    waiting.set(id, { done: (got) => { clearTimeout(late); done(got); }, fail: (why) => { clearTimeout(late); fail(why); } });
    socket.send(JSON.stringify({ id, method, params, sessionId }));
  });
}

// open gives a device a window, and the calls that act in it
async function open(name, [width, height]) {
  const { targetId } = await send("Target.createTarget", { url: "about:blank", newWindow: true });
  const { sessionId } = await send("Target.attachToTarget", { targetId, flatten: true });
  const call = (method, params) => send(method, params, sessionId);
  const run = async (code) => {
    const got = await call("Runtime.evaluate", { expression: code, returnByValue: true, awaitPromise: true });
    if (got.exceptionDetails) throw new Error(name + ": " + got.exceptionDetails.exception?.description + " in " + code);
    return got.result.value;
  };
  const until = async (code) => {
    for (let tries = 0; tries < 150; tries++) { if (await run("!!(" + code + ")")) return; await nap(100); }
    throw new Error(name + ": never true: " + code);
  };
  const shot = async (what) => {
    const { data } = await call("Page.captureScreenshot", { format: "png" });
    writeFileSync(join(out, name + "-" + what + ".png"), Buffer.from(data, "base64"));
  };
  const touch = (type, ...places) => call("Input.dispatchTouchEvent", { type, touchPoints: places.map(([posx, posy], id) => ({ x: posx, y: posy, id })) });
  const tap = async (place) => { // one that a busy machine made a long press is tried again
    for (let tries = 0; tries < 3; tries++) {
      const when = performance.now();
      await touch("touchStart", place); await touch("touchEnd");
      if (performance.now() - when < 300) return;
      console.log(name, "a slow tap:", Math.round(performance.now() - when), "ms");
      await nap(500);
    }
  };
  const swipe = async (...places) => {
    await touch("touchStart", places[0]);
    for (const place of places.slice(1)) { await touch("touchMove", place); await nap(20); }
    await touch("touchEnd");
  };
  const pinch = async ([posx, posy]) => { // from 40 to 120 apart
    await touch("touchStart", [posx - 20, posy]);
    await touch("touchStart", [posx - 20, posy], [posx + 20, posy]);
    for (let gap = 25; gap <= 60; gap += 5) { await touch("touchMove", [posx - gap, posy], [posx + gap, posy]); await nap(20); }
    await touch("touchEnd");
  };
  const onMapAt = (posx, posy) => run(`(() => { const rect = canvas.getBoundingClientRect(), at = toScreen([${posx}, ${posy}]); return [rect.left + at[0], rect.top + at[1]]; })()`);
  const middle = (id) => run(`(() => { const rect = document.getElementById("${id}").getBoundingClientRect(); return [rect.left + rect.width / 2, rect.top + rect.height / 2]; })()`);

  await call("Emulation.setDeviceMetricsOverride", { width, height, deviceScaleFactor: 2, mobile: true, screenOrientation: { type: width > height ? "landscapePrimary" : "portraitPrimary", angle: 0 } });
  await call("Emulation.setTouchEmulationEnabled", { enabled: true, maxTouchPoints: 5 });
  await call("Emulation.setFocusEmulationEnabled", { enabled: true });
  await call("Runtime.enable"); await call("Page.enable");
  return { call, run, until, shot, touch, tap, swipe, pinch, middle, onMapAt };
}

async function editor(name, [width, height]) {
  const { call, run, until, shot, tap, swipe, pinch, middle, onMapAt } = await open(name, [width, height]);
  await call("Page.navigate", { url: url + "?" + name });
  await until("document.readyState === 'complete' && document.getElementById('pas').options.length > 5 && document.getElementById('preview').naturalWidth > 0");
  assert(await run("matchMedia('(pointer: coarse)').matches"));
  await run("load(newCourse(), true)");
  await until("document.getElementById('status').textContent.includes('Ready')");
  console.log(name, "map", await run("[canvas.clientWidth, canvas.clientHeight].join('x')"));
  assert.deepEqual(await run("[document.documentElement.scrollWidth, innerWidth, visualViewport.scale]"), [width, width, 1], name);
  await shot("1-start");

  // a pinch zooms the map, not the page, and leaves the course alone
  const before = await run("[view.k, JSON.stringify(course)]");
  await pinch(await middle("map"));
  const after = await run("[view.k, JSON.stringify(course), visualViewport.scale]");
  assert(after[0] / before[0] > 2.5 && after[0] / before[0] < 3.1, name + " zoom " + after[0] / before[0]);
  assert.equal(after[1], before[1]); assert.equal(after[2], 1);
  await run("document.getElementById('fit').click()");

  // a drawing by taps, a pinch in the middle of it
  await run("document.querySelector('[data-tool=shape]').click(); document.querySelector('[data-ground=water]').click()");
  await tap(await onMapAt(20, 200)); await nap(400);
  await tap(await onMapAt(60, 200)); await nap(400);
  await pinch(await middle("map"));
  assert.equal(await run("drawing.length"), 2, name);
  await run("document.getElementById('fit').click()");
  await tap(await onMapAt(60, 260)); await nap(400);
  await tap(await onMapAt(20, 260)); await nap(400);
  await shot("2-drawing");
  await tap(await middle("finish"));
  await until("!drawing");
  assert.equal(await run("groundAt(hole(), 40, 230)"), "water", name);

  // selected by a tap; a double tap on its edge adds one point, no more
  await run("document.querySelector('[data-tool=select]').click()");
  await tap(await onMapAt(40, 230)); await nap(500);
  assert.equal(await run("hole().shapes[sel.i].k"), "water", name);
  await run("view = { k: 8, x: canvas.clientWidth / 2 - 40 * 8, y: canvas.clientHeight / 2 - (hole().l - 200) * 8 }; fitted = false; draw()");
  const edge = await run("(() => { const rect = canvas.getBoundingClientRect(), at = toScreen(edgeSpot(outline(hole().shapes[sel.i]), [40, 200]).at); return [rect.left + at[0], rect.top + at[1]]; })()");
  const points = await run("hole().shapes[sel.i].p.length");
  await tap(edge); await tap(edge); await nap(500);
  assert.equal(await run("hole().shapes[sel.i].p.length"), points + 1, name);
  await shot("3-selected");
  await run("document.getElementById('fit').click()");

  // the parts of the sheet
  if (await run("narrow.matches")) for (const part of ["course", "hole", "preview"]) {
    await tap(await run(`(() => { const rect = document.querySelector('[data-tab=${part}]').getBoundingClientRect(); return [rect.left + rect.width / 2, rect.top + rect.height / 2]; })()`));
    await until(`document.getElementById('side').dataset.part === '${part}'`);
    await shot("4-" + part);
  }
  // a real finger on the preview turns and walks
  await run("document.getElementById('frame').scrollIntoView({ block: 'end' })");
  const [left, top] = await middle("frame");
  await swipe(...[0, 15, 30, 45, 60, 75].map((far) => [left - 40 + far, top]));
  const turned = await run("[turn, spot[0], spot[1]]");
  assert(turned[0] < -4, name + " turned " + turned);
  await swipe(...[0, 15, 30, 45, 60].map((far) => [left, top - 30 + far]));
  const walked = await run("[turn, spot[1]]");
  assert(walked[1] > turned[2] + 10, name + " walked " + walked);
  assert.deepEqual(await run("[visualViewport.scale, document.documentElement.scrollTop]"), [1, 0]);
  await nap(600);
  await shot("4-walked");
  // a phone's full screen preview
  if (await run("phone.matches")) {
    await run("document.getElementById('detach').click()");
    await until("full && away && full.contentDocument.getElementById('preview').naturalWidth > 0");
    await pinch([width / 2, height / 2 + 20]);
    const look = await run("full.contentDocument.getElementById('preview').style.transform");
    assert(/scale\((2\.[5-9]|3)/.test(look), name + " " + look);
    await nap(300);
    await shot("5-full");
    await run("history.back()");
    await until("!full && !away");
  }
  console.log(name, "editor ok");
}

// The viewer, where a finger scrolls the page until the map is zoomed. It
// has its own window: after a pinch, Chromium's DevTools touches do not
// reach the next page a window opens, whatever the page is.
async function viewer(name, [width, height]) {
  const { call, run, until, shot, tap, swipe, pinch, middle } = await open(name, [width, height]);
  await call("Page.navigate", { url: url + "view.html?" + name + "#1/3" });
  await until("location.pathname.endsWith('view.html') && document.readyState === 'complete' && typeof look !== 'undefined' && document.getElementById('picture').naturalWidth > 0");
  await nap(300);
  await shot("6-viewer");
  const [posx, posy] = await run("(() => { const rect = canvas.getBoundingClientRect(); return [rect.left + rect.width / 2, Math.min(innerHeight - 60, rect.bottom - 40)]; })()");
  assert.deepEqual(await run("[document.documentElement.scrollWidth, innerWidth]"), [width, width], name + " viewer is too wide");
  const tall = await run("document.documentElement.scrollHeight - innerHeight");
  if (tall > 100) {
    await swipe(...[0, 20, 50, 80, 110, 140].map((far) => [posx, posy - far]));
    await until("scrollY > 30");
    assert.equal(await run("look.at"), null, name);
    await run("scrollTo(0, 0)"); await nap(200);
  }
  await pinch([posx, Math.min(posy, height - 100)]);
  assert(await run("near.k") > 2.4, name + " viewer zoom " + await run("near.k"));
  assert.equal(await run("look.at"), null, name);
  const rest = await run("[near.y, scrollY]");
  await swipe(...[0, 20, 50, 80].map((far) => [posx, posy - 80 + far]));
  const moved = await run("[near.y, scrollY]");
  assert(moved[0] !== rest[0] && moved[1] === rest[1], name + " pan " + rest + " " + moved);
  assert.equal(await run("look.at"), null, name);
  await nap(400);
  // the place on the hole nearest the middle of what the map shows
  const spot = await run("(() => { const one = hole(), at = offMap(one, box, canvas.clientWidth / 2, Math.min(canvas.clientHeight, innerHeight - canvas.getBoundingClientRect().top) / 2); return [clamp(at[0], 5, one.w - 5), clamp(at[1], 5, one.l - 5)]; })()");
  await tap(await run(`(() => { const rect = canvas.getBoundingClientRect(), at = onMap(hole(), box, ${JSON.stringify(spot)}); return [rect.left + at[0], rect.top + at[1]]; })()`));
  await until("look.at");
  const stood = await run("look.at");
  assert(Math.hypot(stood[0] - spot[0], stood[1] - spot[1]) < 1, name + " stood " + stood + ", not " + spot);
  await nap(800);
  await shot("7-stood");
  await run("document.getElementById('frame').scrollIntoView({ block: 'center' })"); await nap(300);
  const [left, top] = await middle("frame"), still = await run("[look.at, look.turn, scrollY]");
  await swipe(...[0, 15, 30, 45, 60, 75].map((far) => [left - 40 + far, top]));
  assert(await run("look.turn") < still[1] - 4, name + " viewer turn");
  await swipe(...[0, 15, 30, 45, 60].map((far) => [left, top - 30 + far]));
  const gone = await run("[look.at, look.turn, scrollY]");
  assert(Math.hypot(gone[0][0] - still[0][0], gone[0][1] - still[0][1]) > 5 && gone[2] === still[2], name + " viewer walk " + JSON.stringify([still, gone]));
  await nap(600);
  await shot("8-walked");
  console.log(name, "viewer ok");
}

let bad = 0;
try {
  const runs = Object.entries(DEVICES).flatMap(([name, size]) => [editor(name, size), viewer(name, size)]);
  for (const got of await Promise.allSettled(runs)) if (got.status === "rejected") { bad = 1; console.log("FAILED:", got.reason.message); }
  if (faults.length) { bad = 1; console.log("page errors:", [...new Set(faults)].join("\n")); }
} finally {
  child.removeAllListeners("exit");
  const ended = new Promise((done) => child.once("exit", done));
  child.kill();
  await ended;
  rmSync(home, { recursive: true, force: true, maxRetries: 5, retryDelay: 200 });
}
process.exit(bad);
