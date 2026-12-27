#!/usr/bin/env python3
"""lobbyboot.py LOBBYDIR GOLF_ROM OUTDIR -- the Intellivision client started
the way a player starts it: from the FujiNet Lobby's own ROM (lobby.sh runs
this, in its namespace).

jzIntv boots LOBBYDIR/lobby.rom (a build of fujinet-lobby's intv client
whose lobby is the rig's, 127.0.0.1:8096). Its list is paged to FujiNet
Golf, a room picked with the top button; the lobby writes the room to the
game's appkey, mounts the client the server listed (tnfs://SD/...: the
rig's SD card, with GOLF_ROM on it) and boots it. From there it is
tools/intvsim/intvsim.py's rig over our ROM: the waiting room of the room
picked, under the lobby's name; the round started and a hole played by the
rigs' hook, every scene held to what the server sent (TAPDIR); then the
link's resyncs.

What it is for: our start with the machine as another cartridge left it
(the screen's mode, GRAM, the PSG, the cartridge's RAM, the FujiNet's
state), which a boot of our ROM alone never sees.
"""
import json
import os
import sys
import urllib.request

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(HERE), "intvsim"))
import intvsim  # noqa: E402

EXEC_ISR = 0x1004                       # the EXEC's interrupt entry: every frame, whatever cartridge runs
GAME = "FujiNet Golf"


class Lobby(intvsim.Emu):
    """the lobby's ROM: its screen is in colour stack mode (the GROM's 256 cards), and it reads
    the controller itself, so a press is poked into its variables right after its list's poll"""
    in_lobby = True

    def screen_text(self):
        if not self.in_lobby:
            return super().screen_text()
        words = self.mem(0x200, 240)
        return ["".join("#" if word & 0x800 else chr((word >> 3 & 0xFF) + 32) for word in words[row * 20:row * 20 + 20])
                for row in range(12)]

    def until(self, text, most=3600, step=10):
        for _ in range(0, most, step):
            if any(text in row for row in self.screen_text()):
                return
            self.run(step)
        raise SystemExit("never %r:\n%s" % (text, "\n".join(self.screen_text())))

    def give(self, polled, disc=0, key=12, btn=0):
        self.cmd("b %x" % polled)
        for _ in range(600):
            if "Hit breakpoint at $%04X" % polled in self.cmd("r"):
                break
        else:
            raise SystemExit("never reached the lobby's poll")
        self.cmd("n %x" % polled)
        self.poke(self.syms["var_IN_DISC"], disc)
        self.poke(self.syms["var_IN_KEY"], key)
        self.poke(self.syms["var_IN_BTN"], btn)
        self.run(2)


def polled_at(listing):
    """the address after the list loop's CALL label_IN_POLL (the last one in the listing)"""
    lines = open(listing, errors="replace").read().splitlines()
    calls = [num for num, line in enumerate(lines) if "CALL label_IN_POLL" in line and line[:4].strip()]
    for line in lines[calls[-1] + 1:]:
        if len(line) > 4 and line[4:5] == " " and all(digit in "0123456789ABCDEF" for digit in line[:4]):
            return int(line[:4], 16)
    raise SystemExit("no poll in " + listing)


def seed(path):
    """a saved viewFull's other games into the rig's lobby, so that its list has pages to turn"""
    count = 0
    for entry in json.load(open(path)):
        if entry["game"] == GAME:
            continue
        body = {key: entry[key] for key in ("game", "appkey", "server", "region", "serverurl", "status",
                                            "maxplayers", "curplayers", "clients")}
        ask = urllib.request.Request("http://127.0.0.1:8096/server", json.dumps(body).encode(),
                                     {"Content-Type": "application/json"})
        urllib.request.urlopen(ask, timeout=5).read()
        count += 1
    print("the lobby seeded with %d other tables" % count)


def page(emu, name):
    print("--- %s (frame %d) ---" % (name, emu.frames))
    for row, text in enumerate(emu.screen_text()):
        print("%2d|%s|" % (row, text))
    sys.stdout.flush()


def main():
    lobby_dir, rom, out = sys.argv[1], sys.argv[2], sys.argv[3]
    os.makedirs(out, exist_ok=True)
    polled = polled_at(os.path.join(lobby_dir, "lobby.lst"))
    if os.environ.get("LOBBYSEED"):
        seed(os.environ["LOBBYSEED"])
    emu = Lobby(os.path.join(lobby_dir, "lobby.rom"), os.path.join(lobby_dir, "lobby.sym"), EXEC_ISR)
    emu.until("PAGE", 2400)
    emu.run(60)
    for _ in range(8):                  # its pages, until ours
        if any(GAME in row for row in emu.screen_text()):
            break
        emu.give(polled, key=3)
        emu.run(30)
        emu.until("PAGE", 1800)
        emu.run(30)
    else:
        raise SystemExit("the lobby never listed " + GAME)
    page(emu, "the lobby's list")
    rooms = [text for text in emu.screen_text()[1:11] if text.strip() and text.startswith(" ")]
    want = os.environ.get("LOBBYROOM", "")
    picks = [num for num, text in enumerate(rooms) if want and want.upper() in text.upper()]
    pick = picks[0] if picks else 0
    print("rooms listed: %d; picking %r" % (len(rooms), rooms[pick].strip()))
    for _ in range(pick):
        emu.give(polled, disc=1)
        emu.run(8)
    emu.run(60)
    page(emu, "the room picked")
    emu.give(polled, btn=1)
    seen = False
    for _ in range(400):                # MOUNTING ..., then our ROM
        emu.run(3)
        mounting = any("MOUNTING" in row for row in emu.screen_text())
        seen = seen or mounting
        if seen and not mounting:
            break
    else:
        raise SystemExit("the lobby never booted the game:\n" + "\n".join(emu.screen_text()))
    print("booted at frame %d" % emu.frames)
    # ours from here
    emu.in_lobby = False
    emu.use(rom[:-4] + ".sym")
    emu.watch = intvsim.Watch(os.environ["TAPDIR"], out)
    steps = ["until GOING INTO 2400", "btn T", "untilvar shown 1 2400", "wait 60", "snap 01-waiting-from-the-lobby", "vars kb_on net_resyncs my_seat",
             "setvar play_auto 2", "btn T", "untilvar shown 2 2400", "untilvar view_whole 1 1200", "wait 60",
             "snap 02-tee", "untilvar shown 3 12000", "wait 60", "snap 03-card", "vars net_resyncs shown st_whole"]
    emu.run(1)
    emu.mark_stack()
    for line in steps + ["stack"]:
        intvsim.step(emu, line, out)
    emu.watch.report()
    emu.proc.stdin.write(b"q\n")
    emu.proc.stdin.flush()
    emu.proc.wait()


if __name__ == "__main__":
    main()
