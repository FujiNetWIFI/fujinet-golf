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
  Apple II (hi-res and double hi-res), the Coleco Adam, the ColecoVision,
  the Color Computer 1, 2 and 3, the IBM PC (CGA, the PCjr and Tandy 1000,
  VGA and MCGA), the Intellivision, the Heathkit H89, the Atari 2600, the
  Bally Astrocade, the Fairchild Channel F, the RCA Studio II, the ZX
  Spectrum, the Ohio Scientific Challenger 1P, the Emerson Arcadia 2001,
  the NES, the Sega Master System, the Magnavox Odyssey 2, the Atari 7800
  and the Tesla PMD 85.
  The rest are ports to come (docs/PORTING.md).

The game is our own: the mechanics are the genre's (a view from behind the
golfer redrawn for each shot, a three-click swing gauge), the courses, the
art, the words and the sounds are original. No real course is copied.

## Playing (Atari)

Pick FujiNet Golf in the FujiNet lobby, or boot
`tnfs://apps.irata.online/fujinet-golf/atari/golf.atr` (48K, no cartridge;
the 5200's cartridge image is `.../fujinet-golf/atari5200/golf.a52`). Your
own build is `r2r/atari/golf.atr`. From the lobby the game goes
straight to the room you picked; started by itself it asks your name and
lists the server's rooms.

**The waiting room.** The first to sit down is the host. The host's stick
moves down the list and changes a line: the course (left and right step
through the library; or type a course's number and RETURN), the holes (all,
front nine, back nine, three), PLAY (IN TURN, or ALL AT ONCE for a quicker
round), how many bots and how good, the wind, the shot clock, gimmes, and
whether greens tilt. FIRE starts the round. ESC leaves.

**Playing or watching.** Going into a room the game asks: PLAY or WATCH.
Change your mind on the YOU line in the waiting room (left or right), or in
the middle of a round on the scorecard (up or down); `W` does it on a
keyboard (the Studio II's keys are 4 and 6, and 2 and 8). Get up during a
round and a bot plays your card on; sit down again and it is yours.
Somebody new gets a free seat, or a bot's with its card. With every seat
taken by people you keep watching. A round needs at least one player to
start it.

**The commentary.** The row under the picture that says what the last shot
did is the server's play by play, for players and watchers alike: a big
drive, a putt for birdie, who leads after each hole, who won. The scorecard
shows the latest too. Where the row is also the one that says whose shot it
is (the Astrocade, the Channel F, the Intellivision, the 2600, the Odyssey
2), a line stays a few seconds.

**A hole.** The picture is the hole from behind your ball. Above it: the
hole, its par and length, the wind and where it blows in this view. Under
it: whose shot, the distance to the pin, the lie; the club and how far it
carries; the commentary.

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
a ProDOS disk; your own build is `r2r/apple2/golf.po`): the disk holds three
programs and starts the one for the machine. On a II+, whose ROM starts
only a Disk II by itself, type `PR#7` (the FujiNet's slot) at BASIC's
prompt. A IIgs (256K, ROM 01 or 03) plays in Super Hi-Res, 320 by 200 with
a palette a line, and the sounds and the title's tune are its Ensoniq's; a
128K //e or a //c plays in double hi-res, sixteen colours; any other Apple
II with 64K (a II+, a 64K //e) plays in hi-res. Hold `H`, `D` or (on a
IIgs) `G` while the disk boots, or press it at the title, for another; in hi-res `C` at the title changes
to the fills for a screen of one colour (a green or amber monitor) and
back. The arrows aim; up and down, or `A` and `Z` (a II+ has no up and down
arrows), pick the club and move down lists; SPACE or a joystick's button
(Open-Apple) is FIRE; `M`, `S`, `<` `>`, RETURN and ESC are as above. A
joystick works too. Except on a IIgs in Super Hi-Res, the sounds play on a Mockingboard when there is one,
else as clicks of the speaker; a II+ with no Mockingboard has no clock, and
times the swing gauge by its own loop. ESC at the title quits.

A IIgs can start it from GS/OS as well: put the disk in one of the FujiNet's
drives, open GOLF in the Finder and double-click the flag, `GOLF.SYSTEM`.
ESC at the title goes back to the Finder. To keep it on a hard disk, copy
`GOLF.SYSTEM`, `GOLFH`, `GOLFD` and `GOLFG` into a folder together, and
`GOLF.ICONS` into the hard disk's own `Icons` folder.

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

**On the Color Computer** (`tnfs://apps.irata.online/fujinet-golf/coco/golf.dsk`;
your own build is `r2r/coco/golf.dsk`): one disk for every Color Computer.
`RUNM"GOLF"` (what the lobby types; the disk's AUTOEXEC.BAS does the same)
starts a small program that looks at the machine and loads the game made
for it. A CoCo 3 has the picture in 320 pixels and sixteen colours, with
three rows of words under it; it asks once whether its monitor is RGB or
composite, and CLEAR changes that at any time. A CoCo 1 or 2 needs 64K and
plays in four colours (green, yellow, blue and red: no artifact colours,
so a PAL set and an RGB monitor show the same picture), with six rows of
words under it; hold `2` while the disk starts and a CoCo 3 plays that
version too. The arrows or the right joystick aim and pick the club; SPACE
or the joystick's button is FIRE; `M`, `S` and `<` `>` are as above; ENTER
is RETURN and BREAK is ESC. SHIFT-CLEAR turns the sound off and on.

**On an IBM PC** (`tnfs://apps.irata.online/fujinet-golf/msdos/golf.img`,
a 360K disk with no DOS on it: the lobby mounts it and runs its
`AUTOEXEC.BAT`, the PC's own boot disk with FUJINET.SYS staying in charge;
your own build is `r2r/msdos/golf.img`): the disk holds three programs and
`GSEL` starts the one for the machine. `GOLFVGA` is for a VGA or an MCGA:
256 colours, the sky and the ground shaded. `GOLFJR` is for a PCjr or a
Tandy 1000: their sixteen colours, and the sounds on their three-voice
chip. `GOLF` is for everything else, a CGA or an EGA: four colours, a PC or
XT with 128K is enough. One typed on the wrong machine starts the right
one; a PCjr with too little free memory for its sixteen colours (a 128K
PCjr with much loaded) runs `GOLF`. The arrows aim; up and down, or `A` and
`Z`, pick the club and move down lists; SPACE is FIRE; `M`, `S`, `<` `>`,
ENTER and ESC are as above, and ESC at the title goes back to the lobby. A
joystick works too: its first button is FIRE, its second the map. `GOLF`
and `GOLFVGA` play the sounds on the speaker.

**On the Intellivision** (the FujiNet cartridge;
`tnfs://apps.irata.online/fujinet-golf/intv/golf.rom`, your own build
`r2r/intv/golf.rom`): the picture is twenty cards by ten, with the hole,
its par and the wind over it and one row of words under it; the swing
gauge is the picture's left edge. The disc aims, and its up and down pick
the club and move down lists; a top button is FIRE; the lower left button
is the map and the lower right one the scorecard; `4` and `6` turn the
view; ENTER is RETURN and CLEAR is ESC; `0` turns the sound off and on. A
name is picked from a wheel of letters: up and down turn it, FIRE takes
the letter, CLEAR takes one back, ENTER is done. In the waiting room the
host types a course's number on the keypad. With an ECS plugged in, its
keyboard is the keyboard machines': the arrows, SPACE, `M`, `S`, the comma
and the full stop for `<` and `>`, RTN and ESC, and a name is typed. A
keypad overlay to print and cut out is in the fujinet-boxes repository
(`intellivision/out/overlay-golf-print.pdf`).

**On the Heathkit H89** (the FujiNet card; a disk for CP/M,
`tnfs://apps.irata.online/fujinet-golf/h89/golf.h8d`, and one for HDOS,
`.../fujinet-golf/h89-hdos/golf.h8d`; your own builds are
`r2r/h89-cpm/golf.h8d` and `r2r/h89-hdos/golf.h8d`): `GOLF` at the prompt.
The picture is the terminal's own characters, white on black, 64 wide and
22 rows tall: the sky and the rough are black, with a line for the
horizon; the fairway is white, the green grey, sand white with specks,
water lined, and the trees and the pin stand white against the sky. The
shot's words are in a panel to its left, with the swing gauge between the
two; a row of words is over them and two are under. The terminal is sent
only what changes: a new view is a little over a second in coming, the aim
mark and the ball in flight a few bytes a move. The gauge stands empty
beside the picture for as long as the shot is yours. Where the console is
at 9600 baud the game sets it and the terminal to 19200 for as long as it
runs, and goes on at 9600 if the terminal does not answer there. The
arrows aim (with REPEAT held the mark runs); up and down pick the club and
move down lists; SPACE is FIRE; `M`, `S`, `<` `>` (or the comma and the
full stop), RETURN and ESC are as above. The bell rings for a shot hit, a
ball in the cup, your turn and a mistake. If the machine is reset in the
middle of a game the terminal is still at 19200: turn it off and on, or
with OFF LINE down type ESC, `r` and `L`.

**On the Atari 2600** (the FujiNet cartridge;
`tnfs://apps.irata.online/fujinet-golf/atari2600/golf.bin`, and
`golf-pal.bin` beside it for a PAL console; your own builds are in
`r2r/atari2600/`): the picture is the playfield, forty pixels by eighty
rows and two colours a row, with the pin, the ball and the golfer over it.
Two rows of words under it say the hole, its par and the wind, then the
club and how far it goes, the way to the pin and the lie; with a shot
clock running, its seconds are at the first row's end. The stick's left
and right aim (held at the picture's edge they turn the view), its up and
down pick the club and move down lists, and the button is FIRE. SELECT
goes from the view to the map, to the scorecard and back; RESET leaves the
room for the title. A name is typed on a keyboard on the screen: the stick
picks a key, the button types it. In the waiting room the host's button
starts the round and SELECT is the round's settings: up and down pick a
line, left and right change it (on the course's line they step through
the library). A stick held goes on by itself down a list. The swing gauge
stands at the picture's left while it is up, and the second row says its
power. While a new view is coming the picture is blank for a moment, the
words still there.

**On the Bally Astrocade** (the FujiNet cartridge;
`tnfs://apps.irata.online/fujinet-golf/astrocade/golf.bin`, your own build
`r2r/astrocade/golf.bin`): the picture is 160 pixels by 56 rows, four
colours left of a boundary and four others right of it, both sets changed
down the screen as the hole needs them, so a hole is in a few dozen
colours, shaded by distance. A row of words over it says the hole, its par
and length, the wind and the shot clock; the row under it the club and how
far it goes, the way to the pin and the lie in the lie's own colour (on
the green: the gauge's length, the way to the cup, the green's fall), or
whose shot it is in that seat's colour, or what the last shot did. The
handle's left and right aim (held at the picture's edge they turn the
view) and the knob on it aims finely; up and down pick the club and move
down lists; the trigger is FIRE. On the keypad 4 and 6 turn the view, 5 is
the hole from above (and back), `=` the scorecard, `C` back out of either
and then out of the room, and `MR` turns the sound off and on. A name is
picked on a wheel of letters: up and down turn it, the trigger takes a
letter, left rubs one out, `=` is done. In the waiting room the host's up
and down pick a line and left and right change it (on the course's line
they step through the library; the keypad's digits type a course's
number, `=` takes it); the trigger starts the round. The swing gauge
stands at the picture's left while it is up. While a new view is coming
the picture is blank for a moment, the words still there.

**On the Fairchild Channel F** (the FujiNet cartridge;
`tnfs://apps.irata.online/fujinet-golf/channelf/golf.bin`, your own build
`r2r/channelf/golf.bin`): the picture is 102 pixels by 46 rows, all the
console shows across, in blue, red and green over a pale sky and pale
green land, with two rows of 24 letters under it: the hole, its par, the
wind and the shot clock; then the club and how far it goes, the way to the
pin and the lie (or whose shot it is, or what the last shot did). The
right hand controller plays. Left and right aim, and held at the picture's
edge turn the view; twisting the knob aims finely; forward and back pick
the club. Push it down to swing: once to start, once for the power, once
at the line. Pull it up for the hole from above, and again to come back.
On the console START is the scorecard, and back; MODE goes back, and then
out of the room; TIME turns the sound off and on. (MAME calls MODE "HOLD"
and HOLD "MODE".) A name is picked on a wheel of letters: forward and back
turn it, a push takes a letter, a pull rubs one out, START is done. In the
waiting room forward and back go down the course and the host's settings,
left and right change them, and a push starts the round.

**On the Emerson Arcadia 2001** (the FujiNet cartridge;
`tnfs://apps.irata.online/fujinet-golf/arcadia/golf.bin`, your own build
`r2r/arcadia/golf.bin`): the picture is 48 blocks by 48 in green, cyan,
black and yellow, with two rows of words under it: the hole, its par, the
wind and the shot clock; then the club and how far it goes, the way to the
pin and the lie (or whose shot it is, or what the last shot did, on both
rows). The left hand controller plays. The disc's left and right aim, a
quarter of a block a tap; held they run, and at the picture's edge they
turn the view; up and down pick the club. FIRE (or 2) swings: once to
start, once for the power, once at the line. 1 and 3 turn the view, ENTER
is the hole from above, and back, 0 the scorecard, and back; CLEAR goes
back, and twice on the hole leaves the round. A name is picked on a wheel
of letters: up and down turn it, FIRE takes a letter, left rubs one out,
ENTER is done. In the waiting room up and down go through the course and
the host's settings, a line at a time, left and right change them, and
FIRE starts the round.

**On the Odyssey 2** (an image for the FujiNet cartridge;
`tnfs://apps.irata.online/fujinet-golf/o2/golf.bin`, your own build
`r2r/o2/golf.bin`; a Videopac at 50 Hz too): there is no such board yet, so
it plays in FujiNet Go Odyssey 2 and in MAME. It starts from CONFIG's file
list: the cartridge does not let a program the Lobby has sent start another.
The picture is the console's background grid, ten blocks across, whose
colours change on the way down the screen, with characters of its built-in
font over it; two rows of 16 letters are under it: the hole, its par, the
wind and the shot clock; then the club and how far it goes, and the way to
the pin. The stick aims (held at the picture's edge it turns the view), up and
down pick the club, the button swings: once to start, once for the power,
once at the line. On the keyboard `M` is the hole from above, and back, `S`
the scorecard, and back (the stick goes through its pages; the last says who you are
and who is watching); CLR goes back, and twice on the hole leaves the round; a
name is typed. In the waiting room up and down go through the course and the
host's settings, left and right change them, a course's number can be
typed, and the button starts the round.

**On the NES** (an image for the FujiNet cartridge;
`tnfs://apps.irata.online/fujinet-golf/nes/golf.nes`, your own build
`r2r/nes/golf.nes`): there is no such board yet, so it plays in FujiNet Go
NES and in MAME. The picture is 256 dots by 144 with a colour to each
dot, and six rows of words are under it. The pad's left and right aim (a
dot a tap; held they run, and at the picture's edge they turn the view), up
and down pick the club, A swings: once to start, once for the power, once
at the line. B is the hole from above, and back; B held with left or right
turns the view. SELECT is the scorecard, and back; START goes back, and
twice on the hole leaves the round. A name is picked on a wheel of letters:
up and down turn it, A takes a letter, left or B rubs one out, START is
done. In the waiting room up and down go through the course and the host's
settings, left and right change them, and A starts the round.

**On the Sega Master System** (an image for the FujiNet cartridge;
`tnfs://apps.irata.online/fujinet-golf/sms/golf.sms`, your own build
`r2r/sms/golf.sms`): there is no such board yet, so it plays in FujiNet Go
SMS and in MAME. The picture is 256 dots by 136 with a color to each dot, a
row of words over it and six under it. The pad's left and right aim (a dot
a tap; held they run, and at the picture's edge they turn the view), up and
down pick the club, button 1 swings: once to start, once for the power,
once at the line. Button 2 is the hole from above, and back; held with left
or right it turns the view. The console's Pause button is the scorecard,
and back; Pause with 2 held (or a Master System's Reset) goes back, and
twice on the hole leaves the round. A name is picked on a wheel of letters:
up and down turn it, 1 takes a letter, left or 2 rubs one out, Pause is
done. In the waiting room up and down go through the course and the host's
settings, left and right change them, and 1 starts the round. The title's
tune is on the YM2413 where there is one (a Japanese console, a Mark III's
FM unit).

**On the Atari 7800** (an image for the FujiNet cartridge;
`tnfs://apps.irata.online/fujinet-golf/atari7800/golf.a78`, your own build
`r2r/atari7800/golf.a78`): there is no such cartridge yet, so it plays in
FujiNet Go Atari 7800 and in MAME. The picture is 160 dots by 144 with a
color to each dot, its sky and ground shaded, a row of words over it and six
under it. The stick's left and right aim (a dot a tap; held they run, and at
the picture's edge they turn the view), up and down pick the club, button 1
swings: once to start, once for the power, once at the line. Button 2 is the
hole from above, and back; held with left or right it turns the view. PAUSE
is the scorecard, and back; RESET goes back, and twice on the hole leaves
the round. A name is picked on a wheel of letters: up and down turn it, 1
takes a letter, left or 2 rubs one out, PAUSE is done. In the waiting room
up and down go through the course and the host's settings, left and right
change them, and 1 starts the round. The tune and the sounds are the
cartridge's POKEY.

**On the RCA Studio II** (the FujiNet cartridge;
`tnfs://apps.irata.online/fujinet-golf/studio2/golf.st2`, your own build
`r2r/studio2/golf.st2`): the picture is 64 dots by 96 lines in black and
white: white sky, black trees, a weave each for the rough and the fairway,
the green white with a line around it. Either keypad plays. 4 and 6 aim (a
dot a press; held they run, and at the picture's edge they turn the view),
1 and 3 turn the view, 2 and 8 are the club before and the next, 5 is
FIRE, 7 the hole from above (and back), 9 the scorecard (and back), 0 back
out of either; twice on the hole it leaves the round. Four rows of words
under the picture say the hole, its par and length and the wind; the shot
or whose it is, and how far to the pin; the club, how far it goes and the
lie (on the green: the gauge's length and the green's fall); and what the
last shot did. In the waiting room 9 turns between the players and the
round's settings, where the host's 2 and 8 pick a line and 4 and 6 change
it; 5 starts the round. A name is picked a letter at a time: 2 and 8 turn
the letter, 5 takes it, 4 rubs one out, 9 is done. The machine has one
tone, so the sounds are rhythms.

**On the ZX Spectrum** (a 48K, 48K+, 128K, +2, +2A or +3 with the FujiNet
card; `tnfs://apps.irata.online/fujinet-golf/zxspectrum/golf.tap`, your own
build `r2r/zxspectrum/golf.tap`): one tape for all of them, started from
CONFIG's slot 1. The picture is 256 dots by 136, two colours to a cell of
eight by eight, with the hole, its par and the wind over it and six rows of
words under it. `Q` and `A` pick the club and move up and down lists, `O`
and `P` aim and change a setting; the cursor keys (CAPS SHIFT and `5` to
`8`) and a Kempston joystick do the same. SPACE or the joystick's button is
FIRE; `M` and `S` are as above, `Z` and `X` turn the view, ENTER is RETURN
and BREAK (CAPS SHIFT and SPACE) is ESC; at the title BREAK goes back to
CONFIG. A 128K's sound chip plays the sounds and the title's tune, a 48K's
loudspeaker does it without one.

**On the Ohio Scientific Challenger 1P** (the FujiNet card;
`tnfs://apps.irata.online/OSI/Golf.65d`, your own build
`r2r/osic1p/golf.65d`): one disk plays on the 24x24 screen and on the
Series II's 48x12, whichever CONFIG is set to, in colour and with sound
with a 630 board (CONFIG's colour setting), in black and white and silent
without one. The picture is made of the machine's own characters: 48
pixels by 38 on the 24x24 screen, 48 by 72 on the 48x12. `O` and `P` aim
(held at the picture's edge they turn the view), `Q` and `A` pick the club
and move in lists, and joystick 1 does both; SPACE or its button is FIRE.
`M` is the map and `S` the scorecard, and either again goes back; ESC
leaves, and from the title goes back to CONFIG. In the waiting room the
host's `Q` and `A` pick a line and `O` and `P` change it, `N` types a
course's number (RETURN takes it), and SPACE starts the round. Part of the
program is read from the disk when a round starts and ends: leave it
mounted.

**On the Tesla PMD 85** (every model, with FujiNet on its ROM module
connector; your own build is `r2r/pmd85/golf.rmm`, the module's image, and
`golf.ptp`, a tape): a machine of one colour at two brightnesses, or with
an RGBM or a ColorACE monitor; the game cannot tell which it has, so `C` at
the title, in the waiting room or on the hole goes round the three, and the
choice is kept. The picture is 288 dots by 192. The arrow keys aim and pick
the club, and move in lists; SPACE or SHIFT is FIRE, EOL is RETURN, `K0` is
ESC, `M` and `S` are as above, `,` and `.` turn the view. `S` at the title
picks the sound: the machine's own beeper, a MIF 85 if one is fitted (it is
found, and then it is what plays), or none; that is kept too.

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

The course viewer is at <https://apps.irata.online/golf/view.html>: every
published course, its scorecard, and each hole from above and in
perspective, as any of the machines draws it, from the tee or wherever you
click. The address keeps the view, to share it (`view.html#102/3` is course
102's third hole).

`golfd -web :9915 -data ./data` serves an editor of your own at
`http://host:9915/`. (the viewer is its `view.html`; the H89's
and the Challenger 1P's pictures need their character ROMs, which
`H19_FONT` and `OSI_CHARROM` name).
Draw ground (fairway, green, sand, water; everything else is rough) as
shapes, plant trees, place the tee and the pin, set par and the green's
fall. The preview is the server's own renderer: pick a machine and see the
hole as that machine will draw it; **Detach** puts it in a window of its
own, to resize or move to another screen; pinch or turn the wheel there to
zoom. **Test play** has a bot play every hole.
**Save** keeps the course on the server and gives you an edit link (the
page's address: there are no accounts; whoever has the link can change the
course). **Publish** checks the course (a pin on a green, a tee, a good
player can finish every hole) and gives it a number; publishing again
replaces it for new rounds and never changes a round being played.

On a phone or a tablet one finger does what the mouse does, and two move and
zoom the map; **Fit** shows the whole hole again. On a phone, Course, Hole and
Preview open over the map, and the preview has the full screen instead of a
window. The viewer's map and picture zoom the same way.

Drag the preview (or the viewer's picture) to move the camera: sideways
turns, down walks on, up walks back, and a double tap faces the pin.

The editor installs as an app, with its icon and a window of its own; the
viewer opens inside it. It still needs the server.

- Chrome, Edge, Brave: the Install button in the address bar, or the menu.
- Safari on a Mac (Sonoma or later): File, Add to Dock.
- iPhone and iPad: Share, Add to Home Screen.
- Android: the browser's menu, Install or Add to Home screen.
- Firefox on Windows: "Add tab to taskbar" in the address bar. Firefox on
  Linux has it switched off, and on a Mac not at all.

The app opens the last course again. A course begun in the browser may not
be in the app: **Open** there takes its edit link.

A game server elsewhere follows a library with `golfd -library
http://host:9915/`. `golfd -hide NUM` (with `-data`) takes a course off the
list, and it keeps its number; `server/delete-course.sh` (on the editor's
host) deletes courses, and their numbers go to the next ones published. The
format is in `server/internal/course/course.go`; the two courses
every server has are in `server/courses/` (drafts made by
`tools/mkcourse.py`).

## Building and running

    make server                  server/golfd, server/refview
    make test                    the server's tests
    make atari                   r2r/atari/golf.atr (cc65 in the defoogi container)
    make atari5200               r2r/atari5200/golf.a52 (the FujiNet 5200 cartridge, flat 32K)
    make apple2                  r2r/apple2/golf.po (hi-res, double hi-res and the IIgs's, one ProDOS disk)
    make adam                    r2r/adam/golf.ddp and golf.dsk (z88dk's zsdcc, in the defoogi container)
    make coleco                  r2r/coleco/golf.col (the FujiNet cartridge's image; z88dk's z80asm)
    make coco                    r2r/coco/golf.dsk (the CoCo 1/2's and the CoCo 3's programs and their
                                 launcher; CMOC, lwtools and toolshed's decb, on the host)
    make msdos                   r2r/msdos/golf.img (an IBM PC: three programs on one disk; Open Watcom in the defoogi container)
    make intv                    r2r/intv/golf.rom (the FujiNet cartridge's image; IntyBASIC 1.5, built
                                 from its source in ~/Workspace/IntyBASIC, and as1600, on the host)
    make h89-cpm h89-hdos        r2r/h89-cpm/golf.h8d and r2r/h89-hdos/golf.h8d (Heath CP/M 2.2.04's
                                 GOLF.COM and HDOS 2.0's GOLF.ABS, a 100K disk each; z88dk's zsdcc, in
                                 the defoogi container, and fujinet-lib from ~/Workspace/fujinet-lib)
    make h89-boot                r2r/h89-cpm/golf-boot.h8d: a CP/M disk that boots, the game on it
                                 (made in FujiNet Go H89 Desktop, from its CP/M disks)
    make atari2600               r2r/atari2600/golf.bin and golf-pal.bin (the FujiNet cartridge's 32K
                                 image for an NTSC console and for a PAL one; Macroassembler AS in
                                 ~/asl, on the host, and the FujiNet firmware's tree in ~/Workspace
                                 for the cartridge's mailbox header)
    make astrocade               r2r/astrocade/golf.bin (the FujiNet cartridge's banked image, 40K; zmac
                                 1.3, built from its source in ~/Workspace/zmac-1.3, on the host)
    make channelf                r2r/channelf/golf.bin (the FujiNet cartridge's banked image, 48K;
                                 Macroassembler AS in ~/asl, on the host)
    make studio2                 r2r/studio2/golf.st2 (the FujiNet cartridge's image, 30K; Macroassembler
                                 AS in ~/asl, on the host)
    make zxspectrum              r2r/zxspectrum/golf.tap (one tape for every Spectrum from the 48K up;
                                 z88dk's zsdcc, in the defoogi container, and fujinet-lib from
                                 ~/Workspace/fujinet-lib)
    make osic1p                  r2r/osic1p/golf.65d (a disk for the FujiNet card, both screens' programs
                                 on it; cc65, on the host)
    make arcadia                 r2r/arcadia/golf.bin (the FujiNet cartridge's banked image, 36K;
                                 Macroassembler AS in ~/asl, on the host)
    make o2                      r2r/o2/golf.bin (the FujiNet cartridge's banked image, 31K;
                                 Macroassembler AS in ~/asl, on the host)
    make nes                     r2r/nes/golf.nes (the FujiNet cartridge's image, MMC3, 256K; cc65, in
                                 the defoogi container, and fujinet-lib from ~/Workspace/fnlib-nes)
    make sms                     r2r/sms/golf.sms (the FujiNet cartridge's image, Sega's mapper, 128K;
                                 z88dk, in the defoogi container)
    make atari7800               r2r/atari7800/golf.a78 (the FujiNet cartridge's image, a 128K SuperGame
                                 with RAM and a POKEY; cc65, in the defoogi container, and fujinet-lib
                                 from ~/Workspace/fnlib-7800)
    make pmd85                   r2r/pmd85/golf.rmm (the PMD 85's ROM module image, for FujiNet), golf.ptp
                                 (a tape) and golf.bin (for 0000H); z88dk on the PATH, and
                                 fujinet-lib's release for it, which it fetches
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
  preview, save, test play, publish, reopen), then the viewer (list, search,
  a course, a hole, every machine's picture, a shared address), and both by
  finger at a phone's and a tablet's size. `make touch-test`: the fingers
  again, as Chromium delivers them, on five sizes of screen (Brave; `BROWSER=`
  names another).
- `make fixture && make atari TEST=1 && tools/atarisim/refcheck.py`: the
  Atari's picture memory against the server's reference, pixel for pixel
  (0 is the gate), and a drive's script played to its end.
  `A52=1` runs the 5200's TEST cartridge the same way.
- `make atari TEST=1 && make atari5200 TEST=1 && tools/atarisim/dlicheck.py`:
  where the Atari's and the 5200's display list interrupts land, cycle for
  cycle, on an 800, a PAL 800, an 800XL and a 5200 with Atari's own ROMs
  (`make -C tools/atarisim lib roms asim` first: asim on a libatari800 that
  counts ANTIC's cycles). No WSYNC store past its line's deadline, the inks
  in before the picture's first pixel, a row's left edge the colours of its
  right, and 600 frames of each screen the same picture.
- `tools/atarisim/rig.sh SCRIPT OUT`: the Atari client live against a
  private `golfd` and fujinet-pc, in a network namespace of their own.
  `tools/a52sim/rig.sh SCENARIO OUT` is the 5200's, in MAME. `GO=1` runs
  either on FujiNet Go's own core (`make -C tools/atarisim gorun gorun52`),
  and a script's `dli FILE` logs the interrupts' stores for `dlicheck.py
  -log`.
- `make fixture-apple2 && make apple2 TEST=1 && tools/a2sim/refcheck.py`: the
  Apple II's hi-res page (and the auxiliary memory's half, in double
  hi-res) against the page bytes the server's reference makes, byte for
  byte (0 is the gate), in MAME; `MACHINE=apple2p` runs it on a II+.
- `tools/a2rig/rig.sh SCRIPT OUT`: the Apple II client live (AppleWin's
  core with a FujiNet in it, from fujinet-go-apple2-desktop) against a
  private `golfd`. `MODE=hgr` or `dhgr` picks the program.
- A rig's `watch` script (the Arcadia's is `spectate`; not every rig has
  one) takes WATCH at the question, watches a round from before its start,
  sits down in the middle of it from the scorecard, plays a shot and
  watches again. The other scripts take PLAY, with one more FIRE.
- `tools/gsrig/finder.sh tools/gsrig/scripts/finder.txt OUT`: the disk in
  GS/OS's Finder, started by its icon, played and quit (the machine and the
  GS/OS disk are the fujinet-iigs repository's test rig).
- `tools/gsrig/rig.sh SCRIPT OUT`: the IIgs client live (GSplus's core with
  the same FujiNet in it) against a private `golfd`; `ROMVER=3` for a ROM 03.
  `server/cmd/gscheck` holds all of the screen's memory to the server's
  model: `-make` writes a script of random things to ask of a TEST=1 disk
  (`DISK=r2r/apple2-test/golf.po MAPFILE=build/apple2-test/golf-gs.map
  FAST=1 ROOM=`), then checks what came; `-live -lag 7` checks every frame
  of `scripts/round.txt` or `swing.txt`.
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
- `make fixture-coco && make coco TEST=1 && tools/cocosim/refcheck.py`: the
  CoCo 1/2's and the CoCo 3's screen memory against the bytes the server's
  reference makes (0 pixels is the gate), in MAME, and a drive's script
  played to where the reference leaves the ball. `MACHINE50=1` runs both
  programs at 50 Hz (on MAME's PAL CoCo 3: it has no PAL CoCo 1/2).
- `tools/cocosim/rig.sh SCRIPT OUT`: a CoCo live (MAME with HDB-DOS, a
  fujinet-pc over DriveWire) against a private `golfd`; `MACHINE=coco3`,
  `coco3p`, or `coco2b`. `tools/cocosim/scripts/` has a round, a hole by
  hand and on the machine's own keys, the link cut, the shot clock, the
  menus, a full room, a guest, a late player and a room refused;
  `server/cmd/golfbot` is the other player in those.
- `make fixture-msdos && make msdos TEST=1 && tools/dossim/refcheck.py`:
  the PC's screen memory (CGA's, the PCjr's sixteen colours', VGA's)
  against the bytes the server's reference makes, byte for byte (0 is the
  gate), in MAME: the picture alone, then with the pin, the golfer and the
  ball on it, the golfer through his poses, the swing gauge filled and
  emptied, and the aim mark; and a drive's script played to its end.
  `refcheck.py cga`, `jr` or `vga` runs one program's.
- `tools/dosrig/rig.sh SCRIPT OUT`: the PC client live in MAME against a
  private `golfd` and a fujinet-pc (FUJINET.SYS on the serial port).
  `VER=cga`, `jr` (a 128K PCjr at 9600) or `vga` picks the program and its
  machine; `scripts/round.txt` is a whole round, and the others the menus,
  the link cut, the shot clock, the joystick, a guest, a late player and a
  full room. `tools/dosrig/86box.sh` times a `STATS=1` build in 86Box (a
  4.77 MHz 8088's speed: MAME's is too fast to time anything).
- `make fixture-intv && make intv TEST=1 && tools/intvsim/refcheck.py`: the
  Intellivision's screen (the display words of the picture's rows, GRAM's
  cards, the eight MOBs' registers) against what the server's package says
  it holds, word for word (0 is the gate), in jzIntv, and a drive's script
  played to where the reference leaves the ball. `PAL=1` runs it on a PAL
  console, `RANDRAM=1` with the cartridge's RAM as another program left it.
- `tools/intvrig/rig.sh SCRIPT OUT`: the Intellivision live (the
  FujiNet-patched jzIntv, a fujinet-pc on BoIP) against a private `golfd`.
  The link goes through a tap (`server/cmd/intvtap`) that writes every
  scene the server sends as the screen it should make, and a scenario's
  `watch` holds the console's picture to it after every scene of a round.
  `tools/intvrig/scripts/` has a round, a hole by hand, the menus, the
  lists with the disc held, the link's faults (`VIA` and `EXTRA`: a proxy
  of `tools/rigs`), the shot clock, a full room, a guest, a late player
  and RESET. With `JZDISPLAY` the keys go through jzIntv's own window on a
  private X display, so the ROM reads the controllers' ports and the ECS's
  keyboard themselves and not the rigs' hook. `LOBBY=1` starts the client
  as a player does, from the FujiNet Lobby's ROM.
- `make fixture-h89 && make h89-cpm TEST=1 && tools/h89sim/refcheck.py`:
  the H19's screen (FujiNet Go H89 Desktop's core, headless) against the
  screens the server's package makes, dot for dot through the terminal's
  own character ROM, and the bytes the client sent the terminal for each
  scene against the server's count of them (0 dots and the same count is
  the gate): the picture alone, then with the pin, the golfer and the ball
  on it, as our shot with the aim mark, the swing gauge at seven levels
  and marks, and a drive's script played to where the reference leaves the
  ball. The same disk (`r2r/h89-cpm-test/golf.h8d`) is a test for a real
  H89: `T` at its first screen shows each of those pictures with the bytes
  the terminal was sent and the seconds it took, at the rate the line is
  at (it says which), then the gauge up and down. The bytes should be the
  rig's (831, 590, 92, 331; `tools/h89sim/scripts/tour.txt` takes the tour
  there); the seconds are that machine's.
- `tools/h89rig/rig.sh SCRIPT OUT`: the H89 live against a private `golfd`
  and the emulator's FujiNet. `OS=hdos` runs the HDOS disk (`FN0=1`: from
  the FujiNet's drive). `PACE=1 UART=1` run it on a copy of the emulator
  patched (`tools/h89rig/pace`) to hand the card's reply bytes over at the
  real ESP32's pace and to send the console's bytes at the line's rate
  with a terminal that takes `ESC r`: the stock emulator answers at once
  and sends at 9600 whatever the divisor. `tools/h89rig/scripts/` has a
  round, the menus on the terminal's keys, the link cut and its faults
  (`EXTRA`: a proxy of `tools/rigs`), and the pictures' paint times
  (`paint.txt`: the bytes and the sixtieths each took).
  `tools/h89rig/baud/run.sh` proves the change of rate on the H19's real
  firmware, in MAME.
- `tools/a26rig/rig.sh OUT TOKEN...`: the Atari 2600 live: the Stella core
  of FujiNet Go 2600 Desktop with its FujiNet in the same process
  (`tools/a26sim/vprobe`, which steps it a frame at a time and counts every
  frame's scanlines: 262, or 312 on a PAL console, is the gate), against a
  private `golfd`, in a network namespace of their own. `make
  atari2600-rig` builds the images it runs. The link goes through a tap
  (`server/cmd/vcstap`) that keeps every scene, state and script the
  server sends, and `tools/a26rig/check.sh OUT NAME...` holds a dump of
  the console (the cartridge's planes and the RAM) and its frames to them:
  the planes' rows byte for byte, the state kept, a played shot's ball,
  and the whole screen colour clock for colour clock against the server's
  own painter (0 is the gate). The probe plays a round by itself (`aN`),
  saving a picture every so often at rest, and with `FLIGHT=50,62` every
  frame the ball is on those rows; `HISTORY=n` prints the frames before
  one of the wrong length; `ANAME` keeps the TIA's sound registers, of
  which `tools/a26sim/tiawav.py` makes a WAV. `PAL=1` is a PAL console and
  its image; `VIA` and `EXTRA` put a proxy of `tools/rigs` or rig players
  (`golfbot`) in; `NETEM="delay 40ms 10ms loss 0.5%"` is a far server;
  `CONFIGBOOT=1` starts the console with no image, the client on the
  FujiNet's SD card to be booted from CONFIG.
- `make astrocade TEST=1 && tools/astrosim/refcheck.py`: the Astrocade's
  picture in MAME (`astrocde` with the FujiNet cartridge's slot): five
  scenes fed through the client's decoder, then with the golfer, the aim
  mark and the ball on them, with the gauge up, drawn again fuller and
  emptier, and down again; each time the screen's memory, the table of
  bands its interrupts go through and MAME's frame must be the server's
  own (`server/cmd/astrogen` writes the scenes and what each becomes at
  every build): 0 bytes and 0 pixels is the gate. `tools/astro/timing.sh`
  builds the client four more times, every interrupt of the play screen a
  scanline early and a scanline late, with a main loop that halts and one
  that does not, and holds each to the same: no write to a colour register
  may depend on where the beam is.
- `tools/astrorig/rig.sh SCENARIO OUT`: the Astrocade live: MAME, a
  FujiNet-PC (the RS232 build) and a private `golfd` in a network
  namespace of their own, driven by a scenario of
  `tools/astrosim/astrosim.py` (keys held, memory read by the listing's
  names, screens of words read back as text, pictures, a WAV of the
  sound). `BUILD=1` builds the image it runs; `NAME=` and `ROOM=` empty
  start at the title; `EXTRA` puts a proxy of `tools/rigs` in (the first
  frame lost, a byte garbled, the link cut); `FNPC=` another FujiNet-PC
  (one built from the firmware FujiNet Go Astrocade Desktop pins).
  `poke PLAUTO 2` in a scenario plays the shots and passes the cards.
- `tools/chf/gates.sh`: the Channel F's picture in MAME (`channelf` with
  the FujiNet cartridge's slot): every built-in hole's scene through the
  client's decoder, then a thousand screens of the golfer, the ball, the
  aim mark and the gauge at random, each held to the server's own model
  (`server/cmd/chfgen` writes them): 0 wrong is the gate, and no write to
  a video port sooner after a strobe than the console can take it, which
  `tools/chfsim/chfsim.py` counts in every run. Three builds: the usual
  wait, a PAL console's on a PAL console, and the BIOS's.
- `tools/chfrig/rig.sh SCENARIO OUT`: the Channel F live: MAME, a
  FujiNet-PC (the RS232 build) and a private `golfd` in namespaces of
  their own, driven by a scenario of `tools/chfsim/chfsim.py` (the
  controller and the console's buttons by their own names, memory by the
  listing's, pictures, a WAV with `CHFSIM_WAV`, a film with `CHFSIM_AVI`,
  and Lua run a frame at a time). `NAME=` and `ROOM=` empty start at the
  title; `EXTRA` puts a proxy of `tools/rigs` in; `CONFIG=1` boots the
  cartridge's CONFIG with the image on its SD card.
  `tools/chfrig/soak.sh OUT` plays a whole round there, records the screen
  as it goes, and `server/cmd/chfcheck` draws each from what the client
  had been told and holds it to that, words and all.
- `tools/arcsim/scenecheck.py IMAGE SCENES OUT`: the Arcadia's picture in
  MAME (`arcadia` with the FujiNet cartridge's slot): 162 scenes
  (`server/cmd/arcgen -scenes` writes them) through the client's decoder,
  each held to the server's own model: 0 cells different is the gate.
- `tools/arcrig/rig.sh SCENARIO OUT`: the Arcadia live: MAME, a
  FujiNet-PC (the RS232 build), a private `golfd` and a tap in namespaces
  of their own, driven by a scenario of `tools/arcsim/scenes` (the
  controller by its own names, memory by the listings'; a WAV with
  `ARCSIM_WAV`; a step `test 2` plays the shots). `ARCSIM_GO=1` runs it on
  FujiNet Go Arcadia Desktop's core instead (`tools/arcgo/build.sh`), and
  `ARCSIM_GO=pal` on a 50 Hz console there, which MAME has not.
  `tools/arcrig/gates.sh [NAME...]` runs them side by side: play, the
  link's faults, a late join, RESET, a full room, no server, CONFIG; a
  step `record` keeps every screen, and `server/cmd/arccheck` draws each
  from what the client had been told and holds it to that, words, sprites
  and all.
- `tools/o2rig/views.sh`: the Odyssey 2's picture in MAME (`odyssey2`, and
  `videopac` for 50 Hz, with the FujiNet cartridge's slot):
  `server/cmd/o2live` stands in for the server and sends the client all 162
  views, 200 made-up ones at the chip's limits and 27 shots; every picture
  is held to the server's own model, half dot for half dot, a flight frame
  by frame: 0 different is the gate.
- `tools/o2rig/rig.sh SCENARIO OUT`: the Odyssey 2 live: MAME, a FujiNet-PC
  (the RS232 build), a private `golfd` and a tap in namespaces of their own,
  driven by a scenario of `tools/o2sim/scenes`. `O2SIM_GO=1` runs it on
  FujiNet Go Odyssey 2 Desktop's core instead (`tools/o2go/build.sh`).
  `tools/o2rig/gates.sh [NAME...]` runs them side by side: whole rounds,
  eight players, a hole by hand, the names and settings, the link's faults,
  a late join, RESET, a full room, no server, the shot clock, CONFIG; the
  pictures recorded on the way are held to the model, words, sprites and
  all. `tools/o2/sndwav.py OUT` records the tune and every cue.
  `tools/o2rig/play.sh` opens it in the desktop's window to play by hand.
- `make nes TEST=1 && tools/nessim/scenecheck.py`: the NES's picture on
  FujiNet Go NES's core (`tools/nessim/build.sh` builds `nesrun`, which
  steps it a frame at a time): 358 scenes (`server/cmd/nesgen` writes them)
  through the client's decoder in pieces of any size, five sets of things
  put on each, with the words: 0 of the screen's 61,440 dots different from
  the server's own model, and nothing written to the picture chip while it
  draws, is the gate. `--region pal` and `dendy` are the other consoles;
  `tools/nessim/mamecheck.py` does the same in MAME.
- `tools/nessim/rig.sh SCENARIO OUT`: the NES live: that core, a
  FujiNet-PC (the RS232 build), a private `golfd` and a tap in a network
  namespace, driven by a scenario of `tools/nessim/scenes`.
  `tools/nessim/rounds.sh OUT` plays seven whole rounds side by side: NTSC,
  PAL, a Dendy, and through each bad link of `tools/rigs`; every filmed
  screen is held to the model by `server/cmd/nescheck`, words too.
  `tools/nessim/play.sh` opens it in the desktop's window to play by hand.
- `make sms TEST=1 && tools/smssim/scenecheck.py`: the Master System's
  picture on FujiNet Go SMS's core (`tools/smssim/build.sh` builds
  `smsrun`): 364 scenes (`server/cmd/smsgen` writes them) through the
  client's decoder in pieces of any size, five sets of things put on each,
  with the words: 0 of the screen's 49,152 dots different from the server's
  own model, and no byte to the video chip sooner than 26 cycles after the
  last while it draws, is the gate. `tools/smssim/changecheck.py` goes from
  each scene to the next and holds every frame between to the two of them;
  `--model smspal` is a PAL console; `tools/smssim/mamecheck.py` does the
  scenes in MAME.
- `tools/smssim/rig.sh SCENARIO OUT`: the Master System live, as the NES;
  `MACHINE=sms` with `tools/smssim/scenes/mame.lua` is MAME's.
  `tools/smssim/rounds.sh OUT` plays seven whole rounds side by side: NTSC,
  PAL, a Japanese console with its FM chip, and through each bad link; every
  filmed screen is held to the model by `server/cmd/smscheck`, words too.
  `tools/smssim/play.sh` opens it in the desktop's window to play by hand.
- `make atari7800 TEST=1 && tools/a78sim/scenecheck.py`: the 7800's picture
  in MAME: 364 scenes (`server/cmd/a78gen` writes them) through the client's
  decoder, five sets of things put on each, with the words: 0 of the
  screen's 65,280 dots different from the server's own model is the gate.
  `--machine a7800p` is a PAL console. Where more stands on a line than
  MARIA has time for, a color may change up to three lines late: those
  lines are counted, not hidden.
- `tools/a78sim/rig.sh SCENARIO OUT`: the 7800 live: MAME (or with
  `A78SIM_GO=1` FujiNet Go Atari 7800's own core), a FujiNet-PC (the RS232
  build), a private `golfd` and a tap in a network namespace, driven by a
  scenario of `tools/a78sim/scenes`. `CONFIG=1` starts from the cartridge's
  CONFIG. In MAME no byte may be written to a display list on show.
  `tools/a78sim/rounds.sh OUT` plays eight whole rounds side by side: NTSC
  and PAL in both, and through each bad link; every filmed screen is held to
  the model by `server/cmd/a78check`, words too. `tools/a78sim/play.sh`
  opens it in the desktop's window to play by hand.
- `bash tools/s2/fit.sh && tools/s2sim/refcheck.py build/studio2-fit`: the
  Studio II's picture in MAME (`studio2` with the FujiNet cartridge's
  device): eight scenes fed through the client's decoder with the aim
  mark, the gauge up, and down again, and a drive to where it ends: 0 dots
  different from the server's own (`server/cmd/s2gen` writes the scenes
  and what each becomes) and no display fetch cut short is the gate.
- `tools/s2rig/rig.sh SCENARIO OUT`: the Studio II live, as the
  Astrocade's rig, driven by a scenario of `tools/s2sim/s2sim.py`; its
  `auto` step plays a round with keys pressed as the gauge goes.
  `CONFIG=1` boots the client from the cartridge's CONFIG.
  `tools/s2sim/livecheck.py` holds the pictures a run saved to the
  server's; `tools/s2rig/gocore.sh` runs the client on FujiNet Go Studio
  II Desktop's core; `tools/s2/sndwav.py OUT` records every sound.
- `make fixture-zx && make zxspectrum TEST=1 && tools/zxgo/refcheck.sh`:
  the ZX Spectrum's picture on FujiNet Go Spectrum Desktop's core: 364
  scenes fed to the client's decoder in pieces of any size, seven sets of
  things put on each, and a drive to where it ends: 0 bytes of the screen
  different from the server's own (`server/cmd/zxgen` writes them) is the
  gate.
- `tools/zxgo/zxprobe.sh OUT STEPS`: the Spectrum live, as its player has
  it: the desktop's core and the FujiNet in it, booted through CONFIG,
  against a private `golfd` in a network of its own, driven by a script
  (`tools/zxgo/steps/`: a round, the waiting room, a late join, a full
  room, the shot clock, the title's tune recorded). `EXTRA` puts a proxy
  of `tools/rigs` in, `NETEM` an internet. `server/cmd/zxcheck` holds the
  dumps it saves to the model; `tools/zxgo/timing.py` reads a traced shot.
  `tools/zxgo/rounds.sh OUT` plays eleven whole rounds side by side: every
  model, and the 48K through each bad link of `tools/rigs`.
- `tools/osirig/refcheck.py OUT`: the Challenger 1P's picture on FujiNet
  Go OSI Desktop's core: the test disk booted on each screen, with the
  630's colour and without, four scenes each, then with the golfer in
  every pose, the aim mark, the gauge, and the gauge gone; each cell's
  character and colour held to the server's own (`server/internal/osi`):
  0 different is the gate.
- `tools/osirig/rig.sh STEPS OUT`: the Challenger 1P live: the same core
  and its FujiNet with a private `golfd` in a network namespace, booted
  through CONFIG and driven by `tools/osirig/scenarios/*.steps` (keys
  held, words waited for on the screen, memory by the map's names,
  pictures, a WAV). `PREFS` is the screen and the colour, `PROXY` a proxy
  of `tools/rigs`, `EXTRA` a rig player beside it. `tools/osirig/play.sh`
  opens it in the desktop's window to play by hand.
- `make pmd85 TEST=1 && python3 tools/pmd85/refcheck.py`: the PMD 85's
  picture on FujiNet Go PMD 85 Desktop's core: 249 scenes fed to the
  client's decoder in pieces of any size, in each of the three colour
  modes; with `--things`, what stands and moves on them, and whole shots to
  where the ball ends. 0 different from the server's own
  (`server/internal/pmd85`) is the gate.
- `python3 tools/pmd85/live.py`: the PMD 85 live: the same core and its
  FujiNet with a private `golfd`, in a network of its own, so several runs
  go side by side. `--auto` has the shots played, `--garble`, `--lose` and
  `--cut` spoil the line, `--every` takes pictures; keys, pictures and a WAV
  are the emulator's own options after a `--`.
- `server/refview -course FILE -sheet DIR`: every display family's picture
  of a few holes, for judging the look. `-as a2hgr -screen mono` and
  `-as a2dhgr -words` are the Apple II's screens; `-as coco2 -words` and
  `-as coco3 -words` (`-screen cmp`: a composite monitor) the Color
  Computer's; `-as cga`, `pcjr` and `vga` (with `-words -pose 0 -gauge 60`)
  the PC's; `-as intv -words` the Intellivision's (`-with` says what is on
  it: the golfer's pose, the gauge, a message); `-as vcs -words` (and
  `vcspal`) the Atari 2600's, as its television shows it; `-as astro -words`
  the Astrocade's (`-with` as the Intellivision's); `-as chf -words` the
  Channel F's and `-as zx -words` the ZX Spectrum's (likewise); `-as osi24
  -words` and `-as osi48 -words` the Challenger 1P's; `-as arcadia -words`
  the Arcadia's, `-as o2 -words` the Odyssey 2's, `-as nes -words` the NES's,
  `-as sms -words` the Master System's and `-as atari7800 -words` the Atari
  7800's (`-with` likewise); `-as pmd85`, `pmd85rgbm` and `pmd85ace` the PMD
  85's; `-as h19 -words` the H19's,
  through its character ROM, and `-as h19 -cost` the bytes and the seconds
  each of the course's views takes at 9600 and 19200 baud, on a screen
  just wiped and over the view before.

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
| `src/apple2gs/` | the Apple IIgs: its picture, screens, clock and sound, the drawing in 65816 in bank 1; the rest is `src/apple2`'s |
| `server/internal/web/static/icon.svg` | the course editor's icon (`make editor-icons` makes the PNGs) |
| `gfx/finder-icon.txt` | the disk's icon in the IIgs's Finder (`tools/apple2gs/mkicon.py` makes the file) |
| `server/internal/apple2gs` | the IIgs's palettes, grain, letters and what moves: the client's tables are written from it (`cmd/gsgen`) |
| `src/tms9918/`, `src/sn76489/` | the TMS9918A's picture, words, sprites and gauge, and the SN76489A's sounds, in Z80 assembler: the Adam's and the ColecoVision's (an MSX's, one day) |
| `src/adam/` | the Coleco Adam: the shared C on EOS, AdamNet and the keyboard |
| `src/coleco/` | the stock ColecoVision: the whole client in assembler, for 1K of RAM |
| `src/coco/`, `src/coco2/`, `src/coco3/` | the Color Computer: the shared C under CMOC, the launcher and loader, the words, the layers; each machine's display, 6809 scene decoder and sound |
| `server/internal/coco` | the Color Computer's fills, palettes, letters, gauge and golfer: the clients' tables are written from it (`cmd/cocogen`) |
| `src/msdos/` | the IBM PC: three programs from one tree (`cga`, `jr`, `vga`: each screen's runs, pixels and letters), layers kept and put back for what moves |
| `server/internal/ibmpc` | the PC's fills, shading, golfer, gauge and screens: the clients' tables are written from it (`cmd/pcgen`) |
| `src/intv/` | the Intellivision: the client again in IntyBASIC (there is no C for the CP1610), with the scene decoder, GRAM's loads, the link, input, sound and the words in assembler |
| `server/internal/intv` | the Intellivision's colours, cards, MOBs, gauge, golfer and words: the client's tables are written from it (`cmd/intvgen`), and the rigs' expected screens |
| `src/h89/` | the Heathkit H89: the shared C under zsdcc for CP/M and for HDOS; the H19 as two screens (wanted, shown) and an assembler sender that puts only the difference on the line; the console's 8250 on interrupts; the picture's characters, the things on it and the gauge |
| `server/internal/h19` | the H19's characters for each class, its screens, the terminal's sender (the count of bytes the client must match) and its character ROM's pictures: the client's tables are written from it (`cmd/h19gen`) |
| `src/atari2600/` | the Atari 2600: fifteen 2K banks of 6502 assembler for the FujiNet cartridge: the picture's kernel (written by `tools/a26/mkkern.py`, every store's cycle checked), the frame, the link, the two decoders, the shot's player, the hole's logic, the rows of words, the screens of words, the keyboard, the scorecard |
| `server/internal/vcs` | the 2600's colours, rows, things, gauge, golfer and words, and a painter that knows when in a row the kernel writes each: the client's tables are written from it (`cmd/vcsgen`), and the rigs' expected screens (`cmd/vcstap`, `cmd/vcscheck`) |
| `src/astrocade/` | the Bally Astrocade: Z80 assembler (zmac) for the FujiNet cartridge, a banked image of 4K pages: the raster's interrupts and the mailbox in the half that never moves; the link with the picture's decoder; what is drawn on the picture and the gauge; a hole; the screens of words; the catalog; the sound |
| `server/internal/astro` | the Astrocade's colours and ramps, its screen as its registers show it line by line, the bands' table, the gauge, the words: the client's tables, its test scenes and what each becomes are written from it (`cmd/astrogen`) |
| `src/channelf/` | the Fairchild Channel F: F8 assembler (Macroassembler AS) for the FujiNet cartridge, a banked image: the link, the picture's decoder and the letters in the half that never moves; the start and the lists, the hole and what moves on it, the room and the scorecard in pages of 8K; every variable and a copy of the screen in the cartridge's RAM |
| `server/internal/chf` | the Channel F's palettes, fills, golfer, gauge, title and words, and its whole video memory: the client's tables are written from it, and the scenes and screens the rigs hold it to (`cmd/chfgen`, `cmd/chfcheck`) |
| `src/arcadia/` | the Emerson Arcadia 2001: 2650 assembler (Macroassembler AS) for the FujiNet cartridge, a banked image of 2K pages: the frame, input and the words' letters in the half that never moves; the link, the picture's decoder, what stands on it, the gauge, the shot's player, the hole, the room, the scorecard and the sounds a page each |
| `server/internal/arcadia` | the Arcadia's cells, sprites, gauge and words, the screen byte for byte: the client's tables and test scenes are written from it (`cmd/arcgen`), and the screens the rigs hold it to (`cmd/arccheck`) |
| `src/o2/` | the Odyssey 2 and the Videopac: 8048 assembler (Macroassembler AS) for the FujiNet cartridge, a banked image of 2K pages: the frame's interrupts and the tables they read in the half that never moves; the link, the picture's decoder, the hole, the shot's player, the words, the room, the scorecard and the sound in pages |
| `server/internal/o2` | the 8244's colours and font shapes, the gauge, sprites and words, and the whole screen half dot for half dot: the client's tables are written from it (`cmd/o2gen`), and the screens the rigs hold it to (`cmd/o2live`) |
| `src/nes/` | the NES with the FujiNet cartridge: the shared C under cc65, in the fixed banks and four overlays; in 6502 assembler the frame's interrupts and the picture chip's queue, the scene's decoder, the sprites and the sound |
| `server/internal/nes` | the NES's colours, sprites, gauge, golfer and words, dot for dot: the client's tables, its test scenes and what each becomes are written from it (`cmd/nesgen`), and the screens the rigs hold it to (`cmd/nescheck`) |
| `src/sms/` | the Master System with the FujiNet cartridge: the shared C under z88dk; in Z80 assembler the frame's interrupt, the scene's decoder with its store of tiles, the sprites, the words and the title's tune |
| `server/internal/sms` | the Master System's colors, sprites, gauge, golfer and words, dot for dot: the client's tables, its test scenes and what each becomes are written from it (`cmd/smsgen`), and the screens the rigs hold it to (`cmd/smscheck`) |
| `src/atari7800/` | the Atari 7800 with the FujiNet cartridge: the shared C under cc65, in the fixed banks and overlays of a SuperGame image; in 6502 assembler the display lists and their interrupts, the scene's decoder, the objects and the words; the Atari 800's sound on the cartridge's POKEY |
| `server/internal/a78` | the Atari 7800's colors, shades, objects, gauge, golfer and words, dot for dot: the client's tables and its test scenes are written from it (`cmd/a78gen`), and the screens the rigs hold it to (`cmd/a78check`) |
| `src/studio2/` | the RCA Studio II: 1802 assembler for the FujiNet cartridge: the runtime (`rt/`); the link; the picture's decoder and the sprites; the shot's player; a hole; the screens of words; the sound |
| `server/internal/studio2` | the Studio II's patterns, its things and screens dot for dot: the client's images, its test scenes and what each becomes are written from it (`cmd/s2gen`) |
| `src/zxspectrum/` | the ZX Spectrum with the FujiNet card: the shared C under zsdcc; in Z80 assembler the scene's decoder, the maker of a cell with all that is on it, the words, the keys, the frame interrupt and the sounds (the AY's and the beeper's) |
| `server/internal/zx` | the Spectrum's colours, cells, things, gauge, golfer and words, byte for byte: the client's tables, its test scenes and what each becomes are written from it (`cmd/zxgen`, `cmd/zxcheck`) |
| `src/pmd85/` | the Tesla PMD 85: 8080 assembler (z88dk's) with a few calls of fujinet-lib: the scene's decoder, layers kept and put back for what moves, the shot's player, the link over DriveWire, the screens, the beeper's and the MIF 85's sounds |
| `server/internal/pmd85` | the PMD 85's hues and dots for each colour mode, things, gauge, golfer and words, byte for byte: the client's tables, its test scenes and what each becomes are written from it (`cmd/pmd85gen`) |
| `src/osic1p/` | the Ohio Scientific Challenger 1P: the shared C under cc65, a resident part and two overlays read from the disk (before a round, the round); the picture's decoder, the keyboard, the tone and the overlay loader in 6502 assembler |
| `server/internal/osi` | the C1P's characters for each class, its two screens, the things on them, the gauge: the client's tables are written from it (`cmd/osigen`), and the screens the rig holds it to |
| `docs/PROTOCOL.md`, `docs/PORTING.md` | the wire format; how a new machine is added |
