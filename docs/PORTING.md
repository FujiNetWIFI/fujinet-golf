# Porting FujiNet Golf

A port is a decoder and a few sprites, not a renderer. The server draws the
hole for the screen the client describes, simulates the ball, and sends the
flight in the client's pixels and frames. What a client owns:

1. **A link**: a byte stream to the server (`src/platform-specific/nstrans.h`).
2. **A picture decoder** for its display family (`view.h`): bytes in, pixels
   (or cards) out, as they arrive.
3. **A fill for each class**: sky, rough, fairway, green, sand, water, leaf,
   dark, trunk, cup. A colour where there are colours, a dither pattern
   where there is one bit, two classes sharing a fill where there are too
   few of either.
4. **What moves**: the ball and its shadow, the pin, the aim mark, the
   golfer if there is room for one, and the swing gauge.
5. **Text screens** (`scr.h`): the title, the name, the rooms, the waiting
   room, the scorecard.
6. **Sound** (`sound.h`) and **input** (`input.h`). A machine with no
   keyboard gives its buttons the keys' jobs (the 5200: `*` is ESC, `#`
   the scorecard, the lower button the map) and its names for them in
   `input.h`'s `TXT_` lines, which the help on every screen is made of.

`src/` (main.c, net.c, cat.c, menus.c, room.c, play.c) is shared by every
port in C; a console too small for it writes its own in assembly against
`src/proto.h` and docs/PROTOCOL.md.

## Choosing the display family

HELLO says how big the picture is, how wide a pixel is, and which family the
display belongs to. Pick the one the hardware is, and let the server do the
fitting: it already merges classes that cannot be told apart, keeps the
classes a golfer plays by (green, sand, water) over the scenery, and, for
cards, reuses and merges patterns to the budget.

- **`FAM_FREE`**: any bitmap where every pixel can be any of the client's
  fills. One-bit screens are this: every class a 4x4 pattern. So are
  four-colour screens with fixed palettes: a class can be a dither of two.
- **`FAM_LINE`**: a few inks a row, changed down the screen. ANTIC with
  display list interrupts (four inks; the server's bands are the
  interrupts), the 2600's playfield (two inks, any row).
- **`FAM_CELL`**: two inks in each character cell.
- **`FAM_CARD`**: no bitmap at all. The picture is a grid of cells, each one
  class or one of a small number of definable two-colour patterns. HELLO
  gives the budget, and which classes the hardware lets be a card's
  foreground. The horizon is put on a cell boundary so it costs no cards.

`server/refview -course server/courses/sio-springs.json -hole 2 -as NAME`
draws what a client of a preset would show (`server/internal/project/caps.go`
has the presets; `server/internal/look/look.go` their stand-in fills). Add
the new machine's shape there first, and look at the sheet before writing a
line of client code: if the picture does not read at that size and with
those inks, that is the thing to settle.

`CAP_PLAIN` asks for no ornament (no far treeline, no shade on crowns): for
small pictures and tight budgets.

## The order of work

1. The preset and its fills in refview; the look agreed.
2. The decoder, tested offline: `refview -fixture` writes scenes as C arrays
   and what each should decode to; a TEST build feeds them to the decoder
   the way the link would (`src/test.c`), and a rig compares the machine's
   picture memory with the reference. **Zero pixels different** is the gate
   (`tools/atarisim/refcheck.py` is the Atari's).
3. The script player: the fixture's drive played to its end, the ball where
   the reference player (`server/internal/view`) puts it.
4. The link, the text screens, the waiting room, a whole round live against
   a private server.
5. Sound, PAL, the edges (the link dropping, the clock running out, joining
   late, a full room).

## What each machine is likely to be

These are starting points, not promises: each port begins with step 1.

| machine | family | notes |
|---|---|---|
| Atari 400/800/XL/XE | line, 4 inks | done: `src/atari` |
| Atari 5200 | line, 4 inks | done: `src/atari` with `src/atari5200`; a flat 32K cartridge, nearly full |
| Atari 7800 | free | MARIA 160A; a palette a zone |
| Atari 2600 | line, 2 inks | the 40-pixel playfield; text on the 36-column kernel |
| Apple II | palette 7x1; free | done: `src/apple2`. Hi-res (any Apple II with 64K) and double hi-res (128K) |
| Coleco Adam | cell 8x1 | done: `src/adam` (the shared C) on `src/tms9918`, `src/sn76489` |
| ColecoVision | cell 8x1 | done: `src/coleco`, all assembler, for the stock console's 1K; the same drivers |
| MSX | cell 8x1 | the Adam's client on another machine layer: `src/tms9918` and the C as they are |
| ZX Spectrum | cell 8x8 | (or 8x2 with a multicolour engine) |
| Intellivision | card 8x8 | 20x12 cards, 64 definable shared with sprites |
| NES, Master System | tiles | a tile budget and palettes a block: a family yet to be added |
| Astrocade | free | 160 wide; 4K of RAM holds a short picture |
| Channel F | free | 102x58, a palette a row |
| Arcadia 2001 | free or card | block graphics |
| Odyssey 2 | card | characters only: the hardest |
| RCA Studio II | free | 64x32, one bit |
| CoCo 1/2, CoCo 3 | free | PMODE 4 (artifact colour), GIME 16 colours |
| IBM PC | free | CGA 4 colours by dither; VGA |
| Heathkit H89 | free | the H19's block characters, one bit |
| OSI Challenger 1P | free | character-ROM blocks, one bit |
| TRS-80 Model I | free | 128x48 blocks, one bit |
| BBC Micro | free | mode 1 or 4 |

- **`FAM_PAL`**: a bitmap whose cells each show the classes of one palette
  half only. Apple II hi-res: a byte is seven dots and a palette bit, so
  blue and orange cannot share a byte with green and violet. HELLO names
  each half's classes; black and white are in both. Where a cell held both
  halves the server leaves an outline of the darkest class both can show.

## The Atari, as the worked example

- **Picture**: ANTIC mode E, 160x136, one run of memory (`golf.cfg`). The
  decoder is `src/atari/view.s` (runs and row repeats into two bits a pixel)
  under `view.c`, which reads the stream's states and builds the display
  list: a display list interrupt on the line before each band loads the
  band's four inks (`dsp.s`). A band's inks stay black until the picture's
  rows reach it, so the hole draws itself top to bottom.
- **The band interrupt is one register and a WSYNC.** Anything more before
  the WSYNC and the store comes after the line's end is already past: the
  CPU then sleeps through the next line as well, the serial port's IRQ
  waits, and netstream's bytes are overrun wherever a picture has many
  bands (the map lost a frame in two that way; it showed as endless
  resyncs, never as a link error). The 5200's NMI is five cycles slower
  still, so its budget is smaller. And no CLI in it: it may have
  interrupted the serial IRQ's handler before the byte was acknowledged, and
  the byte is then taken twice.
- **Interrupts on lines in a row run into each other**: the 800 asks for
  bands no nearer than three rows apart (the serial IRQ gets its turn
  between them), the 5200 two; the words under the picture get their
  colours from an interrupt on a blank line after it.
- **Players and missiles**: players 0 and 1 side by side are the golfer,
  player 2 the swing gauge (its three zones' colours ride the bands'
  interrupts, written before the WSYNC: the gauge is at the left edge, which
  the beam has passed), player 3 the pin; the missiles are the ball's
  shadow, the aim mark and the ball, each in its player's colour.
- **The link**: FujiNet netstream at 19200 baud. It clocks the serial port
  with POKEY's voices 3 and 4, so sound has voices 1 and 2. The client
  counts every byte it takes (`CAP_EXACT`).
- **The clock**: sixtieths from RTCLOK on NTSC and PAL alike; the gauge goes
  by it, the script by display frames (HELLO says 50 or 60).

## The Apple II: a machine with no sprites and two screens

`src/apple2` is two programs from one source (`-DDHGR`): GOLFD draws in
double hi-res, GOLFH in hi-res, and `GOLF.SYSTEM` (tools/a2loader) loads
the one for the machine.

- **The fills are the server's.** `server/internal/apple2` has each class's
  fill for both screens, builds the page bytes a scene becomes, and paints
  them as a composite, an RGB or a one-colour screen (`refview -as a2hgr`,
  `a2mono`, `a2dhgr`). `cmd/a2gen` writes the client's tables from the same
  package, so the reference pictures and the machine's memory are the same
  bytes, and the gate (`tools/a2sim/refcheck.py`) compares bytes.
- **Hi-res is 280 dots wide**, not 140 pixels: a fill is a pattern of dots
  (green is every odd dot, the green's surface green and white checked), so
  edges fall on any dot and a screen of one colour shows a dither. The
  colour fills read badly on such a screen (sky and fairway are the same
  stripes): there is a second table for it, and its HELLO has no halves.
- **A fill changes down the rows**, so a repeated row is not a copy of the
  bytes above: the row's bytes of the stream are kept and run again. A row
  is finished when the row counter moves, not when the byte counter is 0 (a
  row that begins with less than a byte of dots had that too: the first
  live round stopped three rows short of a picture).
- **No row of a fill may be empty**: a far strip of water one row high
  landed on a pattern's thin row and vanished.
- **What moves is layers**, bottom to top the pole, the flag, the golfer,
  the aim mark, the shadow, the ball, the gauge: each keeps the bytes under
  it. The game only says where things are; once a pass the layers from the
  lowest one that changed come off, top first, and go back on. The golfer's
  new pose is made from the bytes kept under him and written whole, so he
  never blinks. In hi-res everything that moves is white edged with black,
  or black: any byte shows those, whatever its palette bit.
- **Double hi-res's auxiliary half** is reached with 80STORE on and PAGE2:
  code anywhere else runs on (RAMRD would take the program's own memory
  away). The hi-res switch stays on under the text screens, or PAGE2 picks
  nothing.
- **The words** are mixed mode's four text rows in hi-res, which the text
  screens use too: they are kept and put back. Double hi-res draws them in
  the page with the client's letters, doubled, only where they changed. The
  machine's text has no arrows: the wind's are `^ V < >`.
- **The clock** is polled, never an interrupt: a Mockingboard's timer, the
  //e's and the IIgs's vertical blank (50 a second is found by counting a
  frame), the //c's latched one. A II+ has none: its passes are padded to a
  jiffy, and while the gauge is up nothing of uneven length is done (no
  link, no paddles).
- **A II+ with nothing in its game socket reads its buttons as down**: a
  button that is down at start-up is not a button.
- **The rigs**: tools/a2sim (MAME, offline: a TEST build's scenes; the
  auxiliary half is dumped through PAGE2) and tools/a2rig (AppleWin's core
  with a FujiNet in it, live against a private server). AppleWin answers a
  SmartPort call in no time at all: the real card's cost is not in any
  measurement made there.

## The TMS9918A machines: one bitmap, two colours a cell, and 1K

The Coleco Adam and the ColecoVision share the screen and the chip code
(`src/tms9918`, `src/sn76489`: Z80 assembler with register interfaces).
The Adam's client is the shared C (`src/adam`, zsdcc); the ColecoVision's
is assembler throughout (`src/coleco`), because a stock console has 1K.

- **Graphics II is `FAM_CELL` 8 by 1**: in each eight pixels of a row, two
  colours. The first class met is the cell's paper, the other its ink. The
  name table counts 0-255 three times and is never written again; a cell's
  eight rows lie together in the pattern table, so a picture row is 32
  bytes eight apart, patterns then colours. The picture is 256 by 136 with
  a row of words over it and six under: at 32 columns each thing gets a row
  of its own.
- **The VDP gives the CPU one access every 8 microseconds while it draws**
  (29 T-states; no limit in the blank). Emulators do not model it, so a
  loop that is too fast works there and corrupts on a console. Every loop
  here is 37 T-states or more a byte, and the rigs count violations
  (`tmsrun`'s guard: 0 is the gate, offline and through whole live rounds).
- **The frame interrupt is the NMI and cannot be held off.** The VDP has
  one address register: an interrupt that touched it inside a run of writes
  would send the rest somewhere else. So a lock: the NMI that finds it set
  only notes that a frame went by, and the unlock runs the frame's work.
  The NMI's own work is the clock and the sound; sprites are written by the
  main program, once a frame.
- **There is one bitmap.** A screen of words (the scorecard asked for in
  the middle of a hole) goes over the picture. The Adam keeps the scene's
  bytes (2K) and draws them again; the ColecoVision cannot, and asks the
  server (RESYNC: the state, the scene and any script come again, whole).
  While words show, an arriving scene is read (its header, how far it has
  come) and not drawn.
- **Sprites**: the ball and its shadow, the aim mark, the pin (its flag
  and the top of its pole are drawn for each scene, the rest is a column of
  one image) and the golfer, two 16 by 16 sprites, the top one in his
  seat's colour. Four show on a line: the table's order says who gives way.
  The swing gauge is not a sprite: it is drawn into the second column of
  cells, which are kept in spare VRAM and put back.
- **The ColecoVision's 1K** (764 bytes of variables, a stack that went 46
  deep in a round): the STATE lives in the VDP's spare RAM and is patched
  there; its first 73 bytes (all but the seats and the card) are copied to
  RAM at each commit, and a screen reads a seat or a row of the card out
  of the VRAM when it draws it. A script's segment is in the VRAM too; an
  op's bytes are fetched as it is met. The CATALOG is in the ROM
  (`golfd -catalog`, tools/coleco/mkcat.py), held to the server's by the
  length and sum the STATE carries. The link's bytes are decoded straight
  out of the cartridge's reply window, a frame at a time; decoding stops at
  a commit so the screen can change before the scene that follows is drawn.
- **A row of words is 256 bytes of VRAM.** The ColecoVision keeps a sum of
  each row under the picture as drawn and skips a row that has not changed:
  a STATE comes every time anyone's aim moves.
- **The cartridge's link** is one mailbox transaction a frame: a WRITE if a
  frame of ours is due, else a READ of exactly what a STATUS said is
  waiting, else a STATUS. Nothing waits for an answer in a loop but the
  appkeys and the socket's open and close. A real cartridge answers in real
  time: `CARTLAG=N` on the rig holds its answers N frames.
- **Controllers** are read from their port with no BIOS: the stick is the
  port's resting state, the keypad is read 76 T-states after its strobe and
  the port turned back (a real console's lines take microseconds to follow
  the strobe; emulators switch at once).
- **The clock** is the NMI: sixtieths (a 50 Hz machine counts every fifth
  frame twice; the rate is found by counting a loop over one frame), and
  display frames for the scripts.
- **Sound**: the Atari's cues, converted (tools/tms/mksnd.py): a POKEY tone
  is an SN76489A tone, its noise and its buzz are the noise channel white
  or periodic, clocked by tone 3.
- **The Adam**: EOS boots the program from the FujiNet's tape or disk.
  Booted from CONFIG the VDP's interrupt line can be stuck low (EOS's boot
  left the status unread): the status is read once at start-up. AdamNet
  reads are whole packets. `src/adam/nstrans.c` drives the FujiNet's DCB
  itself, so the frame clock never stops for the network.
- **The rigs**: tools/tmssim (`tmsrun`: adamcore, the core of the FujiNet Go
  Adam and Coleco desktops, with the guard; offline TEST builds, the Adam
  live over AdamNet, the ColecoVision live with the cartridge's own
  firmware code compiled in), tools/adamrig, tools/cvrig (and MAME for a
  second opinion and a 50 Hz console).
