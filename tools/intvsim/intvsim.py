#!/usr/bin/env python3
"""intvsim.py -- FujiNet Golf's Intellivision ROM headless in jzIntv: a
scenario of presses, the screen as text and as pictures, the stack and
the time each pass takes. FujiBarrage's (tools/intvsim/intvsim.py; after
FujiBlast's, M.U.L.E.'s and syn-ack-wire's).

It drives jzIntv's debugger (-d) over a pipe: a breakpoint on frame_isr
makes each 'r' one frame. Pictures are drawn here from BACKTAB, GRAM, the
GROM and IntyBASIC's MOB shadow (_mobs), in foreground/background mode,
as a TV would show them (8 pixels of border round 160 x 96, a pixel six
wide by seven tall). The controller goes through input.bas's TEST_HOOK
($9BF0 = $A5, $9BF1 = the controller's byte, active high, as CONT reads it).

usage: intvsim.py ROM SCENARIO OUTDIR     (SCENARIO "-": stdin; the .sym beside the ROM)
Scenario lines ('#' starts a comment):
    test SCENE [ARG]        (first line only) test.bas's offline scene SCENE, no network
    wait N                  run N frames
    snap NAME               OUTDIR/NAME.png, and the screen as text
    text                    the screen as text
    dump NAME               OUTDIR/NAME.stic: BACKTAB (240 words), GRAM (512 bytes) and the MOBs'
                            registers (24 words) as text, a line each (tools/intvsim/refcheck.py)
    key K                   a keypad key, held 4 frames: 0-9, C (CLEAR), E (ENTER)
    btn T|L|R               a button: top, lower left, lower right
    disc D [FRAMES]         the disc (N NE E SE S SW W NW), held 4 frames (or FRAMES)
    hold HEX N              the controller's byte HEX for N frames
    set HEX                 the controller's byte from now on (set 0 lets go)
    type TEXT               the ECS keyboard's keys, one after the other (ECS=1): letters, digits,
                            , . ; and [ESC] [RTN] [SPACE] [LEFT] [RIGHT] [UP] [DOWN]
    kbd KEY [FRAMES]        one of them held FRAMES frames (4)
    xtype TEXT              the same keys, typed on the host's keyboard into jzIntv's own window (JZDISPLAY):
                            the ECS's keyboard as jzIntv emulates it, read by the ROM's own scan of its ports
    xkey KEY [FRAMES]       one of them (xdotool's name, or as above) held FRAMES frames (4). With no ECS
                            the window's keys are the left controller's (jzIntv's map 1: Up Down Left Right
                            the disc, Shift_R Alt_R Control_R the buttons, KP_1.. KP_Enter the keypad), read
                            by the ROM from the controllers' own ports: the hook is off until a line uses it
    until TEXT [MAX]        run until the screen shows TEXT (MAX frames, 3600)
    untilnot TEXT [MAX]     until it doesn't
    untilvar NAME VAL [MAX] until IntyBASIC variable NAME (low byte) is VAL
    film PREFIX EVERY COUNT a picture every EVERY frames, COUNT times
    vars NAME...            IntyBASIC variables
    trace N EVERY NAME...   them every EVERY frames, N times
    peek ADDR N             N words from ADDR (hex)
    poke ADDR VAL...        write them (hex address, decimal values)
    setvar NAME VAL         an IntyBASIC variable
    where                   the stack words in the frame handler (the interrupted PC is among them)
    stack                   the most of IntyBASIC's stack used (40 words): its free words were marked $BEEF
                            at the start, and the highest one overwritten since is reported
    prof A B N [VAR...]     N frames, timing each pass from label A to label B (CPU cycles, the frame
                            handler's included): the average, the most, and how many took a frame or more;
                            with VARs, the passes grouped by their values at B ($HEX: an address as it is)
    reset                   the console's RESET button: the program counter to the EXEC's start ($1000), the
                            RAM, the cartridge's and the FujiNet as they were
    seen ROW N              every text the screen's row ROW holds over N frames, looked at each frame (a row
                            made where it shows is caught half made; one put there whole never is)
    watch [DIR]             from here on, every scene the client shows is held to the one the server sent
                            (the rig's tap wrote it to DIR, or to TAPDIR): the picture's cards, the pool's
                            patterns, the pin's MOBs, word for word, once it is whole; the count at the end
Environment: JZINTV_DIR, JZINTV, FUJINET (host:port; none: no FujiNet), PAL (1: a PAL console),
ECS (1: an ECS attached), JZAUDIO (a file: jzIntv records all its sound there), RANDRAM (1: the
cartridge's RAM random at the start, as CONFIG or a reset leaves it on a console), JZDISPLAY (an X
display, a private one such as an Xvnc's: jzIntv opens its window there, its keys the ECS keyboard's).
"""
import faulthandler
import os
import re
import signal
import subprocess
import sys

JZDIR = os.environ.get("JZINTV_DIR", os.path.expanduser("~/Workspace/jzintv-20200712-src"))
JZINTV = os.environ.get("JZINTV", os.path.join(JZDIR, "bin", "linux", "jzintv"))
FUJINET = os.environ.get("FUJINET", "")
HOOK = 0x9BF0
KEYPAD = {"1": 0x81, "2": 0x41, "3": 0x21, "4": 0x82, "5": 0x42, "6": 0x22, "7": 0x84, "8": 0x44,
          "9": 0x24, "C": 0x88, "0": 0x48, "E": 0x28}
BUTTON = {"T": 0xA0, "L": 0x60, "R": 0xC0}
DISC = {"N": 0x04, "NE": 0x16, "E": 0x02, "SE": 0x13, "S": 0x01, "SW": 0x19, "W": 0x08, "NW": 0x1C}
FRAME_CYCLES = 14934
# the ECS keyboard's matrix: a line's keys (the line driven low on port $FE) by port $FF's bit, as
# the ECS's BASIC scans it and jzIntv's src/cfg/mapping.c has it (the table in jzIntv's
# doc/tech/ecs.html is this one on its side)
KEYBOARD = [["LEFT", ".", ";", "P", "ESC", "0", "RTN", None], [",", "M", "K", "I", "9", "8", "O", "L"],
            ["N", "B", "H", "Y", "7", "6", "U", "J"], ["V", "C", "F", "R", "5", "4", "T", "G"],
            ["X", "Z", "S", "W", "3", "2", "E", "D"], ["SPACE", "DOWN", "UP", "Q", "1", "RIGHT", "CTL", "A"]]

COLOURS = [(0x00, 0x00, 0x00), (0x00, 0x2D, 0xFF), (0xFF, 0x3D, 0x10), (0xC9, 0xCF, 0xAB),
           (0x38, 0x6B, 0x3F), (0x00, 0xA7, 0x56), (0xFA, 0xEA, 0x50), (0xFF, 0xFC, 0xFF),
           (0xBD, 0xAC, 0xC8), (0x24, 0xB8, 0xFF), (0xFF, 0xB4, 0x1F), (0x54, 0x6E, 0x00),
           (0xFF, 0x4E, 0x57), (0xA4, 0x96, 0xFF), (0x75, 0xCC, 0x80), (0xB5, 0x1A, 0x58)]
REGS = re.compile(r"^ ([0-9A-F]{4}) ([0-9A-F]{4}) ([0-9A-F]{4}) ([0-9A-F]{4}) ([0-9A-F]{4}) "
                  r"([0-9A-F]{4}) ([0-9A-F]{4}) ([0-9A-F]{4}) .*?(\d+)\s*$", re.M)


class Emu:
    def __init__(self, rom, sym, isr="label_FRAME_ISR"):
        env = dict(os.environ, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy", SDL_JOYSTICK_HIDAPI="0")
        args = [JZINTV, "-d", "-e", os.path.join(JZDIR, "rom", "exec.bin"), "-g", os.path.join(JZDIR, "rom", "grom.bin"),
                "-r1"]
        if os.environ.get("ECS") == "1":
            args += ["-s1", "-E", os.path.join(JZDIR, "rom", "ecs.bin")]
        else:
            args.append("-s0")
        if FUJINET:
            args.append("--fujinet=" + FUJINET)
        if os.environ.get("PAL") == "1":
            args.append("--pal")
        self.display = os.environ.get("JZDISPLAY", "")
        self.focused = False
        if self.display:                        # jzIntv's own window on that X display, for keys through it
            env.update(SDL_VIDEODRIVER="x11", DISPLAY=self.display, SDL_VIDEO_X11_WMCLASS="jzintv")
            env.pop("WAYLAND_DISPLAY", None)
            # (a software renderer and no VSync: an accelerated one waits for a
            # display's retrace, which an Xvnc never has, and the run stops dead)
            # Its key map: the ECS's keyboard with one attached, else the left
            # controller alone (jzIntv's map 1: the arrows its disc, Shift, Alt and
            # Control its three buttons, the numeric pad its keys; in map 0 a Shift
            # sent by xdotool presses both controllers' buttons, and the two cancel).
            args += ["--kbdmap=%d" % (2 if os.environ.get("ECS") == "1" else 1), "--gfx-swsurf=1", "--gfx-asyncb=1"]
        if os.environ.get("JZAUDIO"):           # jzIntv's own sound (the PSG as emulated), to that file
            args += ["-a44100", "-F" + os.environ["JZAUDIO"]]
        self.proc = subprocess.Popen(args + [rom], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                     stderr=subprocess.STDOUT, env=env, bufsize=0)
        self.buf = b""
        self.read_prompt()
        self.isr = None
        self.use(sym, isr)
        self.grom = open(os.path.join(JZDIR, "rom", "grom.bin"), "rb").read()
        self.frames = 0
        self.stack_at = self.stack_top = 0
        self.prof = None            # (pc A, pc B, [cycles at A or None], [pass costs], the variables)
        self.watch = None           # `watch`: the pictures held to the server's (class Watch)

    def use(self, sym, isr="label_FRAME_ISR"):
        """the symbols and the frame breakpoint of the ROM now running: isr a label of its
        own, or an address ($1004, the EXEC's interrupt entry, is every cartridge's: for a
        ROM that boots another, tools/intvrig/lobbyboot.py)"""
        if self.isr is not None:
            self.cmd("n %x" % self.isr)
        self.cmd("l " + sym)
        self.syms = {}
        for line in open(sym):
            value, _, name = line.strip().partition(" ")
            if name and re.match(r"^[0-9A-Fa-f]+$", value):
                self.syms[name] = int(value, 16)
        self.isr = isr if isinstance(isr, int) else self.syms[isr]
        self.cmd("b %x" % self.isr)

    def mark_stack(self):
        """IntyBASIC's stack (40 words: src/intv/Makefile): what isn't in use yet is marked
        $BEEF, for `stack` to find how far it went"""
        self.stack_base = self.syms["STACK"]
        self.stack_size = min(value for name, value in self.syms.items()
                              if value > self.stack_base and name.startswith(("var_&", "array_&"))) - self.stack_base
        for addr in range(self.stack_at + 1, self.stack_base + self.stack_size):
            self.poke(addr, 0xBEEF)

    def read_prompt(self):
        while True:
            end = self.buf.find(b"\n> ")
            if end < 0 and self.buf.startswith(b"> "):
                self.buf = self.buf[2:]
                return ""
            if end >= 0:
                out, self.buf = self.buf[:end + 1], self.buf[end + 3:]
                return out.decode("latin1")
            more = os.read(self.proc.stdout.fileno(), 65536)
            if not more:
                raise SystemExit("jzIntv exited:\n" + self.buf.decode("latin1")[-2000:])
            if os.environ.get("JZLOG"):         # (all it says, to that file: for the rig's own faults)
                with open(os.environ["JZLOG"], "ab") as log:
                    log.write(more)
            self.buf += more

    def cmd(self, text):
        self.proc.stdin.write((text + "\n").encode())
        self.proc.stdin.flush()
        return self.read_prompt()

    def run(self, count=1):
        """count frames (count stops in the frame handler)."""
        done = 0
        while done < count:
            out = self.cmd("r")
            hits = re.findall(r"Hit breakpoint at \$([0-9A-F]{4})", out)
            where = int(hits[-1], 16) if hits else None
            regs = REGS.findall(out)
            cycles = int(regs[-1][8]) if regs else None
            if regs:
                self.stack_at = int(regs[-1][6], 16)
            if where == self.isr or where is None:
                if regs:
                    self.stack_top = max(self.stack_top, self.stack_at)
                self.frames += 1
                done += 1
                if self.watch and self.frames % Watch.EVERY == 0:
                    self.watch.step(self)
            if self.prof and cycles is not None:
                first, last, start, costs, names = self.prof
                if where == first:
                    start[0] = cycles
                elif where == last and start[0] is not None:
                    tag = tuple(self.mem(self.addr(name), 1)[0] & 0xFFFF for name in names)
                    costs.append((cycles - start[0], tag))
                    start[0] = None

    def mem(self, addr, count):
        out = self.cmd("m %x %x" % (addr, count))
        words = {}
        for line in out.splitlines():
            hit = re.match(r"^([0-9A-F]{4}):((?:\s+[0-9A-F]{4}\*?){1,8})", line)
            if hit:
                base = int(hit.group(1), 16)
                for num, word in enumerate(re.findall(r"[0-9A-F]{4}", hit.group(2))):
                    words[base + num] = int(word, 16)
        return [words.get(addr + num, 0) for num in range(count)]

    def poke(self, addr, value):
        self.cmd("e %x %x" % (addr, value))

    def addr(self, name):
        if name.startswith("$"):                # an address as it is
            return int(name[1:], 16)
        upper = name.upper()
        for sym in ("var_" + upper, "var_&" + upper, "array_" + upper, "array_&" + upper, "label_" + upper,
                    "const_" + upper, name):
            if sym in self.syms:
                return self.syms[sym]
        raise SystemExit("no variable " + name)

    def var(self, name):
        return self.mem(self.addr(name), 1)[0]

    def stic(self):
        """(BACKTAB's 240 words, GRAM's 512 bytes, the MOBs' 24 registers, the border's colour)"""
        backtab = self.mem(0x200, 240)
        gram = [word & 0xFF for word in self.mem(0x3800, 512)]
        mobs = self.mem(self.syms["_mobs"], 24)
        border = self.mem(self.syms["_border_color"], 1)[0] & 15
        return backtab, gram, mobs, border

    def screen_text(self):
        backtab = self.mem(0x200, 240)
        rows = []
        for row in range(12):
            text = ""
            for col in range(20):
                word = backtab[row * 20 + col]
                text += "#" if word & 0x800 else chr((word >> 3 & 0x3F) + 32)
            rows.append(text)
        return rows

    def dump(self, path):
        backtab, gram, mobs, border = self.stic()
        with open(path, "w") as out:
            out.write(" ".join("%04X" % word for word in backtab) + "\n")
            out.write(" ".join("%02X" % byte for byte in gram) + "\n")
            out.write(" ".join("%04X" % word for word in mobs) + "\n")
            out.write("%d\n" % border)

    def render(self, path):
        from PIL import Image
        backtab, gram, mobs, border = self.stic()
        img = Image.new("RGB", (176, 208), COLOURS[border])
        pix = img.load()

        def card_rows(from_gram, card):
            if from_gram:
                return gram[(card & 63) * 8:(card & 63) * 8 + 8]
            return self.grom[card * 8:card * 8 + 8]

        front = [[False] * 192 for _ in range(160)]
        for row in range(12):
            for col in range(20):
                word = backtab[row * 20 + col]
                fore = word & 7
                back = (word >> 9 & 3) | (word >> 13 & 1) << 2 | (word >> 12 & 1) << 3
                bits = card_rows(bool(word & 0x800), word >> 3 & 0x3F)
                for line in range(8):
                    for dot in range(8):
                        lit = bits[line] >> (7 - dot) & 1
                        for half in (0, 1):
                            pix[8 + col * 8 + dot, 8 + (row * 8 + line) * 2 + half] = COLOURS[fore if lit else back]
                            front[col * 8 + dot][(row * 8 + line) * 2 + half] = bool(lit)
        for num in range(7, -1, -1):            # MOBs, 7 first so 0 ends on top
            xreg, yreg, attr = mobs[num], mobs[8 + num], mobs[16 + num]
            if not xreg & 0x200 or not xreg & 0xFF:
                continue
            left = (xreg & 0xFF) - 8
            wide = 2 if xreg & 0x400 else 1
            top = ((yreg & 0x7F) - 8) * 2
            tall = 16 if yreg & 0x80 else 8
            each = [1, 2, 4, 8][yreg >> 8 & 3]
            colour = COLOURS[(attr & 7) | (attr >> 9 & 8)]
            card = attr >> 3 & 0xFF
            if tall == 16:
                card &= ~1
            rows = []
            for part in range(tall // 8):
                rows += card_rows(bool(attr & 0x800), card + part)
            if yreg & 0x800:
                rows = rows[::-1]
            for line, bits in enumerate(rows):
                for dot in range(8):
                    if not bits >> (7 - dot) & 1:
                        continue
                    across = 7 - dot if yreg & 0x400 else dot
                    for more in range(wide):
                        for down in range(each):
                            spot_x, spot_y = left + across * wide + more, top + line * each + down
                            if 0 <= spot_x < 160 and 0 <= spot_y < 192:
                                if attr & 0x2000 and front[spot_x][spot_y]:
                                    continue
                                pix[8 + spot_x, 8 + spot_y] = colour
        img.resize((176 * 6, 208 * 7 // 2), Image.NEAREST).save(path)

    def press(self, byte, frames=4):
        self.poke(HOOK, 0xA5)
        self.poke(HOOK + 1, byte)
        self.run(frames)
        self.poke(HOOK + 1, 0)
        self.run(3)

    def keyboard(self, key, frames=4):
        """a key of the ECS's keyboard, down for frames frames (the lines the hook hands KB_SCAN)"""
        for line, keys in enumerate(KEYBOARD):
            if key in keys:
                self.poke(HOOK, 0xA5)
                self.poke(HOOK + 6 + line, 1 << keys.index(key))
                self.run(frames)
                self.poke(HOOK + 6 + line, 0)
                self.run(3)
                return
        raise SystemExit("no key %r on the ECS's keyboard" % key)


XKEYS = {"RTN": "Return", "ESC": "Escape", "SPACE": "space", " ": "space", "LEFT": "Left", "RIGHT": "Right",
         "UP": "Up", "DOWN": "Down", ",": "comma", ".": "period", ";": "semicolon"}


def xkey(emu, key, frames=4):
    """a key of the host's keyboard pressed in jzIntv's own window (JZDISPLAY), down for frames
    frames: the ECS's keyboard as jzIntv emulates it, so the ROM's own scan of its ports reads it"""
    env = dict(os.environ, DISPLAY=emu.display)
    env.pop("WAYLAND_DISPLAY", None)
    if not emu.focused:
        found = subprocess.run(["xdotool", "search", "--class", "jzintv"], env=env, capture_output=True, text=True)
        windows = found.stdout.split()
        if not windows:
            raise SystemExit("no jzIntv window on " + emu.display)
        subprocess.run(["xdotool", "windowfocus", windows[-1]], env=env, check=True)
        subprocess.run(["xdotool", "mousemove", "--window", windows[-1], "20", "20"], env=env, check=True)
        emu.focused = True
        emu.run(4)
    name = XKEYS.get(key.upper()) or (key.lower() if len(key) == 1 else key)
    subprocess.run(["xdotool", "keydown", name], env=env, check=True)
    emu.run(frames)
    subprocess.run(["xdotool", "keyup", name], env=env, check=True)
    emu.run(3)


def show(emu, name=None):
    if name:
        print("--- %s (frame %d) ---" % (name, emu.frames))
    for row, text in enumerate(emu.screen_text()):
        print("%2d|%s|" % (row, text))


class Watch:
    """The picture a live round shows, held to what the server sent: the rig's
    tap (server/cmd/intvtap) writes each whole scene as the display it
    should make; once the client has one whole on its screen, and its cards
    are all in GRAM, the picture's ten rows, the pool's cards and the pin's
    MOBs are compared with it, word for word. Each scene once."""
    EVERY = 8                           # frames between looks
    POOL, PIC_FIRST, PIC_LAST = 24, 20, 220
    FLAG, POLE = 3, 4                   # the pin's MOBs (gen/intv/tab.bas)
    VISIBLE = 0x0200

    def __init__(self, folder, out):
        self.folder, self.out = folder, out
        self.last = None                # the scene's number last compared
        self.ready = None               # ...and the one seen whole at the look before this
        self.scenes = self.wrong = self.missing = 0
        self.waited = 0

    def step(self, emu):
        num = emu.var("view_sv") & 0xFF
        whole = (emu.var("pic_on") & 0xFF and emu.var("view_whole") & 0xFF
                 and not emu.var("bar_due") & 0xFF and not emu.var("pin_due") & 0xFF
                 and emu.mem(emu.addr("GRQ_H"), 1)[0] == emu.mem(emu.addr("GRQ_T"), 1)[0])
        if not whole or num == self.last:
            self.ready = None
            return
        if self.ready != num:           # (whole for two looks: a pass drawing it has ended)
            self.ready = num
            return
        path = os.path.join(self.folder, "scene-%d.stic" % num)
        if not os.path.exists(path):
            self.waited += 1
            if self.waited == 40:
                print("f%d watch: scene %d is on the screen, and the tap never saw it whole" % (emu.frames, num))
                self.missing += 1
                self.last = num
            return
        self.waited = 0
        self.last = num
        self.scenes += 1
        lines = open(path).read().splitlines()
        want_words = [int(word, 16) for word in lines[0].split()]
        want_gram = [int(byte, 16) for byte in lines[1].split()]
        want_mobs = [int(word, 16) for word in lines[2].split()]
        cards = int(lines[4])
        got_words, got_gram, got_mobs, _ = emu.stic()
        gauge = emu.var("bar_on") & 0xFF
        wrong = []
        for spot in range(self.PIC_FIRST, self.PIC_LAST):
            if gauge and spot % 20 == 0:
                continue                # (the gauge is that column)
            if want_words[spot] != got_words[spot]:
                wrong.append("the card at column %d, row %d is %04X, not %04X"
                             % (spot % 20, spot // 20, got_words[spot], want_words[spot]))
        for card in range(self.POOL, self.POOL + cards):
            want_card, got_card = want_gram[card * 8:card * 8 + 8], got_gram[card * 8:card * 8 + 8]
            if want_card != got_card:
                wrong.append("GRAM card %d is %s, not %s" % (card, bytes(got_card).hex(), bytes(want_card).hex()))
        for mob in (self.FLAG, self.POLE):
            want_reg = [want_mobs[mob], want_mobs[8 + mob], want_mobs[16 + mob]]
            got_reg = [got_mobs[mob], got_mobs[8 + mob], got_mobs[16 + mob]]
            if want_reg[0] & self.VISIBLE and want_reg != got_reg:
                wrong.append("MOB %d (the pin's) is %04X %04X %04X, not %04X %04X %04X" % ((mob,) + tuple(got_reg) + tuple(want_reg)))
        if wrong:
            self.wrong += len(wrong)
            print("f%d watch: scene %d: %d differ" % (emu.frames, num, len(wrong)))
            for line in wrong[:6]:
                print("  " + line)
            emu.dump(os.path.join(self.out, "watch-%d.stic" % num))
            emu.render(os.path.join(self.out, "watch-%d.png" % num))

    def report(self):
        print("watch: %d scenes held to the server's, %d words differ, %d the tap never saw"
              % (self.scenes, self.wrong, self.missing))


def profile(emu, args):
    first, last = emu.addr(args[0]), emu.addr(args[1])
    emu.cmd("b %x" % first)
    emu.cmd("b %x" % last)
    emu.prof = (first, last, [None], [], args[3:])
    emu.run(int(args[2]))
    tagged = emu.prof[3]
    costs = sorted(cost for cost, _ in tagged)
    emu.prof = None
    for stop in (first, last):
        if stop != emu.isr:                 # (run counts its frames by that one)
            emu.cmd("n %x" % stop)
    if not costs:
        print("prof %s-%s: no passes" % (args[0], args[1]))
        return
    print("prof %s-%s: %d passes, average %d cycles, least %d, median %d, most %d, %d of a frame or more"
          % (args[0], args[1], len(costs), sum(costs) // len(costs), costs[0], costs[len(costs) // 2], costs[-1],
             sum(1 for cost in costs if cost >= FRAME_CYCLES)))
    if args[3:]:                            # by the variables' values at B
        groups = {}
        for cost, tag in tagged:
            groups.setdefault(tag, []).append(cost)
        for tag in sorted(groups):
            group = sorted(groups[tag])
            print("  %s: %d passes, median %d, most %d, %d late" % (
                " ".join("%s=%d" % pair for pair in zip(args[3:], tag)), len(group), group[len(group) // 2],
                group[-1], sum(1 for cost in group if cost >= FRAME_CYCLES)))


def step(emu, line, outdir):
    """one line of a scenario"""
    line = line.split("#", 1)[0].strip()
    if not line:
        return
    verb, _, rest = line.partition(" ")
    args = rest.split()
    if verb == "wait":
        emu.run(int(rest))
    elif verb == "snap":
        emu.render(os.path.join(outdir, rest + ".png"))
        show(emu, rest)
    elif verb == "text":
        show(emu)
    elif verb == "dump":
        emu.dump(os.path.join(outdir, rest + ".stic"))
    elif verb == "key":
        emu.press(KEYPAD[rest.upper()])
    elif verb == "btn":
        emu.press(BUTTON[rest.upper()])
    elif verb == "disc":
        emu.press(DISC[args[0].upper()], int(args[1]) if len(args) > 1 else 4)
    elif verb == "hold":
        emu.press(int(args[0], 16), int(args[1]))
    elif verb == "set":
        emu.poke(HOOK, 0xA5)
        emu.poke(HOOK + 1, int(rest, 16))
    elif verb == "kbd":
        emu.keyboard(args[0].upper(), int(args[1]) if len(args) > 1 else 4)
    elif verb == "type":
        for key in re.findall(r"\[[A-Za-z]+\]|.", rest):
            emu.keyboard(key.strip("[]").upper() if len(key) > 1 else key.upper())
    elif verb == "xkey":
        xkey(emu, args[0], int(args[1]) if len(args) > 1 else 4)
    elif verb == "xtype":
        for key in re.findall(r"\[[A-Za-z]+\]|.", rest):
            xkey(emu, key.strip("[]") if len(key) > 1 else key)
    elif verb in ("until", "untilnot"):
        parts = rest.rsplit(" ", 1)
        most, text = 3600, rest
        if len(parts) == 2 and parts[1].isdigit():
            text, most = parts[0], int(parts[1])
        ran = 0
        while ran < most:
            emu.run(10)
            ran += 10
            if any(text in row for row in emu.screen_text()) == (verb == "until"):
                break
        print("%s %r: %d frames (%s)" % (verb, text, ran, "ok" if ran < most else "TIMEOUT"))
    elif verb == "untilvar":
        most = int(args[2]) if len(args) > 2 else 3600
        want = int(args[1], 0)
        ran = 0
        while ran < most and (emu.var(args[0]) & 0xFF) != want:
            emu.run(5)
            ran += 5
        print("untilvar %s=%d: %d frames (%s)" % (args[0], want, ran, "ok" if ran < most else "TIMEOUT"))
    elif verb == "film":
        for shot in range(int(args[2])):
            emu.run(int(args[1]))
            emu.render(os.path.join(outdir, "%s_%03d.png" % (args[0], shot)))
    elif verb == "vars":
        print("f%d vars" % emu.frames, " ".join("%s=%d" % (name, emu.var(name) & 0xFFFF) for name in args))
    elif verb == "trace":
        for _ in range(int(args[0])):
            emu.run(int(args[1]))
            print("f%d" % emu.frames, " ".join("%s=%d" % (name, emu.var(name) & 0xFFFF) for name in args[2:]))
    elif verb == "peek":
        words = emu.mem(int(args[0], 16), int(args[1]) if len(args) > 1 else 1)
        print("peek", rest, " ".join("%04X" % word for word in words))
    elif verb == "poke":
        for num, value in enumerate(args[1:]):
            emu.poke(int(args[0], 16) + num, int(value))
    elif verb == "setvar":
        emu.poke(emu.addr(args[0]), int(args[1], 0))
    elif verb == "where":
        # the stack in the frame handler (the interrupted PC is among the words saved)
        words = emu.mem(emu.stack_base, max(1, emu.stack_at - emu.stack_base + 1))
        print("where: R6=$%04X" % emu.stack_at, " ".join("%04X" % word for word in words))
    elif verb == "stack":
        words = emu.mem(emu.stack_base, emu.stack_size)
        used = max([num for num, word in enumerate(words) if word != 0xBEEF] + [0])
        print("stack: %d of %d words used at most; R6 in the frame handler at most $%04X"
              % (used + 1, emu.stack_size, emu.stack_top))
    elif verb == "prof":
        profile(emu, args)
    elif verb == "reset":           # the console's RESET: the EXEC's start, all RAM as it was
        emu.cmd("g 7 1000")
        emu.run(2)
        emu.mark_stack()
    elif verb == "seen":            # seen ROW N: every text the screen's row ROW held over N frames, a look a frame
        texts = {}
        for _ in range(int(args[1])):
            emu.run(1)
            words = emu.mem(0x200 + int(args[0]) * 20, 20)
            now = "".join("#" if word & 0x800 else chr((word >> 3 & 0x3F) + 32) for word in words)
            texts[now] = texts.get(now, 0) + 1
        for now, count in texts.items():
            print("seen row %s: |%s| %d frames" % (args[0], now, count))
    elif verb == "watch":           # from here on, every scene shown is held to the tap's (TAPDIR, or a folder)
        emu.watch = Watch(rest or os.environ["TAPDIR"], outdir)
    else:
        raise SystemExit("unknown: " + line)


def main():
    faulthandler.register(signal.SIGUSR1)               # (kill -USR1: where a stuck run is)
    rom, scen, outdir = sys.argv[1], sys.argv[2], sys.argv[3]
    os.makedirs(outdir, exist_ok=True)
    emu = Emu(rom, rom[:-4] + ".sym")
    lines = open(scen).read().splitlines() if scen != "-" else sys.stdin.read().splitlines()
    first = lines[0].split("#", 1)[0].split() if lines else []
    if first and first[0] == "test":
        emu.poke(HOOK + 2, 0x5A)
        emu.poke(HOOK + 3, 0xA5)
        emu.poke(HOOK + 4, int(first[1]))
        emu.poke(HOOK + 5, int(first[2]) if len(first) > 2 else 0)
        lines = lines[1:]
    if os.environ.get("RANDRAM") == "1":                # the cartridge's RAM as a console leaves it (CONFIG's)
        import random
        rnd = random.Random(1)
        for addr in range(0x8000, HOOK):
            emu.poke(addr, rnd.randrange(0x10000))
    emu.run(1)                                          # into the frame handler: past the program's start
    emu.mark_stack()
    if not emu.display:                                 # (with its own window, the ports themselves are read
        emu.poke(HOOK, 0xA5)                            # until a line of the scenario presses through the hook)
        emu.poke(HOOK + 1, 0)
    for line in lines:
        step(emu, line, outdir)
    if emu.watch:
        emu.watch.report()
    emu.proc.stdin.write(b"q\n")
    emu.proc.stdin.flush()
    emu.proc.wait()


if __name__ == "__main__":
    main()
