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
| Apple II | free | HGR; colour by dither and artifact |
| ColecoVision, Adam, MSX | cell 8x1 | TMS9918 Graphics II; ColecoVision has 1K of RAM |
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
