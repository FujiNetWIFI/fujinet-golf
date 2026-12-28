#!/usr/bin/env python3
"""Drive the course editor in a headless Firefox, for tests and pictures.

    tools/webrig.py URL script.py [out-dir]

Starts Firefox with a throwaway profile (never the user's), speaks
Marionette to it, and runs script.py with these in scope:

    go(url)             load a page
    js(code, *args)     run JavaScript in the page; returns its value
    wait(code, secs)    until the JavaScript expression is true
    mouse(kind, x, y)   a pointer event on the map canvas ("down", "move", "up")
    click(x, y)         down and up at canvas x, y
    drag(points)        down at the first, move through the rest, up
    finger(kind, num, x, y)  finger num on the map ("down", "move", "up", "cancel")
    tap(x, y), swipe(points), pinch(one, two)  with fingers; pinch takes a
                        list of places for each of the two
    key(k)              a key press on the window
    shot(name)          a PNG of the page in out-dir
    press(css)          a real click on an element, which may open a window
    windows()           the open windows' handles
    window(handle)      go to that window; the calls above then act in it
    size(w, h)          resize the current window
    COARSE=1 in the environment makes the browser one whose pointer is a finger.
    close()             close the current window, as its user would
"""
import base64
import json
import os
import shutil
import socket
import subprocess
import sys
import tempfile
import time


class Marionette:
    def __init__(self, port):
        deadline = time.time() + 40
        while True:
            try:
                self.s = socket.create_connection(("127.0.0.1", port), timeout=30)
                break
            except OSError:
                if time.time() > deadline:
                    raise
                time.sleep(0.3)
        self.n = 0
        self.buf = b""
        self.read()  # the hello
        self.cmd("WebDriver:NewSession", {})

    def read(self):
        while b":" not in self.buf:
            self.buf += self.s.recv(65536)
        size, _, rest = self.buf.partition(b":")
        size = int(size)
        while len(rest) < size:
            rest += self.s.recv(65536)
        self.buf = rest[size:]
        return json.loads(rest[:size])

    def cmd(self, name, params):
        self.n += 1
        msg = json.dumps([0, self.n, name, params])
        self.s.sendall(f"{len(msg)}:{msg}".encode())
        while True:
            r = self.read()
            if r[0] == 1 and r[1] == self.n:
                if r[2]:
                    raise RuntimeError(f"{name}: {r[2]}")
                return r[3]


def main():
    url, script = sys.argv[1], sys.argv[2]
    out = sys.argv[3] if len(sys.argv) > 3 else "."
    os.makedirs(out, exist_ok=True)
    home = tempfile.mkdtemp(prefix="webrig-")
    port = 2900 + os.getpid() % 900
    with open(os.path.join(home, "user.js"), "w") as f:
        f.write(f'user_pref("marionette.port", {port});\n')
        f.write('user_pref("datareporting.policy.dataSubmissionEnabled", false);\n')
        f.write('user_pref("browser.shell.checkDefaultBrowser", false);\n')
        if os.environ.get("COARSE"):
            f.write('user_pref("ui.primaryPointerCapabilities", 1);\nuser_pref("ui.allPointerCapabilities", 1);\n')
    env = dict(os.environ, HOME=home, MOZ_HEADLESS="1")
    env.pop("DISPLAY", None)
    env.pop("WAYLAND_DISPLAY", None)
    ff = subprocess.Popen(["firefox", "--headless", "--no-remote", "--marionette", "--profile", home,
                           "--window-size", "1400,900"], env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    try:
        m = Marionette(port)

        def go(u):
            m.cmd("WebDriver:Navigate", {"url": u})

        def js(code, *args):
            # in the page itself (a <script>), so the editor's own variables
            # are in reach; the answer comes back as JSON
            r = m.cmd("WebDriver:ExecuteScript", {"args": [code, json.dumps(list(args))], "script": """
                const s = document.createElement('script');
                s.textContent = 'try { window.__rig = JSON.stringify({v: (function(){' + arguments[0] +
                    '\\n}).apply(null, ' + arguments[1] + ')}); } catch (e) { window.__rig = JSON.stringify({e: String(e)}); }';
                document.documentElement.appendChild(s); s.remove();
                return window.__rig;"""})["value"]
            r = json.loads(r) if r else {}
            if "e" in r:
                raise RuntimeError("page: " + r["e"] + " in: " + code[:120])
            return r.get("v")

        def wait(code, secs=10):
            end = time.time() + secs
            while time.time() < end:
                if js("return !!(" + code + ")"):
                    return
                time.sleep(0.1)
            raise RuntimeError("never true: " + code)

        def mouse(kind, x, y, button=0):
            js("""const c = document.getElementById('map'), r = c.getBoundingClientRect();
                  c.dispatchEvent(new PointerEvent('pointer' + arguments[0], {clientX: r.left + arguments[1],
                      clientY: r.top + arguments[2], button: arguments[3], pointerId: 1, bubbles: true}));""", kind, x, y, button)

        def click(x, y):
            mouse("down", x, y)
            mouse("up", x, y)

        def drag(points):
            mouse("down", *points[0])
            for p in points[1:]:
                mouse("move", *p)
            mouse("up", *points[-1])

        def finger(kind, num, xpos, ypos, target="map"):
            js("""const elem = document.getElementById(arguments[4]), rect = elem.getBoundingClientRect();
                  elem.dispatchEvent(new PointerEvent('pointer' + arguments[0], {clientX: rect.left + arguments[2], clientY: rect.top + arguments[3],
                      pointerId: 10 + arguments[1], pointerType: 'touch', isPrimary: arguments[1] === 0, bubbles: true}));""", kind, num, xpos, ypos, target)

        def tap(xpos, ypos, target="map"):
            finger("down", 0, xpos, ypos, target)
            finger("up", 0, xpos, ypos, target)

        def swipe(points, target="map"):
            finger("down", 0, *points[0], target)
            for place in points[1:]:
                finger("move", 0, *place, target)
            finger("up", 0, *points[-1], target)

        def pinch(one, two, target="map"):
            finger("down", 0, *one[0], target)
            finger("down", 1, *two[0], target)
            for left, right in zip(one[1:], two[1:]):
                finger("move", 0, *left, target)
                finger("move", 1, *right, target)
            finger("up", 1, *two[-1], target)
            finger("up", 0, *one[-1], target)

        def key(k, ctrl=False):
            js("window.dispatchEvent(new KeyboardEvent('keydown', {key: arguments[0], ctrlKey: arguments[1], bubbles: true}));", k, ctrl)

        def shot(name):
            png = m.cmd("WebDriver:TakeScreenshot", {"full": True})["value"]
            path = os.path.join(out, name + ".png")
            with open(path, "wb") as f:
                f.write(base64.b64decode(png))
            return path

        def press(css):
            el = m.cmd("WebDriver:FindElement", {"using": "css selector", "value": css})["value"]
            m.cmd("WebDriver:ElementClick", {"id": next(iter(el.values()))})

        def windows():
            return m.cmd("WebDriver:GetWindowHandles", {})

        def window(handle):
            m.cmd("WebDriver:SwitchToWindow", {"handle": handle})

        def size(w, h):
            m.cmd("WebDriver:SetWindowRect", {"width": w, "height": h})

        def close():
            m.cmd("WebDriver:CloseWindow", {})

        go(url)
        scope = dict(finger=finger, tap=tap, swipe=swipe, pinch=pinch, press=press, windows=windows, window=window, size=size, close=close, go=go, js=js, wait=wait, mouse=mouse, click=click, drag=drag, key=key, shot=shot, url=url, out=out)
        with open(script) as f:
            exec(compile(f.read(), script, "exec"), scope)
    finally:
        ff.terminate()
        try:
            ff.wait(timeout=10)
        except subprocess.TimeoutExpired:
            ff.kill()
        shutil.rmtree(home, ignore_errors=True)


if __name__ == "__main__":
    main()
