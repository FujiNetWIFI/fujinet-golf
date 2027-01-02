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
  A machine whose cards can only be some classes on some others (a
  terminal's block characters: white on black) names the backgrounds too,
  and every other cell is one class.

`server/refview -course server/courses/sio-springs.json -hole 2 -as NAME`
draws what a client of a preset would show (`server/internal/project/caps.go`
has the presets; `server/internal/look/look.go` their stand-in fills). Add
the new machine's shape there first, and look at the sheet before writing a
line of client code: if the picture does not read at that size and with
those inks, that is the thing to settle.

`CAP_PLAIN` asks for no ornament (no far treeline, no shade on crowns): for
small pictures and tight budgets. `CAP_EDGE` asks for a dark line around
the green, the sand and the water: for a small picture in one bit.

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

## Playing, watching, and the commentary

Every client does these, in the machine's own words (`src/menus.c`
`ask_play`, `src/room.c`, `src/play.c` are the shared C's):

- **Going into a room** it asks `PLAY` or `WATCH`; PLAY is first and FIRE
  takes it. WATCH is HELLO's flag 1. ESC goes back. A link that drops comes
  back as it was (playing or watching) without asking again.
- **In the waiting room** a line says `YOU: PLAYING` or `YOU: WATCHING` and
  how to change it: the bar on it and left or right, and `W` on a keyboard.
  The host's bar goes down to it after the settings; everybody else's is
  always on it. Changing sends `ACT_LEAVE` or `ACT_SIT` and shows what the
  next STATE says: the seat (`O_YOU`) is the truth, not what was asked for.
- **In a round** the same is on the scorecard (up and down, or `W`).
- **Short taps** change it, on a screen that is drawn again while pictures
  come in: read the stick or the keys inside that work too, or latch them
  in an interrupt. The shared C has `tap()` for it (`TAPS`, `game.h`).
- **A spectator** (seat 0xFF) is nobody's host and has no shot: with nobody
  seated the host is 0xFF too, so test the seat first.
- **The words** (`W`): HELLO's byte 35 is the letters in your row (16 to
  48). Row 0, the commentary, goes where the last shot's result was, when
  your own aiming help and power do not need the row; with no words the
  result is shown as before. It is also on the scorecard where there is
  room. Row 1, who is watching, is in the waiting room. Both are forgotten
  at a HELLO, and a resync sends them again.

## What each machine is likely to be

These are starting points, not promises: each port begins with step 1.

| machine | family | notes |
|---|---|---|
| Atari 400/800/XL/XE | line, 4 inks | done: `src/atari` |
| Atari 5200 | line, 4 inks | done: `src/atari` with `src/atari5200`; a flat 32K cartridge, nearly full |
| Atari 7800 | free | done: `src/atari7800` (the shared C). MARIA's 160B, 160 by 144, a color a pixel, shaded by interrupts, as `FAM_FREE`; objects of the same mode for what moves, 320A words. No cartridge yet: emulation only |
| Atari 2600 | line, 2 inks | done: `src/atari2600`, all assembler, for the FujiNet cartridge. The 40-pixel playfield, eighty rows; its words on the cartridge's 36-column kernel |
| Apple II | palette 7x1; free | done: `src/apple2`. Hi-res (any Apple II with 64K) and double hi-res (128K) |
| Apple IIgs | free | done: `src/apple2gs` with `src/apple2`, on the Apple II's disk. Super Hi-Res, 320 by 168 with a palette a line |
| Coleco Adam | cell 8x1 | done: `src/adam` (the shared C) on `src/tms9918`, `src/sn76489` |
| ColecoVision | cell 8x1 | done: `src/coleco`, all assembler, for the stock console's 1K; the same drivers |
| MSX | cell 8x1 | the Adam's client on another machine layer: `src/tms9918` and the C as they are |
| ZX Spectrum | cell 8x8 | done: `src/zxspectrum` (the shared C). 256 by 136, two colours a cell, for every model from the 48K up on one tape; what moves is composed with the picture, a cell at a time |
| Tesla PMD 85 | cell 6x2 | done: `src/pmd85`, all assembler (8080). 288 by 192, one hue and black a cell, in one colour at two brightnesses, in RGBM's four and in a ColorACE's; no sprites and no interrupt |
| Intellivision | card 8x8 | done: `src/intv`, IntyBASIC and assembler. Twenty cards by ten of picture from forty of GRAM's 64; eight MOBs for what moves |
| NES | tile 16x16, 4 palettes | done: `src/nes` (the shared C). 256 by 144, a colour a pixel, each block of 16 by 16 one of four palettes; sprites for what moves. No cartridge board yet: emulation only |
| Master System | tiles, 448 | done: `src/sms` (the shared C). 256 by 136, a color a pixel, as `FAM_FREE`; the picture is made of the tiles it needs, each once; sprites for what moves. No cartridge board yet: emulation only |
| Astrocade | split, 4 inks a side | done: `src/astrocade`, all assembler. 160 by 56 of the screen's 4K, which is all the RAM there is; the colour boundary and eight registers written by line interrupts; no sprites |
| Channel F | free | done: `src/channelf`, all assembler. 102 by 46 and two rows of words; three colours and a row's pale one, sky over the horizon and land under it; no sprites, a pixel written at a time |
| Arcadia 2001 | free | done: `src/arcadia`, all assembler. 48 by 48 blocks, two inks on two grounds, and two rows of words; four sprites and four characters of its own for what moves |
| Odyssey 2 | the chip's registers | done: `src/o2`, all assembler. No bitmap and no characters of its own: ten columns of colour changed on the way down the screen, the ROM's font over them, fitted to each view by the server (`FAM_VDC`); four sprites for what moves. No cartridge board yet: emulation only |
| RCA Studio II | free, one bit | done: `src/studio2`, all assembler. 64 by 96 in one bit, drawn and overlaid by the FujiNet cartridge; one tone |
| CoCo 1/2, CoCo 3 | free | done: `src/coco`, `src/coco2`, `src/coco3`. PMODE 3's four colours (64K); the GIME's 320 by 200 in sixteen |
| IBM PC | free | done: `src/msdos`. Three programs: CGA's 4 colours by dither, the PCjr's and the Tandy 1000's 16, VGA's and MCGA's 256 shaded |
| Heathkit H89 | card 2x2, ink on paper | done: `src/h89`. The H19's characters, one a class, 64 by 22, for CP/M and HDOS; a terminal on a serial line, so every byte is counted |
| OSI Challenger 1P | card 2x2; 1x8 | done: `src/osic1p` (the shared C). The character ROM's blocks, a hue a cell with the 630 board; 48 by 38 on the 24x24 screen, 48 by 72 on the 48x12 |
| TRS-80 Model I | free | 128x48 blocks, one bit |
| BBC Micro | free | mode 1 or 4 |

- **`FAM_SPLIT`**: `FAM_LINE` with a column in each band that splits it
  into two sets of inks (the Astrocade). For a machine that changes its
  colour registers on the fly and has nothing but the bitmap to draw in:
  the server fits the pin, and the inks of the ball, the golfer and the
  aim mark, into the bands with the picture.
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
- **A display list interrupt stores to WSYNC before anything else.** Its
  stores have to fall in the blank between two lines, and WSYNC holds the
  CPU to the line's end only if the store to it lands by cycle 103. The
  interrupt begins at cycle 10 to 16 (the instruction it meets ends first),
  the OS takes 11 cycles to reach the handler and the 5200's BIOS 16, and
  from cycle 20 every other cycle is ANTIC's: each CPU cycle spent first
  costs two. Miss it and the CPU sleeps through the next line too: the
  colours change a line down, on that frame only. The text rows' interrupt
  and the bands' first loaded two registers before the store (20 and 19
  cycles): the 800 had a cycle or two to spare and the 5200 none, so its
  rows' and bands' edges flickered on most frames. Now the text rows'
  interrupt is `pha`, `sta WSYNC`, and a band's is `pha`, `lda #`, `sta
  WSYNC`.
- **And its stores are in by cycle 24.** A store on cycle n shows from colour
  clock 2n - 1, and the picture's first is 48. A band's four inks cannot be
  loaded from tables in that time, so each band has its own interrupt, a
  27-byte stub in RAM with the inks immediate in it (`dsp.s`): the last is
  in by cycle 19, 21 on the two lines that load the memory scan counter.
  The stubs are a chain: the tail they share moves VDSLST on to the next,
  and the vertical blank points it at the first. One is only rewritten with
  the display off and a blank passed. The words under the picture are a
  text row, whose first line ANTIC takes whole from cycle 18: three stores
  fit before it, so that stub has no COLPF0.
- **No CLI in an interrupt**: it may have interrupted the serial IRQ's
  handler before the byte was acknowledged, and the byte is then taken
  twice. And none may run long: the serial port's IRQ waits for it, and
  netstream's bytes are overrun wherever a picture has many bands (it
  shows as endless resyncs, never as a link error).
- **Hold them to an emulator that counts ANTIC's cycles**
  (`tools/atarisim/dlicheck.py`: asim on a cycle-exact libatari800, with
  Atari's own OS and BIOS, the path to the handler being the ROM's). A
  libatari800 as it configures itself, and MAME, take a line's stolen
  cycles in a block: there a late WSYNC never shows.
- **Interrupts on lines in a row run into each other**: the 800 asks for
  bands no nearer than three rows apart (the serial IRQ gets its turn
  between them), the 5200 two; the words under the picture get their
  colours from an interrupt on a blank line after it.
- **Players and missiles**: players 0 and 1 side by side are the golfer,
  player 2 the swing gauge (its three zones' colours ride the bands'
  interrupts, written after the inks: the gauge is at the left edge, which
  the beam has passed, so its bands are a row early), player 3 the pin; the
  missiles are the ball's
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

## The Apple IIgs: a palette a line

`src/apple2gs` is a third program on the Apple II's disk, GOLFG. The game's
C is in bank 0, in emulation mode, as the other two's; what draws is 65816
code in bank 1 (`engine.s`), beside the screen, and `gs_call` goes over.

- **Fifteen palettes for the picture**, one for the words, fitted to each
  scene: every line picks one, so the sky and the ground shade down the
  screen. The colours of what moves are in all of them.
- **The picture's model is the server's** (`server/internal/apple2gs`), and
  the gate is all 32K of the screen's memory: pixels, each line's palette,
  the palettes (`cmd/gscheck`).
- **Nothing is seen half drawn.** Writes to bank 1's screen show because the
  hardware copies them to bank $E1. What moves is lifted and put back with
  that off; then the boxes it left and is in are copied over themselves with
  it on. A row of words is drawn once a pass, when all of it is written.
- **A text screen takes the picture's memory**, so the scene's bytes are kept
  and decoded again after it; one too long for the space is sent again.
- **50 or 60 a second** is told by the blank's length against the picture's,
  not by counting a loop: the processor may run at any speed.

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

## The Color Computer: two machines on one disk, one screen each

`src/coco` is the shared C under CMOC with the CoCo's own modules;
`src/coco2` and `src/coco3` are each machine's display, scene decoder and
sound engine. The two programs, GOLF2 and GOLF3, are on one disk with a
launcher.

- **The lobby types `RUNM"GOLF"`**, the disk's name, and runs no
  AUTOEXEC.BAS: so `GOLF.BIN` is a launcher (`src/coco/launch.asm`) that
  loads GOLF3 on a CoCo 3 (its IRQ vector, `$FFF8`, is `$FE`) and GOLF2
  elsewhere. With `2` held down it loads GOLF2 on a CoCo 3 too.
- **64K, all of it RAM.** A program is a low core, a high core at `$8000`
  and its tables at `$E000` (the CoCo 3's in an MMU block of their own,
  and a fourth piece under the low core). `src/coco/bank.c` puts the
  machine in all-RAM mode and reads the rest from the disk; the Disk ROM
  stays, copied to RAM: DriveWire runs from it. CMOC has no section
  pragma: `tools/coco/lwasm-sect` moves a module's sections on its way to
  the assembler (`GF_SECT`), and `tools/coco/lwlink-co.py` links with our
  script, checks each region and splits the files. Both programs are
  nearly full; a TEST build leaves the waiting room and the scorecard out
  to make room for the fixture's scenes.
- **CMOC works a byte and a byte out in a byte**, where C says an int, and
  says nothing when the other is a small constant. `b0 | b1 << 8` is `b0`.
  `W16()` in `src/game.h` widens one side (a cast under CMOC, nothing
  elsewhere: the other machines' images did not change by a byte).
- **The CoCo 1/2 is PMODE 3**, colour set 0: green, yellow, blue and red,
  128 pixels a row. Not PMODE 4's artifact colours: those have no green,
  and a PAL machine or an RGB monitor shows none of them. A class is a
  fill four pixels by four rows (`server/internal/coco`); the ground's
  classes differ on every row, or a far strip one row high can vanish.
  There is no black and no white: the ball, the pin and the aim mark are
  red rimmed with yellow. Two of the four colours are light and two dark,
  and letters three pixels wide read only as one kind on the other:
  yellow on blue or red, blue on yellow. Nothing reads on green.
- **A fill changes down the rows**, so a repeated row is the same runs
  again with the next row's bytes (the row's stream bytes are kept: 129 at
  most). A run is drawn to its byte's end whatever its length: the next
  run draws over what was not its own.
- **The CoCo 3 is the GIME's 320 by 200 in sixteen colours**: ten slots
  are the classes, each one colour, and six are for what moves and the
  words. With HVEN a line's stride is 256 bytes, so an 8K block holds 32
  whole lines and nothing straddles one. The screen's blocks come and go
  in slot 6, which is also where the Disk ROM's copy lives: every drawing
  routine puts that back before it returns, and nothing is drawn from an
  interrupt. A row is made in a buffer and copied to its line, so a
  repeated row is the buffer again. A palette for an RGB monitor and one
  for a composite one: asked once a power-on, CLEAR switches.
- **There is one screen** on each machine, as on the TMS9918A: a screen of
  words goes over the picture, the scene's bytes are kept (2K and 3K) and
  the picture is drawn again from them. A row of words that is cleared and
  written again every pass (the name) is not drawn at once: what it showed
  is kept, and only the cells that changed are drawn at the pass's end.
- **What moves is the Apple II's layers** (`src/coco/view.c`), on both
  machines: each keeps the bytes under it. The golfer is made over the
  kept bytes and written whole; the CoCo 1/2's is shifted to any pixel by
  a multiply (a byte times 64, 16 or 4 is the part that stays and the part
  for the next byte). The gauge's rows, the golfer's poses and every ink
  come from the server's package (`cmd/cocogen`), which refview's whole
  screens are drawn with too.
- **The clock** is the field sync's IRQ (frames for the scripts, sixtieths
  for the game: a 50 Hz machine counts every fifth field twice; the rate
  is found by counting a loop over one field). A DriveWire call masks
  interrupts while it talks: the link is asked only every third pass, and
  not at all while the swing gauge moves.
- **The CoCo 1/2's program on a CoCo 3** (the held `2`) is the same file,
  and finds out. It copies no ROM to RAM (the machine is all RAM, and
  HDB-DOS keeps things of its own in its copy: the ROM's bytes over them
  hung the first DriveWire call); it runs at 1.79 MHz, as HDB-DOS there
  does, so its loop count for 50 or 60 Hz is the CoCo 3's and its sound's
  steps are halved; its tables stop short of `$FEEE`, where a CoCo 3 jumps
  to its interrupt vectors; and it sets the GIME's first four palette
  slots to the VDG's colours for the monitor there is (the border in that
  mode is always the GIME's code `$12`, so that is its green).
- **Sound** is the 6-bit DAC: on the CoCo 3 the GIME's timer interrupt at
  each voice's edges, on the CoCo 1/2 a mixer that runs while the program
  would only wait for the jiffy's end. The cues are the Atari's, converted
  (`tools/coco/mksfx.py`). A cue is not counted down in the pass it began
  in, or one a jiffy long is over before it is heard.
- **A 512K CoCo 3's FujiDOS leaves its own block in slot 7** after a bus
  call: the tables' block is put back after each one, before a screen of
  words and at every pass, and no code that lives in that block calls the
  bus.
- **The rigs**: `tools/cocosim/cocosim.py` drives MAME from a script (the
  game's test hook, the matrix's keys by name, a key held through the
  boot, memory dumps: MAME shows no CoCo text, so a text screen is read
  from `$0400`); `refcheck.py` holds the screen's bytes to the server's;
  `rig.sh` is the live one (HDB-DOS, the Becker port, a fujinet-pc). MAME
  has no PAL CoCo 1/2: its program's 50 Hz run is on the PAL CoCo 3. The
  Becker port answers at once: the bit-banger's time on a real machine is
  in no measurement made here.

## The IBM PC: three screens from one tree

`src/msdos` is three programs (tools/msdos/build.mk): GOLF for CGA's mode
4, GOLFJR for the PCjr's and the Tandy 1000's mode 9, GOLFVGA for mode 13h.
The C is shared; a screen's own is its folder (`cga`, `jr`, `vga`): the
mode and palette, the letters, and the picture's engine. All three say the
same shape in HELLO (320 by 168, free, exact), so the server fits a scene
once for a room of them.

- **One disk, no DOS on it**: the lobby mounts it and the PC's own boot
  disk runs its AUTOEXEC.BAT. GSEL.COM looks at the machine (INT 10h
  AX=1A00h for a VGA or an MCGA, the BIOS's model byte for a PCjr, its
  signature for a Tandy) and types the program's name into the BIOS's
  keyboard buffer. Each program checks for itself and hands over the same
  way. A PCjr's sixteen colours take 32K at the top of its first 128K,
  which DOS hands out: GOLFJR sets the mode without clearing, and if its
  own block or any interrupt vector is in those 32K it leaves the machine
  to GOLF.
- **The fills are the server's**, as the Apple II's. `server/internal/ibmpc`
  has each class on each screen and builds the screen bytes a scene
  becomes; `cmd/pcgen` writes the clients' tables from it. A fill is four
  pixels square: a byte a row on CGA, two on the sixteen colours, so a run
  is one byte (or one word) over and over with a mask at each end.
- **VGA's shading is the client's**: the server sends classes. The sky is
  a ramp of DAC entries from the top to the horizon, a ground class a ramp
  from the horizon down, a tree's down the whole picture; a level is a step
  and two bits of the way to the next, shared out between a row's even and
  odd pixels; grass, sand, water and leaves have a grain from two 64-byte
  tables. The client makes the same integers a row at a time
  (`src/msdos/vga/vw.c`, `ibmpc/vga.go`), so its screen is held to the
  reference byte for byte too. The DAC is loaded once through the BIOS (an
  MCGA has no attribute controller); its first sixteen are the mode's own,
  for the letters.
- **The gate compares memory with what moves on it**: the picture alone,
  then the pin, the golfer and the ball, the golfer taken through his five
  poses where he stands, the gauge after it has been filled, emptied and
  filled again, the gauge off (what was under it is back), the aim mark
  (`tools/dossim/refcheck.py`, references from `make fixture-msdos`).
- **What moves is the Apple II's seven layers.** A box under a layer is
  kept as screen bytes (`vwdef.h` says where a line is and how many pixels
  a byte holds; `vw_blit` copies its rows). The golfer is kept as runs,
  1.6K for his five poses, not as bitmaps: a 128K PCjr has 6K to spare with
  DOS 2.1 and FUJINET.SYS loaded (`tools/msdos/memcheck.py` fails a GOLFJR
  that would not fit one).
- **A pose changes while the gauge rises**, so it must be quick on a
  4.77 MHz 8088, whose screen memory is slow as well: a row of him is made
  in memory, from the bytes kept under him and his runs, and goes to the
  screen in one copy (no blink, and a pixel is no read and write of the
  screen); a row that is the same in both poses is left alone. The gauge's
  rows are whole bytes on every screen (it begins and ends on a multiple of
  four pixels) and are copied in. In 86Box a pose costs 40 to 60 ms on a
  5150 and 60 to 90 on a PCjr (three times that when it was C and pixel by
  pixel); the gauge's rise loses 1 pass in 99 on the 5150, 3 on the PCjr,
  none on a Tandy 1000 or an 8 MHz 8086.
- **A scene is drawn in 0.5 to 0.7 s on a 5150** (0.6 a Tandy 1000, 0.8 to
  1.0 a PCjr, 0.8 an 8 MHz 8086 with VGA, 1.5 an XT with an 8-bit VGA); the
  picture back after the scorecard takes a quarter more. Most of it is the
  C between the stream's bytes and the runs, not the screen.
- **The ball has the dark all round it**: CGA's ball is the palette's
  yellow, and the green is yellow and green checked.
- **The screen is one bitmap**, so a text screen (the scorecard in
  mid-hole) is drawn over the picture: a scene's bytes are kept as they
  come (4K) and run through the decoder again when the picture comes back.
  A scene longer than that is sent again: `net_again` (src/net.c, under
  `VIEW_AGAIN`) is a RESYNC that counts no lost frame. ACT_VIEW would not
  do: the server sends a scene only when what a client looks at changes.
  The text screens write into a table of cells, and once a pass only the
  cells that differ from the screen are drawn.
- **CGA has two palettes here**: the picture's (the server's choice of
  mode 4's) and the text screens'. Both have the same background colour,
  and the screen is cleared to it before the palette changes, so nothing
  shows the change. An EGA, a VGA and a PCjr are given the four colours in
  their palette registers; a CGA and a Tandy by INT 10h AH=0Bh.
- **The clock** is the PIT's channel 0 at 60 Hz (four times that with the
  speaker, whose noise is a new divisor each tick); every 65536 counts the
  BIOS's own tick is passed on. The gauge is timed by it, not by passes.
- **The link**: FUJINET.SYS's serial port is found and driven by its
  interrupt, a request written and its reply gathered on the passes after,
  never waited on. Where no UART answers (the FujiNet card's ROM on the
  ISA bus or the PCjr's sidecar) the calls are fujinet-lib's, each one
  waited on: then nothing is asked of the link while the gauge moves, and
  the joystick's axes, a timing loop, are left alone then on every machine.
- **Sound**: the Atari's cues, converted (tools/msdos/mksfx.py). The
  speaker has one voice: two cues take turns, a noise is a random divisor
  each tick, and nothing goes under 60 Hz (it only clicks). The PCjr and
  the Tandy 1000 have the SN76496 at C0h, as the TMS machines'; the PCjr's
  audio multiplexer (port 61h) must be turned to it.
- **Watcom**: `#pragma aux ... parm [al]` for a `uint8_t` argument is not
  honoured (it went to the next register and the one after it to the
  stack): `[ax]`. The compiler writes NAME.err in the working directory
  for any warning (`-fr`).
- **A row put twice in a pass flickers**, and a memory dump catches it in
  between: the gauge's mark row is put only when it changes.
- **The rigs**: tools/dossim (MAME, offline: the IBM PC with CGA, with
  `-isa1 vga`, and a 128K PCjr on an older MAME), tools/dosrig (the same
  machines live against a private server; `scripts/` has a round, the menu
  path, a start from the title, a cut link, the shot clock, the joystick,
  a scene too long to keep, and with `server/cmd/golfbot` a late player, a
  guest and a full room). `XFLAGS=-DFB_LIB_ONLY` builds a program that
  uses only fujinet-lib's calls, the card's ROM's way, on any machine.
  MAME's 8088 runs two to three times too fast: speed is measured in 86Box
  (`tools/dosrig/86box.sh` with a `STATS=1` build, `src/msdos/stats.c`:
  what each step costs by the PIT's own count, and a profile).

## The Intellivision: forty cards, eight things that move, no C

`src/intv` is the client written again: there is no C compiler for the
CP1610, so the screens and the game's flow are IntyBASIC 1.5 and everything
done every frame or every byte is assembler (the scene's decoder, GRAM's
loads, the link, input, sound, the words). It began as FujiBarrage's
Intellivision client. It runs from the FujiNet cartridge, whose RAM
(`$8000`, asked for sixteen bits wide) holds the state, a byte a word, and
everything else that is big.

- **Foreground/background mode on every screen.** A card is two colours: a
  primary in front, any of the sixteen behind. The sky, the rough and the
  greens are pastels, so they can only be behind; HELLO's foreground mask
  tells the server which classes may be in front, and its fitter gives a
  card where two pastels meet to one of them. Those edges (the green
  against the rough, the horizon) move a card at a time; every other edge
  is drawn to the pixel. In this mode the GROM has its first 64 cards only:
  capitals, digits and punctuation.
- **The picture is twenty cards by ten** (160 by 80 pixels, a pixel a little taller
  than it is wide: the preset says 54 to 64), under a row for the hole and
  over one row of words. A scene is at most forty patterns and the cells in
  runs: over the 189 views the two courses have, forty cards change three
  pixels in a thousand from the picture with no limit (the worst view,
  fifteen), and a scene is some 550 bytes.
- **GRAM can be written only in the frame's blank**, some twenty cards of
  it. Loads wait in a queue and the frame handler hands the next one or two
  to IntyBASIC's own loader, twenty cards a frame at most. A new scene's
  patterns go where the old one's are, so the picture cannot stay while
  they load: it goes flat, every card its own class's colour, for the
  second the scene takes to come, and is shown when its cards are in. The
  display words are kept in the cartridge's RAM: that copy shows the
  picture, and puts it back after a screen of words.
- **What moves is the eight MOBs**: the ball and its shadow, the aim mark,
  the flag and its pole, the golfer (two side by side, sixteen pixels
  square, in the colour of the seat whose shot it is) and the gauge's
  falling mark. The gauge is the picture's left column of cards, ten of
  GRAM's kept for it: its fill is drawn into them a row at a time, and the
  column's own cards come back from the copy. The cards that never change
  and the pool are 24 and 40 of the 64. Each card's bits, each thing's
  place and every colour come from `server/internal/intv` (`cmd/intvgen`
  writes the client's tables), the package refview's screens and the rigs'
  expected ones are made with.
- **A row of words is made in a buffer and copied to the screen whole.**
  Cleared and printed where it shows, the header was caught half made, once
  a second while a shot clock runs: the STIC reads a row of cards as it
  draws it, and the program's pass begins as the picture's top does. A
  list's cursor is two rows given another background; a list that moves
  copies its rows and prints the new line a pass later, so a pass is never
  longer than a frame and a held disc runs at its fifteen lines a second.
- **A controller is one byte** for its disc, its keypad and its buttons,
  and they overlap: a table says which it was, after the byte has been the
  same for two frames. A push of the disc is latched by the frame handler,
  so a pass that took too long does not lose it.
- **The ECS's keyboard is scanned here** (`KB_SCAN`): with the ECS's sound
  chip's register 8 at `$78`, one of six lines is pulled low on `$FE` and
  `$FF` reads its eight keys. The table that has gone round since the 1990s
  (jzIntv's `doc/tech/ecs.html`) has this matrix on its side; jzIntv's own
  `src/cfg/mapping.c` is the one the ECS's BASIC agrees with. The rigs'
  test hook handed the scanner its lines and the controller its byte, and
  so hid it, and would have hidden a mistake in reading the controllers
  too: `JZDISPLAY` sends real keys through jzIntv's window to the ports
  themselves, and both were played that way.
- **IntyBASIC's limits are the machine's.** The console has 112 words of
  16-bit RAM: IntyBASIC keeps 37, the stack is cut to 40 (its high mark
  over every run is 26) and the program's 16-bit variables are the 35 left,
  all used; anything else of 16 bits is in the cartridge's RAM. An `AND` is
  of bits (`IF a AND b` with two counts is false when no bit is shared); a
  `FOR` over an 8-bit variable cannot pass 255; `mode` and other words are
  IntyBASIC's own. In the assembler only R0 to R3 shift, there is no OR,
  and a `CALL` uses R5.
- **The ROM** is MAP 2's windows, cut to what a console can map: nothing at
  `$7000` (the EXEC runs what it finds there), nothing over the ECS's ROM
  or GRAM's mirrors, and the hook at `$4800` that switches the ECS's ROMs
  off. `tools/intv/checkcfg.py` fails a build that lands elsewhere. 21.5K
  words of 26.5K are used. A TEST build puts its scenes where the ECS's ROM
  would be, and is only ever run in jzIntv.
- **Sound** is the console's own PSG: the cues on voice B, the title's tune
  (`music/title.txt`, ours) on A and C, and none of it on the ECS's chip.
  The clock is the frame handler's count; on a PAL console every fifth
  frame counts twice, for the game's sixtieths, and the scripts run by
  frames.
- **The rigs**: `tools/intvsim/intvsim.py` drives jzIntv's debugger from a
  scenario (a breakpoint on the frame handler is a frame; presses through
  the test hook or the window; the screen as text and as a picture; the
  stack's high mark; each pass timed). `refcheck.py` holds the STIC's
  memory to the server's. `tools/intvrig/rig.sh` is the live one, and puts
  a tap between the FujiNet and `golfd` (`server/cmd/intvtap`): every scene
  sent is written as the screen it should make, and the scenario's `watch`
  compares the console's with it once the scene is shown, through whole
  rounds, on PAL, under the link's faults, in a full room and after RESET.
  `LOBBY=1` boots the FujiNet Lobby's own ROM against a private lobby and
  lets it start ours: the machine as another cartridge left it.

## The Heathkit H89: a terminal on a serial line

The H89 has no screen memory a program can reach: its display is an H19
terminal on the other end of a serial line, 9600 baud unless the owner has
set both ends to 19200. Every character the screen changes is a byte down
that line, a millisecond each. So this port is measured in bytes, and the
server does the measuring: `server/internal/h19` has the screen, each
class's character, and the rules by which one screen is made of another
(`term.go`), and counts what a picture costs before the client sends it.
`refview -as h19 -cost` prints it for every view of the built-in courses;
`TestH19AgainstBots` for a real round. The client's sender must send those
bytes exactly: the gate counts them.

- **The picture is characters**, 64 by 22 of the terminal's 80 by 25: the
  card family with cells of two pixels by two. A class is one character of
  the terminal's ROM, at the size of its dots: black, white (a space in
  reverse video), the grey of its finest checkerboard, a line across for
  water. The ROM also has a cell's four quarters, but only as white on
  black: HELLO names the white classes as the cards' ink and the black
  ones as their paper, and a cell of two other classes is all the heavier.
  The sky and the rough are both black (they cost nothing), with a line
  drawn where they meet; on the putting view the green is.
- **Dither was measured and lost**: one bit a pixel in the quarter blocks
  costs twice the bytes, and looks coarser than a character per class.
- **Only what differs is sent.** The client keeps what it wants on the
  screen and what the terminal shows (`src/h89/h19.c`), and sends the
  cells that differ, row by row from the top, by the rules `term.go` has
  word for word: the cursor moved the cheapest way (the cells between sent
  again, backspaces, a line feed, else `ESC Y`), reverse video switched
  only when a cell needs the other, and the rest of a row wiped (`ESC K`)
  when that is cheaper than what is right in it. Graphics mode is never
  left: upper case prints as itself in it. The one exception is `^`, which
  graphics mode has not (it is sent `ESC G ^ ESC F`).
- **The panel is at the left** because `ESC K` wipes to the screen's last
  column: a panel at the right would be wiped with the picture's rows.
- **Then the line was not what a picture waited for.** With the bytes
  counted down, a new view still took nearly two seconds, and a profile
  (a build with `H89_PROF=1` samples the program counter at the 2 ms clock;
  the rig's `pcprof` reads it) said where it went. In order of what each
  was worth:
  - *The card's replies.* The ESP32 hands a reply's next byte over at once
    only to a program that took the last within 2 ms; after that it looks
    every 10 ms. A client that writes its request and comes back next pass
    finds the first byte stale and pays 10 ms a reply, three replies to a
    window of the stream (a STATUS, a READ, the credit's WRITE). So a
    reply is waited for where it was asked, 8 ms at most (`nstrans.c`),
    and a step goes on from one to the next. The emulator's card has no
    such pace; `tools/h89rig/pace` builds a runner that has (`PACE=1`).
  - *Passes made up.* A pass that ran late used to be made up by passes
    that sent nothing, to keep the game's clock; while a scene came in
    every pass was late and the line stood idle with rows waiting. Now
    every pass sends, a late one is not made up, and what must keep time
    does so by the clock (a script by `vbi_count`, which is the jiffy; the
    gauge by `frame_count`).
  - *The scene's decoder in C* was a thousand cycles a byte: its runs are
    read in assembler (`h19feed.asm`).
  - *The sender's call for every byte*: a run's bytes go into the console's
    ring where they are worked out (`h19row.asm`), and the 8250's transmit
    interrupt takes them from it; the 8250 is looked at only to start the
    line when it has stopped.
  - A pass may send for three jiffies, not one, when much of the screen
    waits; words go through a table and mark their row once; the gauge's
    ticks are a table.
  What is left is the Z80: at 19200 baud the line carries 1920 bytes a
  second and the client makes about 1200.
- **The line is made twice as fast** all the same. At 9600 baud the client
  asks the terminal for 19200 (`ESC r M`), follows it, and asks where the
  cursor is (`ESC n`): a terminal that answers is one it can talk to. One
  that does not gets the old speed back, and the old speed is put back on
  the way out. `tools/h89rig/baud` proves both on the terminal's own
  firmware (MAME's `h89` runs the Heath ROM, and its two 8250s talk in
  bits). It is worth a sixth of a view's time, not half. A reset in the
  middle of a game leaves the terminal at 19200: its own reset, or the
  power switch, brings it back.
- **The server's window is one frame.** 192 bytes in flight is less than
  two frames of 130, so a scene of 650 bytes is five credits there and
  back. In a rig that is nothing; over a real network it is five round
  trips. Not changed: the counts are a byte, and a wider window is a
  change to the protocol.
- **The swing gauge is up before the swing** (`PM_BAR_KEPT`, `play.c`):
  drawn as the swing began it was a fifth of a second in coming, with the
  power already rising. It stands empty for as long as the aim is ours and
  stays as the swing left it until the flight is over. Its mark moves in
  half rows.
- **A terminal sends keys, not keys held**: an arrow counts as held for a
  few frames, and one that comes while the last still counts waits its
  turn (two at most), so the terminal's REPEAT key steps a list at the
  rate the screen keeps up with and stops when it is let go. The swing's
  key is timed where it arrives, in the receive interrupt, and the gauge
  is read as it stood then (`PLAT_FIRE_AT`).
- **The terminal resetting (`ESC z`) drops what follows** on a real H19:
  nothing is sent for a quarter of a second after it.
- **CP/M and HDOS** are one source: CP/M's program under D806h (a 62K
  system), HDOS's under D090h with FN: loaded, with no overlays.
- **The rigs**: `tools/h89sim/h89sim.py` drives fujinet-go-h89-desktop's
  headless H89 from a scenario; `refcheck.py` holds the terminal's picture,
  dot for dot, and the bytes sent for it to the server's; `tools/h89rig/
  rig.sh` is the live one (a private `golfd`, the link's faults through
  `tools/rigs`). The emulator's 8250 has no transmit interrupt and sends
  at 9600 whatever its divisor says, and its terminal ignores `ESC r`:
  `UART=1` runs a copy patched to do all three, and every time above is
  from it. The emulator as it stands sends about 730 bytes a second.

## The Atari 2600: two colours a row, 128 bytes, and a frame to do it in

`src/atari2600` is all 6502 assembler (Macroassembler AS), for the FujiNet
cartridge: fifteen 2K banks and the fixed half of a 32K image, each bank
one job, entered at `$1000` by a switch in the fixed half. It began as
FujiBarrage's 2600 client (its boot, its transport, its keyboard). The
console has 128 bytes of RAM: 97 are the client's cells, 23 a pool the
bank that is running uses, 8 the stack. What does not fit is in the
cartridge: the picture's rows in its three pages of planes (768 bytes: 640
of rows and 128 of the client's own), a shot's script and the names in its
path buffers.

- **The picture is the playfield**: forty pixels a row, a pixel four
  colour clocks by two scanlines, eighty rows, and two colours a row, the
  background's and the playfield's. HELLO says `FAM_LINE` with two inks,
  which may change on any row. A row is eight bytes in the planes (its two
  colours and the playfield's six registers, left half and right), and the
  kernel loads all eight for every row: 152 cycles, none to spare.
  `tools/a26/mkkern.py` writes the kernel and checks the cycle every store
  completes on against the window the television allows it, so a change
  that would show as a torn pixel fails the build.
- **What stands on it is the TIA's five objects.** One player is the pin's
  flag and its missile the pole; the other's missile is the aim mark or
  the ball in flight. The golfer is both players side by side, in the
  third of the picture's three zones: the kernel sets them down again on
  the row above it (two `RESP` stores three cycles apart and a late
  `HMOVE`) and gives them his seat's colour. The ball at rest is a pixel of
  his right half. With the gauge up another kernel bank runs: a player
  doubled is the gauge, its missile the falling mark.
  `server/internal/vcs` paints all of this as the television shows it,
  knowing on which colour clock of a row each store takes effect, and the
  rigs hold every frame they save to it.
- **Two colours a row is a rule the server keeps.** On the view a row's
  two heaviest classes are its inks, as on any line machine. The map had
  three or four classes on most rows drawn the usual way, so for this
  family it stands upright and stretched across the picture, what is
  outside the hole is the rough, and where a row would hold two things
  besides the ground they take the rows in turn (`mapRows`).
- **The words are the cartridge's.** Its 36-column kernel draws fourteen
  rows of text; a screen of words (the title, the rooms, the waiting room,
  the settings, the scorecard, the keyboard) is that kernel whole. Under
  the picture the client jumps into its last bank, which begins with rows
  12 and 13, on the cycle its bank before would have: two rows of words
  below the playfield for nothing but the three lines it takes to set its
  objects down. The cartridge composes a row from the letters it is sent,
  one row at a time and only between two transactions of the link.
- **There is no time but the blank.** A frame's vblank and overscan are 43
  and 30 timer ticks of 64 cycles (PAL: 72 and 60). Each is a chain of
  hops from bank to bank, and every step in one first asks the timer
  whether it has the ticks that step can cost, measured in the rig, and
  leaves the frame alone if not. A scene of four or five hundred bytes
  decoded beside a picture would take most of a second, so while a scene
  is coming the picture is blank and its time, 190 ticks a frame, is the
  decoder's: the scene is in after ten to twenty-five frames, the words
  still showing.
- **A row of words is more than an overscan holds.** The second row is
  made over two frames: its colour and another seat's name (blits) and its
  first ten columns, then the rest. The cartridge keeps a row in the making
  across frames and transactions; nothing else may start a row between
  the two, and anything that changes what the row says makes it due from
  its beginning. The sound's turn is in the vblank of a frame with a
  picture, to leave the overscan to the row. Before this the rows were
  written only in blank frames, and a shot clock's seconds stood still
  under a picture.
- **The STATE does not fit, so it is not kept.** Of its 363 bytes the
  client keeps 51 in the planes (the head, and each seat's flags) and acts
  on the rest as they arrive: a name goes to its place in a path buffer, a
  stroke to its cell on the scorecard if that is the screen showing. A
  new screen of words therefore asks for the STATE again, alone
  (`RESYNC_STATE`), and draws itself from the answer.
- **One cell, one owner on a screen.** The hole's counters are free on the
  screens of words and are used there: by the scorecard's and the
  settings' rows, and by the lists' held stick. Two of those on one cell
  left the settings with a single line. `gdefs.inc` now says who has
  which.
- **The boot's blank frames keep their length by measuring.** The appkeys
  and the socket's close take as long as the FujiNet takes, with frames to
  keep going meanwhile from wherever the code is. A timer that has run out
  counts on a cycle at a time, so the next look reads how late it is and
  sets the frame's last stretch that much shorter: any look up to 250
  cycles late ends the frame on its line.
- **The kernel's seam needs every store a row has.** The row where the
  golfer's players are set down had no store for the dot: a ball that came
  to rest on it was not drawn, and the ball in flight below it was two
  clocks wide whatever its size. The rig's player now saves the frames in
  which a ball crosses those rows.
- **PAL is the same source with `PAL=1`**: 312 lines, the vblank and
  overscan longer, HELLO saying fifty frames, and every colour through a
  table from NTSC's hue to the PAL hue of the same name. Taking the
  nearest colour by its red, green and blue instead made the flag and a
  seat purple: PAL's red is not near NTSC's.
- **The rig is Stella and nothing else**: FujiNet Go 2600 Desktop's core
  with its FujiNet in the same process, stepped a frame at a time by its
  debugger, so every frame's scanlines are counted and none is missed
  (`tools/a26sim`, `tools/a26rig`). The core's cartridge answers a row or
  a blit at once and a real one takes its time: nothing in a frame's time
  waits on the cartridge, and what must not start before the cartridge
  has done (the next row of words) looks first. A lobby's appkey is
  written as the value alone; a length before it becomes part of the
  value.

## The Bally Astrocade: eight colours a line, no sprites, and 4K for everything

`src/astrocade` is all Z80 assembler (zmac 1.3), for the FujiNet
cartridge: a banked image, the 8K window and 4K pages, of which
3000H-3AFFH never moves (the raster's interrupts, paging, the frame, the
letters, the mailbox) and 2000H-2FFFH is whichever page is wanted. Its
hardware layer is FujiBarrage's Astrocade client's; the game is the
ColecoVision's `play.asm`, `room.asm` and `card.asm` again.

- **The display is two bits a pixel and eight colour registers**: four
  for what is left of a boundary on a byte's edge and four for what is
  right of it, any of 256 colours each, and an interrupt on any scanline
  that may write them. HELLO says `FAM_SPLIT` (docs/PROTOCOL.md): bands,
  a boundary in each, four inks a side, at most six writes a band and
  fifty-six in all, a band no sooner than two rows after the last. An ink
  carries a shade, so the fairway is three greens by distance as on a VGA
  card; `server/internal/astro` has the colours (the nearest the machine
  has to the VGA's by a perceptual difference, with the classes kept
  apart from each other). The server's fitter (`project/fitsplit.go`)
  chooses the bands, the boundaries and the slots; over the built-in
  courses' 189 views half a pixel in a hundred is not the colour it was
  drawn in.
- **No write depends on where the beam is.** A register is written while
  the display goes by, and an interrupt is late by an instruction or
  three. So the server writes a slot only after nothing on its side has
  been drawn in it for two rows, and moves a boundary only across pixels
  both sides show alike: the interrupt is asked for two rows early and
  whenever in them its writes land the picture is the same.
  `tools/astro/timing.sh` builds the client with every interrupt a
  scanline early and late and holds MAME's frame to the server's each
  time. A band's interrupt is the same thirty instructions for every band
  (382 T for six writes; the next band may be 456 T on): nothing in the
  main program holds interrupts off while the picture is on the screen.
- **There are no sprites, so the things are pixels of the picture**: the
  server draws the pin, and gives the bands the inks of what the client
  draws: white where the ball lies and along the row the aim mark slides
  on, and the golfer's colour (the seat's whose shot it is) in his rows.
  The client finds the slot that holds a thing's colour on a row by going
  down the bands' table as the interrupts do, and where a side has it not,
  takes the lightest it has. Each thing keeps the bytes under it; they are
  layers (the golfer, the aim mark, the ball) so the ball in flight costs
  two bytes a frame and the golfer is drawn only when he moves.
- **The gauge takes the left's registers.** It stands in the picture's
  left eight pixels with the boundary at its edge all down the screen:
  black, black, the swing's green, and red, which a band's interrupt
  makes blue once the beam is in the green. What is left of a band's own
  boundary is then shown in the right's colours (the fitter gives an ink
  the same slot on both sides wherever it can; what still changes is 0.2%
  of a picture's pixels). The interrupt must not grow for it: the bands'
  table is changed where it stands while the gauge is up (a write to the
  left's colours writes what the gauge has there, the first of them in
  the green brings the blue) and put back after, all in the vertical
  blank. The decoder gives the first band of the green a write of the
  left's slot 3 if it has none, for the blue to ride.
- **The only RAM is the screen's 4K**, and the cartridge has none. The
  play screen is 70 lines (a header of words, two blank lines, the 56 of
  the picture, two blank, a row of words): 2800 bytes. After it: the
  bands' table and what the things keep (548 bytes), the whole STATE (363),
  the link, the game and the sound (303), a stack of 64. A screen of words shows 78
  lines over the first of that, so the hole's tables do not live across
  one: a scene is taken only while the play screen is up, and one that
  went by is asked for again (RESYNC) when the play screen comes back.
  There is no room for a frame of the link either: frames are decoded and
  applied as their bytes come, a running Fletcher sum checked at the end,
  and a bad one asks for everything again. The scene's decoder is in the
  link's page, so a byte of a scene costs no change of page; the picture
  is black from a scene's first byte to its last (a view takes two thirds
  of a second) and shown with its things already on it.
- **The words** are a 4 by 6 font through the machine's expander, forty
  columns. The play screen's two rows are drawn only when a sum of what
  they say changes; the scorecard likewise (it is five hundred letters,
  and the keys are read once a pass of the main loop). The waiting room
  and the scorecard give each seat a row in its colour: on a screen of
  words the left of the boundary has one ink, the seat's.
- **The sound** is FujiBarrage's engine on the machine's three tones and
  noise: the Atari's cues made for this chip, and the title's tune
  (`tools/astro/mksnd.py`), ticked from the frame's interrupt.
- **Tested** as the README says: the picture, the things and the gauge
  held to the server's model byte for byte and pixel for pixel in MAME,
  early and late; then live against a private `golfd` through a
  FujiNet-PC: whole rounds against bots, every screen, the first frame
  lost, a byte garbled, the link cut, RESET in the middle of a hole, the
  shot clock run out with the gauge up; and the same round and screens on
  a FujiNet-PC built from the firmware FujiNet Go Astrocade Desktop pins
  (older than the fix that keeps a short read's bytes: the client never
  asks for more than is waiting).

## The Fairchild Channel F: three colours, no sprites, and a pixel at a time

`src/channelf` is all F8 assembler (Macroassembler AS), for the FujiNet
cartridge: a banked image, 16K that never moves (the link, the picture's
decoder, the letters, input, sound) and four 8K pages (the start and the
lists; the hole and what moves on it; the waiting room and the scorecard;
the sounds). Its hardware layer is FujiBarrage's Channel F client's; the
game is the Astrocade's again, with the room to be simpler.

- **The display is 128 by 64 pixels of two bits**, 102 by 58 of them on a
  television: blue, red, green, or the row's own pale colour behind them,
  which one of four palettes for each row picks: light blue, light grey,
  light green, or white on black for words. HELLO says `FAM_FREE`: any
  class on any pixel. No picture has sky and land on one row, so the
  scene header's horizon (`SnHorizon`) is all the client needs: the light
  blue over it, the light green under it. 46 rows are the picture and 12
  the two rows of words.
- **A class is a colour or a pattern of two** (`server/internal/chf`): sky,
  fairway and green are the bare pale colour, the green dotted when it is
  seen from off it; rough is green, water blue, sand half red, trees green
  and blue. There is no white but on a row of words, so the ball is blue
  on pale ground and pale on dark, the pin is red pole and all, and the
  seats' shirts are red, blue or striped (green would be lost in the
  rough).
- **The video memory cannot be read, and is written a pixel at a time**:
  five port writes, then nothing for some ninety clocks while the console
  takes it (`SETTLE` in `build.sh`). The emulators draw a pixel written
  too soon as if nothing were wrong, so the rigs count the clocks on every
  run. The cartridge has 30K of RAM, so the picture is kept
  there as well, a byte a pixel: what shows, what is under the aim mark,
  the ball and the gauge, and the ground's class. The decoder writes only
  the pixels that change from the last picture to this one; a new view
  draws in about half a second, top to bottom, with the words still there.
- **There are no sprites, so the things are pixels of the picture.** The
  pin and the golfer become part of it (what he covers is kept); the aim
  mark, the ball, its shadow and the gauge only show over it. Each is
  drawn where it is new before it is taken away where it was, and a pixel
  that would show the same is not touched, so nothing blinks. The aim mark
  hangs in the sky, pointing at the horizon: on it, it hid the pin.
- **The gauge** is in the picture's left eight columns: red over the full
  swing, green, blue under the line, and a pale strip beside it that the
  falling mark runs down.
- **The words** are 24 letters a row, each a 3 by 5 pattern, and a shadow of
  them in the cartridge's RAM: a letter that shows already is not drawn
  again. The lists, the waiting room and the scorecard are nine rows of
  them, so the room is two screens (the course and the seats; the host's
  settings) and the scorecard is six holes to a page.
- **The sound** is three fixed tones, no volume and no noise: cues are
  their patterns, and the title's tune is made of rhythm more than pitch
  (`tools/chf/mksnd.py`). The tones share a port with the row a pixel is
  written to, so the drawing carries them.
- **The controllers share the ports too**: a scan writes 0 to two of them,
  so it is done once a pass and never inside a drawing.
- **The console's RESET does not clear the cartridge's RAM**: the start sets
  every byte it relies on, and comes back to the seat it had.
- **Tested** as the README says: every built-in hole's picture and a
  thousand screens of things held to the server's model pixel for pixel
  in MAME, at three settle times and on a PAL console; then live against a
  private `golfd` through a FujiNet-PC: whole rounds against bots, every
  screen recorded on the way held to the model too; the first frame lost,
  a byte garbled, the link cut and stalled, RESET, a full room, joining
  late, the shot clock run out; and the screens again on FujiNet Go
  Channel F Desktop's core and firmware, started from its CONFIG.

## The Emerson Arcadia 2001: blocks, four sprites, and four characters

`src/arcadia` is all 2650 assembler (Macroassembler AS), for the FujiNet
cartridge: a banked image, 8K that never moves and pages of 2K. Its
hardware layer is FujiBarrage's Arcadia client's.

- **The screen is 26 rows of 16 characters**, 24 of them the picture. A
  character can be six blocks, three across and two down (`$C0` in a row
  turns that on, `$40` off), so the picture is 48 by 48, and HELLO says
  `FAM_FREE`. A cell has one ink, black or yellow, on one ground, green or
  cyan: two bits of its code. Red is only ever a sprite's.
- **A class is a fill of blocks** (`server/internal/arcadia`): sky and
  water are the cyan ground, the water with black dashes; fairway is the
  bare green one, the green checked with yellow, and a yellow block in six
  for a putt, so that what stands on it shows; sand is yellow, rough black
  slanted strokes, leaves a black check, trunks black. The picture is 48
  rows and not 44 so that the horizon always falls on a cell's edge.
- **A code can turn its row**: `$40` and `$C0` are also cells with no
  blocks set in yellow, so an empty cell is always black's.
- **Every cell is worked out in the cartridge's RAM** and only those that
  differ are written: a new view takes some 40 frames, top to bottom, with
  the words still there and the sprites put away until it is whole.
- **Four sprites, one colour each**: the golfer's shirt in the seat's
  colour (the rest of him is black blocks in the picture), the flag, the
  aim mark, which is also the ball's shadow and the gauge's falling mark,
  and the ball. None of them is doubled in a frame, so nothing blinks.
- **Four characters can be drawn at will**: the wind's arrow, the green's
  fall, `%` and a dash.
- **The gauge** is the picture's left column of cells: yellow over the full
  swing, green in a black well, cyan under the line, and a strip beside it
  for the falling mark.
- **The words** are 16 letters a row. A message takes both rows; the clubs
  are abbreviated and a setting's label is cut to its last word when label
  and choice do not fit. The waiting room is one screen, a setting at a
  time on its line; the scorecard six holes to a page.
- **The 2650** has eight levels of return stack and no other: the build
  counts the depth of every call (`tools/arc/checkdepth.py`), and looks
  for registers read after a call that spoils them, tests of a flag a load
  has just changed, and variables that overlap (`checkclob.py`,
  `checkcc.py`, `checkram.py`).
- **The console's memory is lent out**: 84 bytes of it are the client's,
  and the decoder's lie under a text screen's rows. So a scorecard
  overwrites the hole's picture, and the client asks for the scene again
  (`RESYNC`) when it is shut.
- **The sound** is one voice and a noise: the usual cues, and the title's
  tune with the chords broken up.
- **Tested** as the README says: 162 scenes' pictures held to the server's
  model cell for cell in MAME; then live against a private `golfd` through
  a FujiNet-PC, every screen recorded on the way held to the model, words
  and sprites too: whole rounds alone, against a bot and against seven;
  eight people; the first frame lost, a byte garbled, the link cut and
  stalled, RESET, a full room, joining late, the shot clock run out, no
  server, and from CONFIG; and most of it again on FujiNet Go Arcadia
  Desktop's core, at 50 Hz too. Not on a real console yet.

## The Odyssey 2: a grid, a font and four sprites

`src/o2` is all 8048 assembler (Macroassembler AS), for the FujiNet
cartridge: a banked image, 1K that never moves and pages of 2K. Its hardware
layer is FujiBlast's Odyssey 2 client's. There is no cartridge board yet:
everything here is true of MAME and FujiNet Go Odyssey 2, and nothing else.

- **There is no picture memory.** The 8244 has a background, a grid of ten
  columns by eight rows of cells 16 dots by 24 lines, twelve characters and
  four rows of four, all of its own font, and four sprites. So the server
  fits a view to that (`FAM_VDC`, `server/internal/project/fitvdc.go`): the
  grid, filled, is the picture's blocks; at most ten times on the way down
  the colours change, at most three times the grid with them; and the
  characters, in the shapes the font happens to have, put back what the
  blocks get wrong. A scene is the chip's registers and nothing else, 151
  bytes at the most.
- **The colours are fixed**: eight dim ones for the background, those and
  eight bright ones for the grid, the bright ones for characters and sprites.
  White greens, tan sand, blue water; a bright green under a putt.
- **Every edge that shows is one write**, 17 cycles after its interrupt (19
  on a PAL console): the blank between two lines is under five. A new set of
  columns is hidden by first giving the grid the background's colour.
- **The words are the same characters** set down again under the picture, two
  rows of sixteen letters, while the picture's own are out of the way: the
  chip only takes them with its display off, so they are written in the lines
  between, and nothing else can stand on those lines.
- **The four sprites** are the golfer, the ball, the flag, and the aim mark,
  which is also the gauge's falling mark and the ball's shadow. None is
  doubled, so nothing blinks. The wind's arrow is one of them, set down again
  among the words.
- **The gauge** is the picture's left edge: five characters, one on another,
  blue under the line, three greens, red over the full swing. The server
  leaves the chip five for it in every view.
- **192 bytes of memory** hold no STATE: the client keeps its head and the
  names in the cartridge's fixed half, which it writes a byte at a time
  through the mailbox (`POKE`), and asks again (`RESYNC_STATE`) for the rest
  when the scorecard is opened. A shot's script is played out of 64 bytes
  while its next segment comes in behind.
- **The 8048** jumps on a condition only within a page of 256 bytes, reads a
  table only out of the page it runs in, and has eight levels of return
  stack, two of them the interrupts': the build checks all three, and that
  every register a call spoils is not read after it (`tools/o2/check*.py`).
- **The sound** is 24 bits going round, one every four lines. A cue is a few
  patterns of them. The title's tune has notes that 24 bits do not hold, so
  they are written again before they have gone round, by three bands of the
  title's picture that change nothing else and by the vertical blank.
- **A frame is decoded where it belongs**, as there is no room for a copy, so
  it is in the tables before its sums are seen. Three things follow. A frame
  that does not fit what came before it is dropped with its end, or that end,
  its own sums good, makes a damaged scene whole. What has come of a scene is
  forgotten when the next begins. And once a frame was bad no COMMIT counts
  until a STATE sent whole begins.
- **Tested** as the README says: 162 views and 200 made-up ones at the limits
  held to the server's model half dot for half dot in MAME, on both consoles,
  and 27 shots on each frame by frame; then live against a private `golfd`
  through a FujiNet-PC, screens recorded all the way held to the model, words
  and sprites too: whole rounds against three bots and with eight players,
  the first frame lost, a byte garbled, and one every two seconds, the link
  cut and stalled, RESET, a full room, joining late, the shot clock run out,
  no server, and from CONFIG; and most of it again on FujiNet Go Odyssey 2
  Desktop's core.

## The NES: a bitmap in the cartridge's RAM, and a palette a block

`src/nes` is the shared C under cc65, for the FujiNet NES cartridge: MMC3,
256K of PRG, 32K of CHR-RAM, 8K of work RAM. Its frame and its link are
FujiBarrage's NES client's. There is no cartridge board yet: everything here
is true of FujiNet Go NES (MesenCE) and MAME, and nothing else.

- **The picture is a bitmap**: 32 by 18 tiles, each its own, so a pixel has
  any of four slots. A block of 16 by 16 takes three of them from one of
  four palettes, the fourth being every palette's: the dark. That is a
  family of its own, `FAM_TILE`: the server fits palettes and blocks to each
  view (`server/internal/project/fittile.go`), and a hazard is never the
  class that gives way.
- **The colours** (`server/internal/nes`): one hue a class out of the
  chip's 54, a red shirt or a blue one by the seat.
- **Two copies of the picture** fit in CHR-RAM, ten 1K banks each. A scene is
  decoded eight lines at a time into the cartridge's RAM, and sent on to the
  copy that does not show, below the picture and in the vertical blank; when
  it is whole, the banks, the palettes, the blocks' palettes and the sprites
  change in one blank. The old view stays up until then.
- **One frame** switches the two CHR windows five times, each while the
  other one shows, then turns the picture off for the eight dark lines under
  it: there the words' colours go in, a palette in each line's blank, and
  the font's bank. After the words the chip is free for the queue and the
  picture's tiles.
- **What moves is sprites**, at most seven on a line of the chip's eight, so
  nothing blinks: the ball and its shadow, the aim mark, the gauge down the
  left with its falling mark, the golfer (15 at most), the pin.
- **The text screens** are the other name table, a font in four forms (three
  inks, and black on white). Two rows share their colours, so the players
  are in pairs, two to a palette.
- **The link** is asked again while a pass waits for its frame, and the next
  bytes are sent for while these are decoded (`CREDIT_FIRST`): a view is
  there in some two thirds of a second.
- **The sound**: the cues on a pulse, the triangle and the noise; the
  title's tune on all four, its melody echoed on the second pulse. A PAL
  console has tables of its own, to be in tune.
- **Tested** as the README says: 1,790 screens dot for dot on NTSC, PAL and
  a Dendy, 600 of them in MAME too; whole rounds with every filmed screen
  held to the model, the first frame lost, a byte garbled, the link cut and
  stalled; eight players, eighteen holes' card, the name, the rooms.

## The RCA Studio II: one bit, a keypad, and a cartridge that draws

`src/studio2` is all 1802 assembler (Macroassembler AS), for the FujiNet
cartridge's protocol 2: an ST2 image of 256-byte pages, no banks. Its
runtime (`rt/`) and its link are FujiBlast's Studio II client's.

- **The console's own picture is 64 dots by 32; the cartridge's is 64 by
  128.** It answers the 1861's display fetches itself, from a background,
  images (at most 8 by 24) and sixteen sprites it keeps, and the 1802 only
  says what to draw. The hole takes the first 96 lines, four rows of the
  cartridge's 3 by 5 letters the rest. A dot is 3.3 lines wide, which is
  HELLO's pixel aspect (210).
- **One bit a dot, so a class is a pattern**, and `server/internal/studio2`
  has them: sky white, trees black against it, the rough and the fairway
  two weaves, sand and water others, the green white. HELLO asks for
  `CAP_PLAIN` and `CAP_EDGE`: at this size the patterns alone do not tell
  a green from the sand beside it, a dark line around each does. A pattern
  is four dots by four rows, so a run of a scene's row
  is whole bytes from a table (`PATPG`, which must be on a page's start:
  the assembler checks) and two masks.
- **The scene is held whole, then decoded a band of 24 rows a pass** into
  32 images the cartridge keeps; HOLD shows them together, and until then
  the old picture stands. The images put the picture back under the
  gauge, the map's and the scorecard's screens with no decoding. Drawing
  bands while the rest arrives was tried and is slower: receiving and
  drawing are both the 1802's time. A new view is about a second and a half
  from the key.
- **What moves is sprites**, each a lit image and a mask under it, so it
  reads on white sky and on black: the pin, the shadow, the ball in three
  sizes, the aim mark, the golfer (four images a pose), the gauge's mark.
  The gauge itself is background in the picture's left eight dots.
- **The opcodes that take three machine cycles are not used**, nor IDL:
  the 1861 fetches its picture by DMA at a fixed time and one of them just
  before it cuts a fetch short. The rigs read the emulator's count of
  short fetches (SHORT): 0 is the gate. No code or data stands at
  $x000-$x3FF, where the console's own memory answers; a short branch
  stays on its page. `tools/s2/fit.sh` sizes every block's page guard, and
  `checkrom.py`, `fitcheck.py`, `checkdup.py` and `checkldr.py` fail the
  build on what the assembler lets by.
- **RAM is the console's 512 bytes and pages of the cartridge's**, which
  are read in place and written by a command. The variables and the stack
  are the console's; STATE, the catalog, the lists, the scene and the
  script are the cartridge's.
- **The keys** are the ten digits, the same on either pad. A press is kept until a pass takes it, and the long drawings
  read the keys as they go, so none is lost under them.
- **The sound** is one fixed tone, on or off: a cue is a rhythm, and the
  title's tune its rhythm alone (`tools/s2/mksnd.py`).
- **Tested** as the README says, in MAME with the cartridge's device; then
  live against a private `golfd` through a FujiNet-PC: rounds against bots
  to the final scorecard, every screen, live pictures held to the server's
  dot for dot, the first frame lost, a byte garbled, the link cut, held up
  and slow, CLEAR in the middle of a hole, the shot clock run out, joining
  a round under way and a full room; booted from the cartridge's CONFIG;
  and played on FujiNet Go Studio II Desktop's core. MAME's cartridge does
  a drawing at once; a real one queues them, and that is not measured.

## The ZX Spectrum: two colours a cell, and nothing but the bitmap

`src/zxspectrum` is the shared C under z88dk's zsdcc, with the machine's
own modules in Z80 assembler. Its link, keys and card are FujiBarrage's
Spectrum client's. One tape runs on every model from the 48K up; nothing
in it knows which, except the sound.

- **Eight by eight, not eight by two.** A multicolour engine draws two
  colours every two lines, and takes most of each frame to do it. Measured
  over 189 of the courses' views before anything was written, the server's
  fitter changes 0.6% of the pixels for cells of eight lines and 0.2% for
  two: the pictures look the same, so the plain screen has the whole frame
  for the game.
- **All colours BRIGHT**: a cell has both its colours bright or neither,
  and pairs meet anywhere. The rough is the fairway's green with one
  dot in four black, so a fairway's edge is exact inside a cell. The model is
  `server/internal/zx`: `PairOf` gives any two classes their attribute and
  their patterns, and `cmd/zxgen` writes the client's tables from it.
- **No sprites, so no drawing over and putting back.** The picture is kept
  clean beside the screen (4896 bytes); a cell something moves on is made
  whole from it and from everything standing there now, always in the same
  order, then written once (`thing.asm`). What a thing leaves is what was
  there. Two things of different colours in one cell have rules
  (`things.go`): the ball in a sky or tree cell is that cell's other
  colour turned over, elsewhere the cell goes plain under it.
- **The decoder keeps two classes and eight masks a cell**, thirty-two
  cells at a time, in the page BASIC's printer buffer was. Whole cells of a
  run are stored without a look at their pixels; most cells are one class
  and are copied from a table. A scene takes 13 frames of fifty to a
  second, 17 at most, and draws itself from the top.
- **The link is the slow part of a new picture.** The server has at most
  192 bytes on the way, which is one full frame of 130, so every one costs
  a round trip and each round trip is three calls through the card's
  mailbox. The credit goes out before the frame is decoded (`CREDIT_FIRST`
  in `net.c`), the decoder looks at the mailbox every 24 bytes, and
  `frame_wait` keeps looking while there is nothing else to do: a picture
  went from a second and a half to under one.
- **The gauge's zones end where cells do**: 88 rows to the line, 96 to the
  top (`BAR_G`, `BAR_MAX` in `view.h`).
- **Sound**: an AY where one answers. A bare 48K's cue is a burst of its
  pitch inside the frame interrupt, as long as it is loud. Its title tune
  is two square waves taking turns at the speaker while the title waits.
  The interrupt stops them for part of every frame, and a wave that then
  went on where it stopped would be pulled to a multiple of 50 Hz (notes
  were up to 60 cents out): so the interrupt moves each wave on by a whole
  frame's worth, and every note is within 8 cents.
- **Memory**: the program and its variables from 6000h, the clean picture
  from E800h, the stack and the interrupt's table over it; the link's
  buffers in what was BASIC's. The assembler is linked last, over 8000h,
  where the ULA does not make it wait. The ROM is never called: the card's
  window covers it.
- **zsdcc**: `-SO2`; `-SO3` drops stores. Even so it lost the count of a
  `0x80 >> (n & 7)` in a loop, with no warning: a mask that moves is used.
- **Tested** on FujiNet Go Spectrum Desktop's core, as the README says.

## The Tesla PMD 85: one hue and black a cell, and no interrupt

`src/pmd85` is 8080 assembler, built by z88dk. The link, the keyboard and
the clock are FujiBlast's PMD 85 client's, the game's flow the Astrocade
client's. The program runs from 0000H and has to end under 7300H, so that
it fits every model's RAM; the C was judged too big for that, without trying.

- **A cell is a video byte by two lines.** A byte is six dots and two bits
  of attribute, and a ColorACE makes one colour of two lines' attributes.
  So a cell has one hue and black, and one shape (`FAM_CELL`, 6 by 2) does
  for all three kinds of monitor: another colour mode is the same scene
  drawn again, with nothing asked of the server. Over the built-in courses'
  189 views the cells change 0.07% of the pixels.
- **Patterns do what hues cannot**: each class is a hue and dots, which
  differ even where the hues are the same. Where two hues meet in a cell,
  the class with the more lit dots on a line gives it its hue, but the green
  and the sand always win: they matter most to the shot. The model is
  `server/internal/pmd85`, and `cmd/pmd85gen` writes the client's tables.
- **What moves keeps the cells' hues**; only the flag brings its own. Each
  thing is a layer that keeps the bytes under it, drawn by pairs of lines,
  so a ColorACE never shows half a cell.
- **The scene's bytes are kept** (3072 of them), so the picture comes back
  after the scorecard or a change of colours without the
  link. A longer one is drawn as it comes and asked for again with RESYNC.
  A new picture takes 860 ms (the median; 1200 at most), from the top down.
- **There is no interrupt**, so the clock is the 8253's counter, read by
  `pmd_tick`. It wraps every 32 ms: whatever takes longer calls it on the
  way, or the clock loses time. All that moves goes by the frames gone, not
  by passes. It reads the keys too, every second frame: a screen of words
  takes a quarter of a second to draw, and a short press meanwhile was lost.
- **The link is quiet while the gauge moves**, and its clocks are told of
  the time after.
- **Sound** (`sound.inc`, `tools/pmd85/mksnd.py`): the beeper is toggled by
  the CPU, which does nothing else meanwhile. So a cue is a burst a frame, 8
  ms at the most, and the game goes on between. The gauge's own clicks
  use the free 1 kHz tone the hardware can let through, which costs
  nothing. A MIF 85's SAA1099 plays the same cues and the title's tune in
  three voices. It cannot be read back, so it is looked for once, by its
  timer's interrupt. What must end in time even while a picture is drawn
  (the free tone, the MIF 85's notes) is stepped from `pmd_tick`.
- **z80asm makes up what an 8080 has not**: its `SBC HL,DE` leaves a wrong Z
  flag (`CMPHD` and `SUBHD` in `core.inc` are used).
- **Tested** on FujiNet Go PMD 85 Desktop's core, as the README says, and
  played on a real PMD 85-2A.

## The OSI Challenger 1P: a character ROM, two screens, and 1 MHz

`src/osic1p` is the shared C under cc65, with 6502 assembler where time
counts (`vfeed.s` the picture's decoder, `kb.s`, `snd.s`, `nsfast.s` the
link, `ovl.s`). The machine's layer is FujiBarrage's C1P client's.

- **There is no bitmap and no character can be redefined**, so the picture
  is the ROM's own blocks: quarters, halves and slopes for a cell of two
  pixels by two on the 24x24 screen, fills from the top or the bottom for
  a column of eight on the 48x12. That is `FAM_CARD` with cells of 2 by 2
  and of 1 by 8. The two screens are a program each on one disk; the boot
  track picks by CONFIG's setting.
- **The 630 board gives a cell one hue**, bright and dim, either way
  round. So a class is a flat fill in a hue (sky black, fairway bright
  green, rough dim green), and where two meet only one of them has its own
  colour unless they are the two halves of a hue
  (`server/internal/osi`). With no 630 the same cells are plain
  characters, and trees and water are told apart by their shape.
- **What moves is characters over the picture's cells.** Nothing is kept
  of what they cover: a cell is worked out from the picture and where the
  things are, so to move one is to show the cells it leaves and those it
  comes to.
- **Memory is the card's 24K**, so the program is a resident part and two
  overlays read from its own disk: ROOM (the title, the name, the rooms,
  the waiting room, the tune) and PLAY (the round and the scorecard, so
  the card opens in the middle of a hole with no load).
  `tools/osi/build.sh` links twice, the second time with the window sized
  to the larger one.
- **Nothing interrupts and the frame cannot be read**: the clock is the
  card's millisecond count, in 60ths. A pass that comes late is made up by
  one that does not wait.
- **The words are slow**: all of them take 90 ms, which was a hitch in
  the swing at each second of the shot clock. `hud_state()` draws only the
  clock's figures when only the clock changed, and the keyboard is read
  between rows, so a short tap is not lost under a drawing.
- **Joystick 1 is wired across the keys 4 to 7**: they are the joystick
  except where a screen has digits typed.
- **Tested** as the README says, on FujiNet Go OSI Desktop's core: the
  picture on both screens with colour and without, cell for cell; then
  live against a private `golfd`: whole rounds against a bot, beside
  another player, every screen, the link cut, stalled, the first frame
  lost, a byte garbled, and no server. Not on a real C1P yet.

## The Master System: a color a pixel, and each tile once

`src/sms` is the shared C under z88dk, for the FujiNet SMS cartridge:
Sega's mapper, 128K of ROM (a third of it used), 32K of RAM in two halves.
Its link and the text screens' ways are FujiBarrage's Master System
client's. There is no cartridge board yet: everything here is true of
FujiNet Go SMS and MAME, and nothing else.

- **No new family**: a tile's pixel has any of sixteen colors, so the
  picture is `FAM_FREE`, a color a class (`server/internal/sms`). What is
  short is tiles: 256 by 136 is 544 cells, and 310 tiles are for pictures.
- **Each tile once**: a scene is decoded eight lines at a time, each cell's
  tile is looked up by a sum of its bytes (and by all of them when the sum
  is there), and only a new one goes to the chip. The built-in courses'
  views take 135 tiles in the middle and 226 at most, turned views too.
  Four lines of ten repeat one above them: a line is kept once, with a count.
- **The old view stays up** until the new one is whole: its tiles are kept,
  the new one's go into the free ones, and the names, the sprites and their
  art change in one blank. In one change of nine the two do not fit: then
  the sprites go, and the new view is drawn over the old one from the top,
  its rows' tiles given back as they are covered.
- **The chip takes a byte every 26 cycles** while it draws, and nothing
  waits for a blank but the change itself. The rig counts every byte that
  comes sooner.
- **What moves is sprites**: the ball and its shadow, the aim mark, the
  gauge with its falling mark, the golfer, the pin. The golfer's and the
  pin's art is sent as it is wanted, with the sprites, in the blank.
- **The words round the picture** are 96 tiles of letters, made as they are
  wanted, in three inks. A text screen takes the whole chip for a font in
  six forms; the picture's tiles are in the cartridge's RAM and go back
  after it. The display comes on again in a blank.
- **The sound**: the cues are the Adam's, at this console's port. The
  title's tune has two arrangements (`tools/sms/mktune.py`): the PSG's
  three tones and noise, and the YM2413's trumpet, strings, bass and drums
  where the console has one. A 50 Hz console plays both in time.
- **The Pause button** is a non-maskable interrupt, one press and no
  release: it can only be one key, and 2 held with it is the other.
- **Tested** as the README says: 1,820 screens dot for dot on NTSC and PAL,
  300 of them in three of MAME's machines too; 363 changes, every frame
  between two views; whole rounds with every filmed screen held to the
  model, the first frame lost, a byte garbled, the link cut and stalled;
  eight players, eighteen holes' card, the name, the rooms.

## The Atari 7800: a color a pixel, shaded by the line

`src/atari7800` is the shared C under cc65, for the FujiNet 7800 cartridge:
a 128K SuperGame image with 16K of RAM and a POKEY. Its start-up, banking and
link are FujiBarrage's 7800 client's. There is no cartridge yet: everything
here is true of MAME and FujiNet Go Atari 7800, and nothing else.

- **160B**: four bits a pixel, any of twelve colors and the background on any
  of 160 by 144. The ten ground classes have a color each, so it is
  `FAM_FREE` with nothing dithered. The 320 modes have too few colors.
- **Shaded**: an interrupt every eight lines may change up to three colors
  (`Steps` in `server/internal/a78`): the sky pales to the horizon and the
  ground darkens toward the golfer. The map and a putt are flat.
- **One picture**: it takes 12K of the cartridge's RAM, so a new view is
  written over the old one from the top, and what stood on the old one is
  taken off first.
- **What moves is objects** of the same mode in the other four palettes. Two
  sets of the zones' lists: one is on show, the next is made in the other,
  and they change places in the blank. The rig holds that no byte is ever
  written to the one on show.
- **MARIA's time**: the picture takes 286 of a line's 426 cycles; with
  everything the game puts on one line it stays inside. The art is in ROM
  under holey DMA, so an object starts on any line with no copy of it.
- **An interrupt shows two lines on**: a line is read during the one before,
  and the list's interrupt comes after the last read of the zone above. So
  a handler waits for two line starts, with its values ready in registers:
  only two stores fit before the CPU stops again.
- **The words** are 320A, forty columns: a row over the picture, six under
  it, and every text screen, a paper and an ink for each row.
- **PAL's hues** are one on from NTSC's; the last is the first again. A PAL
  console plays the shot and the tune in time.
- **PAUSE and RESET** are the scorecard and ESC; the stick and its two
  buttons do the rest.
- **The sound** is the Atari 800's cues and title tune on the cartridge's
  POKEY at `$0450`.
- **Tested** as the README says: 1,820 screens dot for dot on NTSC and PAL;
  whole rounds in MAME and on FujiNet Go's core with every filmed screen
  held to the model; the first frame lost, a byte garbled, the link cut and
  stalled; the name, the rooms, the scorecard; a start from CONFIG.
