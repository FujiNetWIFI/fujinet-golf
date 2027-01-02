// Package proto is FujiNet Golf's wire format (docs/PROTOCOL.md): frame
// types, the per-client documents (STATE layout, SCENE and SCRIPT
// encodings), and the ids both sides share. CHeader writes the same
// constants as src/proto.h for the 8-bit clients.
package proto

const (
	Version     = 1
	MaxFrame    = 128          // decoded frame, type and sum included
	MaxPayload  = MaxFrame - 3 // type + 2 sum bytes
	Window      = 192          // encoded bytes in flight to one client
	Port        = 9914
	AppKey      = 0x14 // the FujiNet lobby's key for this game
	NameLen     = 8
	RoomLen     = 8
	Seats       = 8
	NoSeat      = 0xFF
	MaxHoles    = 18
	MaxW        = 640 // a client's picture, pixels
	MaxH        = 240
	MinW        = 32
	MinH        = 24
	RoomRec     = 24
	HelloLen    = 33
	HelloLenPal = 35 // a FamPal client's HELLO: two more bytes
	HelloLenTxt = 36 // the HELLO of a client that shows the commentary: one more
	TextMin     = 16 // the fewest letters a row of commentary may have
	TextMax     = 48
	CourseName  = 16
	AuthorLen   = 8
)

// HELLO (client -> server), HelloLen bytes:
//
//	0 version  1 flags  2-9 room  10-17 name
//	18-19 picture width (px, LE)  20 picture height (px)
//	21 pixel aspect (width/height, 1/64ths: 64 square)
//	22 frame rate (50/60)  23 display family (Fam*)
//	24-26 the family's three numbers (below)
//	27-28 the classes that may be a card's foreground (bit n: class n; 0 any);
//	      FamPal: the classes the first palette half can show
//	29-30 buffer for a script segment (bytes, LE)
//	31 capability flags (Cap*)  32 platform id (Plat*)
//	33-34 FamPal only: the classes the second palette half can show
//	      (a FamCard client's papers; a FamSplit client's most writes);
//	      0 for the others, when they send byte 35
//	35 the letters in a row of commentary, TextMin to TextMax (0: none)
const (
	HFlags  = 1
	HRoom   = 2
	HName   = 10
	HW      = 18
	HH      = 20
	HPar    = 21
	HHz     = 22
	HFamily = 23
	HP1     = 24
	HP2     = 25
	HP3     = 26
	HFg     = 27
	HBuf    = 29
	HCaps   = 31
	HPlat   = 32
	HFg2    = 33 // FamPal only: two more bytes (HelloLenPal in all)
	HText   = 35 // the commentary's row (HelloLenTxt in all)
)

// HELLO flags.
const HelloWatch = 1 // watch, never take a seat

// Display families (HELLO byte 23): what the picture must obey. The three
// numbers that follow mean:
//
//	FamFree  -            any class on any pixel (the client owns a fill a
//	                      class: a colour or a dither pattern)
//	FamLine  inks, gap, bands   at most `inks` classes on a row; the set
//	                      changes at most every `gap` rows, `bands` times
//	FamCell  cw, ch, -    at most two classes in a cell of cw x ch pixels
//	FamCard  cw, ch, n    the picture is cells of cw x ch pixels: each is one
//	                      class, or one of at most n two-class patterns
//	FamPal   cw, ch, -    a cell of cw x ch pixels shows the classes of one
//	                      palette half only (Apple II hi-res: a byte's seven
//	                      dots share a palette bit). HELLO names each half's
//	                      classes; a class in both is in neither's way
//	FamSplit inks, gap, bands   bands as FamLine's, and each has a column, on
//	                      a 4-pixel boundary, that splits it: `inks` inks to
//	                      its left and `inks` others to its right (the
//	                      Astrocade's colour boundary). Bytes 27-28 are not
//	                      classes here: 27 is the most writes a band may make
//	                      (a slot's ink or the split, each is one), 28 the
//	                      rows a slot must be out of the picture before its
//	                      ink is changed (so no change shows, whenever in
//	                      those rows the client makes it); bytes 33-34, if the
//	                      HELLO has them, are the most writes all the bands
//	                      after the first may make. The server puts the
//	                      pin in the picture, and gives a band the inks of
//	                      what the client draws there (Ink*)
//	FamVdc   singles, quads, bands   the Intel 8244 (Odyssey 2): the picture
//	                      is the chip's registers, not classes. The most
//	                      single characters in a view, the most quads, the
//	                      most changes down the screen; byte 27 is the most
//	                      single characters on a map
//	FamTile  block w, h, palettes   two bits a pixel, and each block's
//	                      colours from one of that many palettes of three
//	                      classes and one all of them share (the NES). Byte
//	                      27: the classes that may be the shared one
const (
	FamFree = iota
	FamLine
	FamCell
	FamCard
	FamPal
	FamSplit
	FamVdc
	FamTile
)

// A FamSplit HELLO's bytes 27-28.
const (
	SplitGrid = 4 // the split's boundary, pixels
	MaxWrites = 8 // the most a band's writes can be asked to be
)

// Inks (FamSplit): what a band's slot holds. A class, or the colour of
// something the client draws itself. The high four bits of an ink in a band
// table are its shade: which step of the client's ramp for it the band is
// on (0 where it has none).
const (
	InkWhite  = NClasses + iota // the ball, the pin's pole, the aim mark
	InkFlag                     // the pin's flag
	InkGolfer                   // the golfer: the colour of whose shot it is
	InkNone                     // nothing: the slot is not in the picture
	NInks
	InkMask = 0x0F
)

// Capability flags (HELLO byte 31).
const (
	CapExact = 1 // counts every byte the stream delivers (see docs/PROTOCOL.md)
	CapPlain = 2 // no ornament: no far treeline, no shade on crowns
	CapEdge  = 4 // one bit a pixel: a dark edge around the green, the sand and the water
)

// Platform ids (HELLO byte 32): for the logs and the lobby only.
const (
	PlatTest = iota
	PlatAtari
	PlatAtari5200
	PlatAdam
	PlatColeco
	PlatApple2
)

// (Given as numbers, not by their place: ports made side by side each add
// their own.)
const (
	PlatCoco  = 6 // the CoCo 1 and 2
	PlatCoco3 = 7 // the CoCo 3
	// the IBM PC's three programs (src/msdos)
	PlatMsdos      = 8  // CGA: four colours
	PlatMsdosJr    = 9  // the PCjr and the Tandy 1000: their sixteen
	PlatMsdosVga   = 10 // VGA and MCGA: mode 13h
	PlatIntv       = 11 // the Intellivision
	PlatH89        = 12 // the Heathkit H89: its H19 terminal's characters (src/h89)
	PlatAtari2600  = 13 // the Atari 2600, NTSC and PAL
	PlatAstrocade  = 14 // the Bally Astrocade
	PlatChannelF   = 15 // the Fairchild Channel F
	PlatStudio2    = 16 // the RCA Studio II
	PlatOsic1p     = 17 // the Ohio Scientific Challenger 1P
	PlatZXSpectrum = 18 // the ZX Spectrum, 48K to +3
	PlatOdyssey2   = 19 // the Odyssey 2 and the Videopac G7000
	PlatArcadia    = 20 // the Emerson Arcadia 2001
	PlatNes        = 21 // the NES and the Famicom
	PlatSms        = 22 // the Sega Master System
	PlatAtari7800  = 23 // the Atari 7800
	PlatApple2gs   = 24 // the Apple IIgs in Super Hi-Res (in hi-res it is PlatApple2)
	PlatPmd85      = 25 // the Tesla PMD 85
)

// Classes: what a pixel of a picture is. A client owns a fill for each.
const (
	CSky = iota
	CRough
	CFairway
	CGreen
	CSand
	CWater
	CLeaf  // a broadleaf crown, a bush, the far treeline
	CDark  // a pine, a crown's shaded side
	CTrunk // a trunk
	CCup   // the hole in the green
	NClasses
)

// Scene kinds.
const (
	SkView = iota // from behind the ball, toward the target
	SkPutt        // on the green: low behind the ball, the cup in sight
	SkMap         // the whole hole from above
)

// SCENE: a header, then a body by family.
//
//	0 sv  1 kind  2 horizon row (FF: above the picture)
//	3-4 ball x  5 ball y  (pixels; FFFF: no ball)
//	6-7 pin x  8 pin y (its foot)  9 pin height, rows (0: not in sight)
//	10 aim row (the row the aim mark slides along)
//	11-12 aim x at rest, quarter pixels
//	13-14 the aim mark's range: lowest x, quarter pixels  15-16 highest
//
// FamFree, FamCell and FamPal: rows of runs. FamLine: a band table, then rows of
// runs of slot numbers. FamCard: patterns, then the cells.
//
// Rows of runs: each byte is ink<<4 | n for a run of n pixels (1-15); n 0
// means the next byte is the run's length less 16 (16-271). A row ends when
// its pixels are full. F0|k repeats the row above k+1 times.
//
// Band table: count, then for each band its first row and one class for
// each slot.
//
// FamSplit: a band table, then rows of runs of slot numbers (a pixel left
// of its band's split is its left slot, one right of it its right). The
// table: count, then for each band its first row, a byte of two counts
// (low four bits the writes to the right's slots, high four the writes to
// the left's and the split), and the writes, the right's first: a target
// and a value. Targets 0-3 are the right's slots and 4-7 the left's, the
// value an ink; target 8 is the split, the value its column in units of
// four pixels with, in its top two bits, the slot the display's margins
// show (0 or 1). Whatever a band does not write stays as it was. The first band is
// at row 0 and writes everything; slot 0 holds InkNone there on both sides
// (the rows above the picture are the client's, and keep that slot until
// the picture has begun). The last band's row is the picture's height: it
// writes InkNone to slot 0 of each side (if they are not that already),
// which the rows below then have again.
//
// FamTile: the shared class, each palette's three classes, then a palette
// number for each block, row by row, two bits each, the leftmost block in
// the low bits (a row of blocks begins a byte); then rows of runs of slot
// numbers: 0 the shared class, 1-3 the block's palette's.
//
// Cards: count, then ch bytes a pattern (a set bit is foreground, the high
// bit leftmost). Cells, row by row: n, pattern, fg<<4|bg for n cells alike
// (pattern 0 is none: the cell is all bg).
//
// FamVdc: a byte of counts (low four bits the bands, high four the quads),
// a byte of the singles' count, then the bands, the quads and the singles.
// A band: its row (the picture is 144 rows; the first band is at
// row 0), with VdcLoad set where it loads the grid (bands' rows are even),
// then the colour register, then for a load the grid's ten columns. A quad
// is the chip's ten registers (y, x, four of pointer and control), a single
// its four (y, x, pointer, control).
const (
	VdcLoad  = 1 // in a band's row: it loads the grid
	VdcQuads = 4 // the shift of the quads' count

	SplitTarget = 8 // a FamSplit write's target: the split
	SplitMargin = 6 // ...its value's shift to the margins' slot

	SnSV       = 0
	SnKind     = 1
	SnHorizon  = 2
	SnBallX    = 3
	SnBallY    = 5
	SnPinX     = 6
	SnPinY     = 8
	SnPinH     = 9
	SnAimRow   = 10
	SnAimX     = 11
	SnAimLo    = 13
	SnAimHi    = 15
	SceneHdr   = 17
	RowRepeat  = 0xF0
	NoHorizon  = 0xFF
	NoBall     = 0xFFFF
	AimQuarter = 4 // aim x counts quarter pixels
)

// SCRIPT ops: a shot as the client plays it, a frame at a time. Positions
// are fixed point: x 16.8, y and the shadow's y 8.8; speeds 8.8 a frame.
//
//	OpEnd
//	OpSet    x(3) y(2) shadow y(2)   put the ball and its shadow
//	OpFly    n vx(2) vy(2) svy(2)    n frames: add the speeds each frame
//	OpSize   s                       the ball's size 1-3, 0 hidden; +0x80:
//	                                 no shadow
//	OpSound  id                      Snd*
//	OpWait   n                       n frames still
//	OpSwing                          the golfer swings (the client's own
//	                                 frames), then the script goes on
const (
	OpEnd = iota
	OpSet
	OpFly
	OpSize
	OpSound
	OpWait
	OpSwing
)

const SizeNoShadow = 0x80

// CS_SCRIPT flags.
const (
	SLastFrame = 1 // the segment is whole after this frame
	SLastSeg   = 2 // the script's last segment
)

// CS_SCENE flags.
const VLast = 1 // the scene is whole after this frame

// Sounds (OpSound).
const (
	SndHit = 1 + iota // a full swing meets the ball
	SndPutt
	SndBounce
	SndSand
	SndSplash
	SndTree
	SndCup
	SndRoll // the ball starts to roll
)

// Client -> server frame types.
const (
	SCHello   = 'H' // HelloLen bytes (above)
	SCRooms   = 'T' // list the rooms
	SCAct     = 'A' // seq, act, args
	SCDone    = 'D' // sid, seg, taken: played a script segment
	SCResync  = 'R' // taken, cat16, then (if sent) flags: ResyncState
	SCCredit  = 'C' // bytes taken from the receive ring so far, mod 256
	SCPing    = 'P' // keepalive
	SCBye     = 'B' // leave the room and hang up
	SCCourses = 'L' // first16: list the courses from that place in the list
)

// Server -> client frame types.
const (
	CSPatch   = 'Q' // runs of off16, len, bytes: into the STATE being built
	CSCommit  = 'C' // ack seq: the STATE being built is whole
	CSRoom    = 'T' // index, count, room record (count 0: no rooms)
	CSError   = 'E' // Err*
	CSCatalog = 'K' // off16, bytes: the CATALOG
	CSScene   = 'V' // sv, flags (V*), off16, bytes
	CSScript  = 'S' // sid, seg, flags (S*), off16, bytes
	CSCourse  = 'L' // index16, count16, course record (count 0: none)
	CSText    = 'W' // line (Text*), letters: a row of words, whole (no letters: none)
)

// The rows of words (CS_TEXT), sent to clients whose HELLO has HText.
const (
	TextTalk  = iota // the commentary
	TextWatch        // who is watching
	NTexts
)

// SC_CREDIT's second byte, if it has one.
const CreditQuiet = 1 // nothing has come for a second: what is not here by now is lost

// ResyncState, in a RESYNC's fourth byte: the STATE alone again, whole.
// The client has its scene and its script; it is one that keeps no whole
// STATE, and a screen it has just put up needs what went by before.
const ResyncState = 1

// Errors (CS_ERROR).
const (
	ErrNoRoom = 1 + iota
	ErrVersion
	ErrFull
	ErrCaps
)

// Actions (SC_ACT's act byte) and their arguments.
const (
	ActAim    = 1 + iota // x16: the aim mark, quarter pixels (the others see it move)
	ActClub              // club
	ActTurn              // dir (0 left, 1 right): turn the view
	ActSwing             // club, x16, power (0-120), snap (signed: -100..100)
	ActView              // kind (SkView or SkMap): what this client looks at
	ActSet               // setting, value: the host, in the waiting room
	ActCourse            // num16: the host picks the course
	ActStart             // the host starts the round
	ActDone              // seen the scorecard
	ActLeave             // give up the seat, keep watching
	ActSit               // a spectator takes a seat (their own again, if they had one)
)

// Phases.
const (
	PhWait = iota // the waiting room
	PhPlay        // a hole
	PhCard        // the scorecard between holes
	PhOver        // the final scorecard
)

// What a seat is doing in a hole (STATE's sub bytes).
const (
	SsWait = iota // waiting for its turn
	SsAim         // choosing the shot
	SsFly         // the shot is in the air (a SCRIPT goes with it)
	SsIn          // holed out or picked up
)

// Seat flags.
const (
	SfUsed = 1 << iota
	SfHuman
	SfConn // its player's link is up
	SfAway // a bot is playing for its player
	SfIn   // done with this hole
)

// Lies (STATE's lie byte): sim.Lie's numbers.
const (
	LieTee = iota
	LieFairway
	LieRough
	LieSand
	LieGreen
	NLies
)

// Settings (the host's, in the waiting room). Each value is an index into
// the setting's choices in the CATALOG.
const (
	SetHoles  = iota // HolesAll, HolesFront, HolesBack, HolesThree
	SetPlay          // PlayTurns, PlayTogether
	SetBots          // 0-7
	SetSkill         // SkillMixed, then a tier
	SetWind          // WindCalm, WindBreezy, WindWindy
	SetClock         // ClockOff, then 30, 45, 60, 90 seconds
	SetGimme         // GimmeOff, 2 feet, 4 feet
	SetGreens        // GreensBuilt, GreensFlat
	NSettings
)

const (
	HolesAll = iota
	HolesFront
	HolesBack
	HolesThree
)

const (
	PlayTurns = iota
	PlayTogether
)

// Messages (STATE's message byte): what the last shot came to.
const (
	MsgNone = iota
	MsgFairway
	MsgRough
	MsgSand
	MsgGreen
	MsgWater // one stroke, dropped
	MsgOut   // one stroke, played again
	MsgTree
	MsgGimme
	MsgPickUp
	MsgAce
	MsgAlbatross
	MsgEagle
	MsgBirdie
	MsgPar
	MsgBogey
	MsgDouble
	MsgHoled
	MsgClock // the clock ran out: the caddie swung
	NMessages
)

// STATE: one per client, patched as it changes.
const (
	OPhase   = 0
	OSeat    = 1  // this client's seat (NoSeat: watching)
	OHost    = 2  // the host's seat
	OHole    = 3  // the hole's number on the course, from 1
	ORoundAt = 4  // holes of the round already played
	ORoundOf = 5  // holes in the round
	OPar     = 6  // this hole's par
	OYards   = 7  // 16: its length
	OSubject = 9  // the seat whose ball the view follows (NoSeat: none, show the map)
	OSub     = 10 // what that seat is doing (Ss*)
	OTurn    = 11 // whose turn it is (NoSeat when all play at once)
	OSV      = 12 // the scene to show (0: none yet)
	OSID     = 13 // the shot in the air (0: none)
	OLie     = 14
	ODist    = 15 // 16: to the pin, yards; feet when OUnit is 1
	OUnit    = 17
	OClub    = 18
	OStroke  = 19 // the stroke the subject plays next, from 1
	OWindDir = 20 // where the wind blows toward, in 16ths of a turn clockwise from straight ahead in the view
	OWindMph = 21
	OAimX    = 22 // 16: the subject's aim mark, quarter pixels
	OPuttFt  = 24 // the putting bar's full length, feet (0: not putting)
	OFallDir = 25 // the green's fall, 16ths of a turn clockwise from straight ahead
	OFallPct = 26 // and its steepness, tenths of a per cent (0: flat)
	OClock   = 27 // seconds left to swing (FF: no clock)
	OMsg     = 28 // Msg*
	OMsgSeat = 29
	OMsgVal  = 30 // 16: yards the shot went
	OMsgN    = 32 // counts messages: a change means a new one
	OSet     = 33 // NSettings bytes
	OCourse  = 41 // 16: the course's number
	OCName   = 43 // CourseName bytes
	OCAuthor = 59 // AuthorLen bytes
	OCPar    = 67
	OCHoles  = 68
	OCatLen  = 69 // 16: the CATALOG's length
	OCatSum  = 71 // 2: its Fletcher-16
	OSeats   = 73 // Seats records of SeatRec bytes
	SeatRec  = 16
	// a seat's record
	SName    = 0  // NameLen bytes
	SFlags   = 8  // Sf*
	SStrokes = 9  // this hole
	SToPar   = 10 // signed: the round so far against par
	SThru    = 11 // holes finished
	SSub     = 12
	SMapX    = 13 // 16: its ball on the map, pixels
	SMapY    = 15
	OCardPar = OSeats + Seats*SeatRec // ORoundOf pars
	OCard    = OCardPar + MaxHoles    // Seats rows of MaxHoles strokes (0: not played)
	StateLen = OCard + Seats*MaxHoles
)

// Course record (CS_COURSE): num16, name, author, holes, par.
const CourseRec = 2 + CourseName + AuthorLen + 2
