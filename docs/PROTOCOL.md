# FujiNet Golf stream protocol (version 1)

One TCP connection per client: FujiNet netstream on the Atari, a socket
elsewhere. The constants are in `server/internal/proto/`; `make proto` writes
them as `src/proto.h`. Multi-byte numbers are little-endian.

The server owns the whole game. The world is flat and measured in yards; the
ball, the rules and the bots are all there. Each client says what its screen
is (its HELLO), and the server sends it everything **already drawn for that
screen**: the picture of the hole as rows of pixels it can show, and each
shot's flight in its own pixels and frames. A client never asks what the
ground is or where the ball went; it draws what it is told, so every screen
agrees on every stroke, whatever its resolution or colours.

## Framing

Every frame is COBS-encoded and ends in a `0` byte. Decoded, a frame is

    type, payload..., sum1, sum2

`sum1`/`sum2` are Fletcher-16 (mod 255) over type and payload. A decoded
frame is at most 128 bytes, so a payload is at most 125. A receiver that
loses or garbles a byte drops that frame and finds the next at the next `0`.

## Flow control

The server keeps at most 192 encoded bytes in flight to a client. The client
reports how many bytes it has taken from its receive ring, mod 256 (`C`), at
least every 48 bytes. A client that is behind gets nothing new built for it.

A client that counts every byte the stream delivers says so (`CAP_EXACT`):
its `D` and `R` then move only the count of bytes taken. Without it, a `D`
or an `R` says "nothing is on its way to me": only right for a client that
stops its link while it plays.

A byte lost on the way is counted by the server and never by the client, so
the window would stay that much smaller for good. A client that has heard
nothing for a second says so with a quiet credit; if the server has sent
nothing for half a second either, it takes the client's count for its own.

## Client → server

| type | payload | meaning |
|---|---|---|
| `H` | 33 bytes, below (35 for a palette family, a card family that names its cards' backgrounds, or a split family that limits its writes; 36 for a client that shows the server's words) | hello: sit down in a room (or watch) |
| `T` | (1: dev rooms too) | list the rooms |
| `L` | first16 | list the courses, eight from that place in the list |
| `A` | seq, act, args | an action (`ACT_*`); seq is never 0, a repeated seq is acknowledged and not applied again |
| `D` | sid, seg, taken | segment `seg` of shot `sid` has been played |
| `R` | taken, cat16[, flags] | resync: send the state, the scene and the script again, whole (cat16: catalog bytes held). flags 1 (`RESYNC_STATE`): the STATE alone; nothing was lost, the client keeps no whole STATE and a new screen of its needs it |
| `C` | taken (, 1) | credit. With a second byte of 1 it is a quiet credit: nothing has come for a second |
| `P` | — | keepalive (answered with a commit) |
| `B` | — | leave and hang up |

### HELLO

| byte | |
|---|---|
| 0 | version (1) |
| 1 | flags: 1 watch only |
| 2-9 | room id, NUL padded |
| 10-17 | name, NUL padded |
| 18-19 | picture width, pixels (32-640) |
| 20 | picture height, pixels (24-240) |
| 21 | pixel aspect, width/height in 64ths (64: square; Atari mode E is 109) |
| 22 | frame rate: 50 or 60 |
| 23 | display family (below) |
| 24-26 | the family's three numbers |
| 27-28 | card family: the classes that may be a card's foreground, a bit each (0: any); palette family: the classes the first half can show; split family: byte 27 the most writes a band may make, byte 28 the rows a slot rests before it is written; tile family: the classes the shared one may be, a bit each (0: any) |
| 29-30 | script buffer, bytes (64 or more) |
| 31 | capabilities: 1 `CAP_EXACT`, 2 `CAP_PLAIN` (no ornament: no far treeline, no shaded crowns), 4 `CAP_EDGE` (a dark line around the green, the sand and the water, on the rough and the fairway beside them: for one bit a pixel, where patterns alone do not tell them apart) |
| 32 | platform id (for the logs) |
| 33-34 | palette family: the classes the second half can show, a bit each; card family, when sent and not 0: the classes that may be a card's background; split family, when sent and not 0: the most writes all the bands after the first may make; otherwise 0 |
| 35 | letters in the client's row of words, 16-48 (0, or not sent: it shows none, and gets no `W`). Fewer than 16 is none |

### Display families

What the picture must obey. The server fits every picture to it before
sending: classes that cannot be shown become their nearest that can.

| family | numbers | the picture |
|---|---|---|
| `FAM_FREE` 0 | — | any class on any pixel. The client owns a fill for each class: a colour, or a dither pattern on a one-bit screen |
| `FAM_LINE` 1 | inks, gap, bands | at most `inks` classes on a row; the set changes at most every `gap` rows and `bands` times (ANTIC with display list interrupts; the 2600's playfield). With two inks (the Atari 2600) the map stands upright, the tee at the bottom, and is stretched across the picture; what is outside the hole is the rough, and a row that would hold a third class keeps one of them, in turn with the rows about it, so that each still shows |
| `FAM_CELL` 2 | cell width, height | at most two classes in each cell (attribute screens) |
| `FAM_CARD` 3 | cell width (1 to 8; the other families' start at 2), height, cards | no bitmap: each cell is one class, or one of at most `cards` two-class patterns the server defines for this picture (Intellivision). Patterns shared wherever two cells match; when there are still too many, the most alike are merged. A client whose cards can only be some classes on some others names both in HELLO (the Heathkit H89: its terminal's block characters are white on black, so its white classes are the foregrounds and its black ones the backgrounds). The classes of each of the two masks then count as one where a cell is weighed; a cell whose heaviest two are a foreground and a background is a card, any other cell is all its heaviest class; and on the map what is outside the hole is the sky, not the dark |
| `FAM_PAL` 4 | cell width, height | a cell shows the classes of one palette half only (Apple II hi-res: a byte is seven dots and one palette bit, so blue and green cannot share it). HELLO names each half's classes; a class in both (black, white) sits beside either. Where a cell held classes of both halves, the half that weighs more keeps it and the other's pixels are an outline: the darkest class both halves show |
| `FAM_SPLIT` 5 | inks, gap, bands | bands as a line family's, and in each a column on a 4-pixel boundary that splits it: `inks` inks to its left and `inks` others to its right (the Astrocade's colour boundary, and its eight colour registers written by a line interrupt). A register is written while the display goes by, and no write falls exactly between two rows; so a slot is written (its ink, or only its ink's shade) only after nothing on its side has been drawn in it for the rows of rest the client asks for, and the split moves only across pixels both sides show in one colour: whenever in those rows a write comes, nothing changes that can be seen. What a slot showed in those rows, if it had to be taken all the same, is drawn in another's ink there. An ink has the same slot on both sides wherever it can. The client has no sprites: the server puts the pin in the picture, and gives the bands the inks of what the client draws on it (below) |
| `FAM_VDC` 6 | characters in a view, quads, bands (byte 27: characters on a map) | the Intel 8244 (Magnavox Odyssey 2, Philips Videopac), which has no bitmap and no characters of its own: the picture is a background and a grid of 10 by 6 cells whose colours change down the screen, the grid itself loaded again up to three times on the way, and characters of the font in the chip. Always 160 x 144. The server does all the fitting and sends the chip's registers, not classes; how far apart two changes are and what each class is drawn as are `server/internal/o2`'s |
| `FAM_TILE` 7 | block width, height, palettes | a bitmap of two bits a pixel; each block takes three classes from one of at most `palettes` palettes, and every palette shares a fourth class (the NES: blocks of 16 by 16, four palettes). The server chooses the palettes, the shared class and each block's palette for this picture. HELLO's bytes 27-28 say which classes the shared one may be |

### Actions

| act | args | when |
|---|---|---|
| `ACT_AIM` 1 | x16 | your shot: the aim mark's place, quarter pixels (the others see it move) |
| `ACT_CLUB` 2 | club | your shot: the club in hand |
| `ACT_TURN` 3 | dir (0 left, 1 right) | your shot: turn the view; a new scene follows |
| `ACT_SWING` 4 | club, x16, power, snap, sv | swing: the aim mark's place, power 0-120 (over 100 is an overswing), snap -100..100 (the timing mistake: early hooks, late slices), and the scene it was aimed in. A swing aimed in a scene the client no longer has is not played |
| `ACT_VIEW` 5 | kind | look at the map (`SK_MAP`) or back at the hole (`SK_VIEW`): this client only |
| `ACT_SET` 6 | setting, value | the host, in the waiting room |
| `ACT_COURSE` 7 | num16 | the host picks the course by its number |
| `ACT_START` 8 | — | the host starts the round |
| `ACT_DONE` 9 | — | seen the scorecard |
| `ACT_LEAVE` 10 | — | stand up: give up the seat (in a round a bot keeps its card), keep watching |
| `ACT_SIT` 11 | — | sit down: the seat it gave up, a free one, or a bot's with its card. The next STATE says which; if there was none it is still watching, and the `TEXT_WATCH` words say so |

## Server → client

| type | payload | meaning |
|---|---|---|
| `Q` | runs of off16, len, bytes | into the STATE being built |
| `C` | ack seq | the STATE being built is whole: it becomes the STATE |
| `T` | index, count, record[24] | a room (count 0: none) |
| `L` | index16, count16, record[28] | a course (no record: the list ends before `index`) |
| `E` | code | `ERR_NO_ROOM`, `ERR_VERSION`, `ERR_FULL`, `ERR_CAPS` |
| `K` | off16, bytes | the CATALOG |
| `V` | sv, flags, off16, bytes | the SCENE (flags 1: whole after this frame) |
| `W` | row, letters | a row of words, whole, new (no letters: clear it). Row 0 `TEXT_TALK` is the commentary, 1 `TEXT_WATCH` who is watching. Never longer than HELLO asked; `A-Z 0-9 , . : ' + -` and the space |
| `S` | sid, seg, flags, off16, bytes | a SCRIPT segment (flags 1: the segment is whole; 2: the script's last) |

Room record: id[8], name[12], people seated, seats (8), phase, hole.
Course record: num16, name[16], author[8], holes, par.

## The client's documents

### CATALOG

Sent once after HELLO, in `K` frames: the words and numbers every client
shows, so they are the server's to change. STATE says its length and
Fletcher-16.

    version
    clubs:    n, then carry16 (yards at full power) and a name each
    lies:     n names (tee, fairway, rough, sand, green)
    tiers:    n names (the bots' skill)
    settings: n, then a label, a count and that many choices each
    messages: n names (MSG_*)

A name is its length, then its letters. A setting's value is an index into
its choices.

### STATE

363 bytes, patched as it changes (`Q` then `C`). The layout is proto.h's
`O_*`. In short: the phase (waiting room, a hole, the scorecard, the final
scorecard); the hole, its par and length; whose ball the view follows (the
subject) and what that seat is doing; the scene to show (`O_SV`) and the shot
in the air (`O_SID`); the lie, the distance to the pin (yards, or feet on
the green), the club, the stroke; the wind relative to the view; where the
subject's aim mark is; the putting bar's length in feet; the green's fall;
the shot clock; the last message; the settings and the course; eight seat
records (name, flags, strokes, score against par, holes done, its ball on
the map); the pars and every seat's strokes on every hole.

### SCENE

The picture: what the client shows of the hole. `O_SV` in STATE names the
scene to show; a `V` frame at offset 0 starts a new one (whatever was
arriving is dropped). A client that turns its view, asks for the map, or
whose subject moves gets a new scene.

Header (17 bytes):

| byte | |
|---|---|
| 0 | sv |
| 1 | kind: `SK_VIEW` behind the ball, `SK_PUTT` on the green, `SK_MAP` from above |
| 2 | the horizon's row (255: above the picture) |
| 3-5 | the ball at rest: x16, y (x 65535: none) |
| 6-9 | the pin: x16, y of its foot, its height in rows (0: not in sight) |
| 10 | the row the aim mark slides along |
| 11-12 | the aim mark at rest (the caddie's line), quarter pixels |
| 13-16 | the aim mark's lowest and highest x, quarter pixels |

Body, by family:

- **Free, cell, palette:** rows of runs of classes.
- **Line:** a band table (count; then for each band its first row and one
  class for each ink slot), then rows of runs of slot numbers.
- **Tile:** the shared class; each palette's three classes; a palette
  number for each block, two bits each, row by row, a row's first block in
  its first byte's low bits; then rows of runs of slot numbers (0 the shared
  class, 1-3 the block's palette's).
- **Split:** a band table, then rows of runs of slot numbers (a pixel left
  of its band's split is one of the left's slots, right of it one of the
  right's). The table: a count, then for each band its first row, a byte
  of two counts (low four bits the writes to the right's slots, high four
  the writes to the left's and to the split), and the writes, the right's
  first: a target and a value. Targets 0-3 are the right's slots and 4-7
  the left's, the value an ink; target 8 is the split, the value its
  column in units of four pixels with, in its top two bits, the slot the
  display's margins show (0 or 1). What a band does not write stays as it
  was. The first band is at row 0 and writes all nine; slot 0 holds
  `SPLIT_NONE` in it on both sides (the rows over the picture are the
  client's, and keep that slot until the picture has begun). The last
  band's row is the picture's height: it writes `SPLIT_NONE` to slot 0 of
  each side again, for the rows under the picture.
- **8244:** a byte of counts (low four bits the bands, high four the quads),
  a byte with the count of single characters, then the bands, the quads and
  the characters. A band: its row, always even, with bit 0 (`VDC_LOAD`) set
  where it loads the grid; the colour register (`$A3`); and for a load the
  grid's ten columns (`$E0`-`$E9`). The first is at row 0 and is a load. A
  load further down shows no grid for four lines. Two changes are at least
  four lines apart, eight after a load. A quad is its ten registers: y, x,
  then pointer and control four times. A character is its four. Places are
  the chip's: the picture's row 0 is line 24, its column 0 is x 8.

  An ink is a class, or 10 white (the ball, the pin's pole, the aim mark),
  11 the pin's flag, 12 the golfer (the colour of whose shot it is), 13
  nothing. Its high four bits are its shade: which step of the client's
  ramp for the class the band is on (the server knows a client's ramps by
  its platform id; 0 where it has none). A slot may hold the same ink as
  another, with an older shade: nothing is drawn in it then.
- **Card:** a count and that many patterns (a cell's height in bytes each,
  a set bit foreground, the high bit leftmost); then the cells, row by row,
  as `n, pattern, fg<<4|bg` for n cells alike (pattern 0: all bg).

Rows of runs: each byte is `ink<<4 | n` for a run of n pixels (1-15); n 0
means the next byte is the run's length less 16 (16-271). A row ends when
its pixels are full. `F0|k` repeats the row above k+1 times.

Classes: 0 sky, 1 rough, 2 fairway, 3 green, 4 sand, 5 water, 6 leaf, 7
dark (pines, shade, beyond the bounds on the map), 8 trunk, 9 cup.

The pin, the ball, the golfer and the aim mark are the client's own to draw
(sprites, or pens on a bitmap), from the header and the script.

### SCRIPT

A shot as its watchers play it, a frame at a time, in the scene it was
struck in. Segments fit the client's buffer; each ends in `OP_END`, and the
client answers each with `D` before the next comes. Positions are fixed
point: x 16.8, y and the shadow's y 8.8; speeds are 8.8 a frame.

| op | args | |
|---|---|---|
| `OP_END` 0 | | the segment is over |
| `OP_SET` 1 | x(3) y(2) shadow y(2) | put the ball and its shadow |
| `OP_FLY` 2 | n, vx(2), vy(2), svy(2) | n frames: add the speeds each frame |
| `OP_SIZE` 3 | s | the ball's size 1-3, 0 hidden (behind a tree, off the picture); +128: no shadow |
| `OP_SOUND` 4 | id | `SND_*` |
| `OP_WAIT` 5 | n | n frames still |
| `OP_SWING` 6 | | the golfer swings (the client's own frames), then the script goes on |

The server holds every frame of the fitted script within a pixel of the true
flight (`server/internal/project/project_test.go`), and never moves the
ball's numbers off the picture.

## The swing

The client runs the gauge and the server never sees it move: FIRE starts it
rising, FIRE again takes the power, a mark falls back to the line, and a
third FIRE on the line strikes the ball. It is timed in sixtieths of a
second on every machine. The gauge's height is the square root of the
power (a tick every 10%, nearer together toward the top), with an overswing
zone above 100% and a zone under the line where the mark is caught late.

## Turns

By default strict turns: those yet to tee off, then the ball farthest from
the hole. Everyone sees the shooter's scene and the shot's script, and the
shot is over when everyone has played it (or a few seconds past its flight).
With PLAY set to ALL AT ONCE, each seat plays its own ball in its own scene
and the hole ends when everyone is in; a seat that is in sees the map.
