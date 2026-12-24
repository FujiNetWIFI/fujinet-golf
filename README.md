# FujiNet Golf

A round of golf for up to eight on FujiNet, on whatever machines they have.
One server plays the game; every client is sent the hole already drawn for
its own screen, so an Atari, a monochrome terminal and a console with twenty
rows of cards all see the same shot land in the same place.

- **Server** (`server/`, Go, standard library only): `golfd` runs the rooms,
  the ball, the bots, the course library and the course editor.
- **Course editor**: a web page `golfd` serves. Anyone can draw a course;
  a published course gets a number, and any room's host can play it.
- **Clients** (`src/`): the Atari 400/800/XL/XE, the Atari 5200, the
  Apple II (hi-res and double hi-res), the Coleco Adam and the
  ColecoVision. The rest are ports to come (docs/PORTING.md).

The game is our own: the mechanics are the genre's (a view from behind the
golfer redrawn for each shot, a three-click swing gauge), the courses, the
art, the words and the sounds are original. No real course is copied.

## Playing (Atari)

Pick FujiNet Golf in the FujiNet lobby, or boot
`tnfs://apps.irata.online/fujinet-golf/atari/golf.atr` (48K, no cartridge;
the 5200's cartridge image is `.../fujinet-golf/atari5200/golf.a52`). Your
own build is `r2r/atari/golf.atr`. From the lobby the game sits you
straight down in the room you picked; started by itself it asks your name
and lists the server's rooms.

**The waiting room.** The first to sit down is the host. The host's stick
moves down the list and changes a line: the course (left and right step
through the library; or type a course's number and RETURN), the holes (all,
front nine, back nine, three), PLAY (IN TURN, or ALL AT ONCE for a quicker
round), how many bots and how good, the wind, the shot clock, gimmes, and
whether greens tilt. FIRE starts the round. ESC leaves.

**A hole.** The picture is the hole from behind your ball. Above it: the
hole, its par and length, the wind and where it blows in this view. Under
it: whose shot, the distance to the pin, the lie; the club and how far it
carries; the last shot's result.

| | |
|---|---|
| stick left, right | move the aim mark (hold it at the picture's edge to turn the view) |
| `<` `>` | turn the view |
| stick up, down | a longer or shorter club (the caddie hands you one to start) |
| FIRE | the swing gauge: see below |
| `M` | the hole from above, and back |
| `S` | the scorecard, and back |
| ESC | close the map or the card; else leave the room |

On the 5200: the stick aims and picks the club, the top button is FIRE, the
lower button the map, `#` the scorecard, `4` and `6` turn the view, `*` is
ESC and START is RETURN; a name is picked from a wheel of letters.

**On the Apple II** (`tnfs://apps.irata.online/fujinet-golf/apple2/golf.po`,
a ProDOS disk; your own build is `r2r/apple2/golf.po`): the disk holds two
programs and starts the one for the machine. On a II+, whose ROM starts
only a Disk II by itself, type `PR#7` (the FujiNet's slot) at BASIC's
prompt. A 128K //e, a //c or a
IIgs plays in double hi-res, sixteen colours; any other Apple II with 64K
(a II+, a 64K //e) plays in hi-res. Hold `H` or `D` while the disk boots,
or press it at the title, for the other; in hi-res `C` at the title changes
to the fills for a screen of one colour (a green or amber monitor) and
back. The arrows aim; up and down, or `A` and `Z` (a II+ has no up and down
arrows), pick the club and move down lists; SPACE or a joystick's button
(Open-Apple) is FIRE; `M`, `S`, `<` `>`, RETURN and ESC are as above. A
joystick works too. The sounds play on a Mockingboard when there is one,
else as clicks of the speaker; a II+ with no Mockingboard has no clock, and
times the swing gauge by its own loop.

**On the Coleco Adam** (`tnfs://apps.irata.online/fujinet-golf/adam/golf.ddp`,
or `golf.dsk` for a disk drive; your own builds are in `r2r/adam/`): the
picture is 256 dots wide with six rows of words under it, each thing on a
row of its own. The keys are the Atari's: the arrows or a joystick aim and
pick the club, the space bar or the joystick's button is FIRE, `M`, `S`,
`<` `>`, RETURN and ESC as above. On a controller's keypad `#` is RETURN,
`*` is ESC, and the digits type a course's number.

**On the ColecoVision** (the FujiNet cartridge, a stock console: no
expansion; `tnfs://apps.irata.online/fujinet-golf/coleco/golf.col`, your
own build `r2r/coleco/golf.col`): the same screen. The stick aims and picks
the club, the left button is FIRE, the right button the map, `#` the
scorecard (and RETURN where a number is typed), `4` and `6` turn the view,
`*` is ESC. A name is picked from a wheel of letters: up and down turn it,
FIRE takes the letter, left takes one back, `#` is done. In the waiting
room the host types a course's number on the keypad.

**The swing gauge.** FIRE starts it rising. FIRE again takes that much
power: the ticks are 10% apart (the gauge's height is the square root of
the power, so soft shots have as much room as hard ones); the zone at the
top is past 100%, where the shot goes farther and every mistake counts for
more. A mark then falls back down. FIRE as it crosses the line at the
bottom of the gauge hits the ball straight; early hooks it left, late (in
the zone under the line) slices it right. Let the gauge fall back without
taking the power and nothing is swung.

**Putting** is the same gauge with the putter: the words say how many feet
the full gauge rolls a ball on a flat green, and which way and how steeply
this green falls. The aim mark is on the cup to begin with.

**Rules.** Stroke play. In turn, whoever is farthest from the hole plays.
Water costs a stroke and a drop where the ball crossed in; out of bounds a
stroke and the same shot again. A ball in a tree's crown may be knocked
down. A hole is picked up at twice par plus two. With gimmes on, a ball
left close to the hole is given with one more stroke. If the shot clock
runs out the caddie swings for you; twice running and a bot plays on in
your name until you touch the controls. A seat whose player leaves is
played by a bot; come back under the same name and it is yours again.
Someone joining mid-round starts at the hole being played, with two over
par for each hole already gone.

## Courses

The course editor is at <https://apps.irata.online/golf/>: what is
published there can be played in the rooms on fujinet.online a minute
later (a host types the course's number in the waiting room).

`golfd -web :9915 -data ./data` serves an editor of your own at
`http://host:9915/`.
Draw ground (fairway, green, sand, water; everything else is rough) as
shapes, plant trees, place the tee and the pin, set par and the green's
fall. The preview is the server's own renderer: pick a machine and see the
hole as that machine will draw it. **Test play** has a bot play every hole.
**Save** keeps the course on the server and gives you an edit link (the
page's address: there are no accounts; whoever has the link can change the
course). **Publish** checks the course (a pin on a green, a tee, a good
player can finish every hole) and gives it a number; publishing again
replaces it for new rounds and never changes a round being played.

A game server elsewhere follows a library with `golfd -library
http://host:9915/`. `golfd -hide NUM` (with `-data`) takes a course off the
list. The format is in `server/internal/course/course.go`; the two courses
every server has are in `server/courses/` (drafts made by
`tools/mkcourse.py`).

## Building and running

    make server                  server/golfd, server/refview
    make test                    the server's tests
    make atari                   r2r/atari/golf.atr (cc65 in the defoogi container)
    make atari5200               r2r/atari5200/golf.a52 (the FujiNet 5200 cartridge, flat 32K)
    make apple2                  r2r/apple2/golf.po (hi-res and double hi-res, one ProDOS disk)
    make adam                    r2r/adam/golf.ddp and golf.dsk (z88dk's zsdcc, in the defoogi container)
    make coleco                  r2r/coleco/golf.col (the FujiNet cartridge's image; z88dk's z80asm)
    make SERVER=host:9914 atari  ...asking that server when the lobby named none
    make proto                   src/proto.h from the server's constants

    server/golfd                         rooms on :9914
    server/golfd -web :9915 -data data   ...and the editor and the library
    server/golfd -stream= -web 127.0.0.1:9915 -data data
                                         the editor and the library alone, for a
                                         proxy to serve at any path (GOLF_WEB_PROXY=1:
                                         the limits count by X-Forwarded-For)
    server/golfd -library URL            rooms that play the courses published there
    cd server && go run ./cmd/golfping HOST:9914   is it up: its rooms and courses

`server/golfd.service` is a systemd unit for it (every setting is an
environment variable: the stream's address, the editor's, the courses'
folder, a library to follow).

`golfd` lists its rooms in the FujiNet lobby only when `GOLF_LOBBY` is `qa`,
`prod` or a lobby's URL; `GOLF_SERVER_URL` is the address clients are given
and `GOLF_CLIENT_ATARI` (and so on) each platform's image. `GOLF_REGION`
defaults to `us`.

## Checking

- `make test`: the ball, the bots (every tier finishes both courses, better
  tiers score lower), the rules, every display family's pictures (the bytes
  a client is sent decode to the picture the server fitted, and obey the
  client's display), scripts within a pixel of the true flight, whole rounds
  over TCP, the library and the editor's API.
- `make editor-test`: the editor in a headless Firefox (draw, plant, undo,
  preview, save, test play, publish, reopen).
- `make fixture && make atari TEST=1 && tools/atarisim/refcheck.py`: the
  Atari's picture memory against the server's reference, pixel for pixel
  (0 is the gate), and a drive's script played to its end.
- `tools/atarisim/rig.sh SCRIPT OUT`: the Atari client live against a
  private `golfd` and fujinet-pc, in a network namespace of their own.
  `tools/a52sim/rig.sh SCENARIO OUT` is the 5200's, in MAME.
- `make fixture-apple2 && make apple2 TEST=1 && tools/a2sim/refcheck.py`: the
  Apple II's hi-res page (and the auxiliary memory's half, in double
  hi-res) against the page bytes the server's reference makes, byte for
  byte (0 is the gate), in MAME; `MACHINE=apple2p` runs it on a II+.
- `tools/a2rig/rig.sh SCRIPT OUT`: the Apple II client live (AppleWin's
  core with a FujiNet in it, from fujinet-go-apple2-desktop) against a
  private `golfd`. `MODE=hgr` or `dhgr` picks the program.
- `make fixture && make adam TEST=1 && tools/tmssim/refcheck.sh adam
  r2r/adam-test/golf.ddp build/adam-test/golf.map` (and `make coleco TEST=1`,
  `refcheck.sh cv r2r/coleco-test/golf.col build/coleco-test/golf.map`): the
  TMS9918A's picture memory against the server's reference (0 pixels is the
  gate), a drive's script played to its end, and the VDP timing guard at 0:
  no access to the VDP nearer the last than the chip allows while it draws.
- `tools/adamrig/rig.sh SCRIPT OUT` and `tools/cvrig/rig.sh SCRIPT OUT`:
  the Adam and the ColecoVision live against a private `golfd` and a
  fujinet-pc, the guard on throughout. The ColecoVision's console runs the
  FujiNet cartridge's own mailbox code (from a fujinet-firmware checkout);
  `EMU=mame` plays it in MAME instead (`MACHINE=colecop`: at 50 Hz).
  `tools/coleco/checkram.py` says how much of the console's 1K a run used.
- `server/refview -course FILE -sheet DIR`: every display family's picture
  of a few holes, for judging the look. `-as a2hgr -screen mono` and
  `-as a2dhgr -words` are the Apple II's screens.

## Layout

| | |
|---|---|
| `server/internal/course` | a course: vector shapes in yards, the ground at a point |
| `server/internal/sim` | the ball: flight, wind, bounce, roll, trees, the cup |
| `server/internal/bot` | the bots and the caddie |
| `server/internal/project` | the camera, the picture fitted to a display family, SCENE and SCRIPT |
| `server/internal/view` | the reference client: what the bytes decode to |
| `server/internal/game` | a room's round: seats, turns, strokes, the card |
| `server/internal/library`, `web` | the courses on disk, the editor and its API |
| `server/internal/server`, `proto`, `lobby` | the stream protocol, the rooms, the lobby |
| `src/` | the client, platform neutral; `src/platform-specific/*.h` is what a platform implements |
| `src/atari/` | the Atari: ANTIC mode E, display list interrupts for the bands, players and missiles |
| `src/apple2/` | the Apple II: hi-res and double hi-res from one source, layers kept and put back for what moves |
| `server/internal/apple2` | the Apple II's fills, page bytes and screens: the client's tables are written from it (`cmd/a2gen`) |
| `src/tms9918/`, `src/sn76489/` | the TMS9918A's picture, words, sprites and gauge, and the SN76489A's sounds, in Z80 assembler: the Adam's and the ColecoVision's (an MSX's, one day) |
| `src/adam/` | the Coleco Adam: the shared C on EOS, AdamNet and the keyboard |
| `src/coleco/` | the stock ColecoVision: the whole client in assembler, for 1K of RAM |
| `docs/PROTOCOL.md`, `docs/PORTING.md` | the wire format; how a new machine is added |
