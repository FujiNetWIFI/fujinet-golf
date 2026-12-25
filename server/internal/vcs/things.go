package vcs

import (
	"fujigolf/internal/intv"
	"fujigolf/internal/proto"
)

// Thing is what a player or a missile draws over the picture: where its
// left pixel is (a colour clock), how wide a bit of it is, and for each
// row its bits and its colour. The TIA has two players of eight bits and
// two missiles of one; a thing of sixteen bits is the two players side by
// side.
type Thing struct {
	Left int          // the colour clock of its left pixel
	Wide int          // colour clocks a bit (0: nothing shows)
	Span int          // bits: 8 a player, 16 two players, 1 a missile
	Bits [PicH]uint16 // a row's bits, the span's high bit leftmost
	Hue  [PicH]uint8  // a row's colour, an NTSC value
}

func (thing *Thing) rows(first, last int, bits uint16, hue uint8) {
	for row := max(first, 0); row <= last && row < PicH; row++ {
		thing.Bits[row], thing.Hue[row] = bits, hue
	}
}

// Screen is what the console shows: the picture's rows as the planes hold
// them, what stands and moves on them, and the two rows of words.
//
// What the TIA has for them: the pole is one missile, on wherever a row's
// PoleBit is set; the flag is player 1, and the gauge while it shows; the
// other missile is the aim mark, the ball in flight and the gauge's mark;
// the golfer is player 0, or both players in the third zone.
type Screen struct {
	Tele int
	Rows [PicH][RowBytes]byte

	PoleLeft, PoleWide int // the pole's missile (PoleWide 0: none)
	Flag               Thing
	Gauge              Thing
	Dot                Thing // the aim mark, the ball in flight, the gauge's mark
	Golfer             Thing
	Rest               Thing // the ball at rest
	Words              [WordRows]Words
}

// NewScreen is a black screen.
func NewScreen(tele int) *Screen {
	scr := &Screen{Tele: tele}
	for row := range scr.Words {
		scr.Words[row] = Words{Ink: White}
		for col := range scr.Words[row].Text {
			scr.Words[row].Text[col] = ' '
		}
	}
	return scr
}

// Picture puts a scene on the screen: its rows (slot and bands as Rows
// takes them), its pin, and its ball at rest (ballX negative: none).
func (scr *Screen) Picture(slot []uint8, bands []Band, pinX, pinY, pinTall, ballX, ballY int) error {
	rows, err := Rows(slot, bands, scr.Tele)
	if err != nil {
		return err
	}
	scr.Rows = rows
	scr.Pin(pinX, pinY, pinTall)
	scr.Ball(-1, 0, 0)
	scr.AtRest(ballX >= 0 && ballY == RestRow, White)
	return nil
}

// Clock is the colour clock a thing standing on playfield pixel col is
// drawn from: a little in from the pixel's left edge.
func Clock(col int) int { return col*PixClocks + 1 }

// FlagBits is the flag's row: seven pixels from the pole.
const FlagBits = 0xFE

// A far pin's flag is FlagFar rows, a near one's FlagNear: the kernel
// reads a flag from a strip of that many rows.
const (
	FlagFar  = 2
	FlagNear = 5
)

// NearTall: a pin this many rows tall, or more, is a near one.
const NearTall = 15

// PinShape is a pin `tall` rows high whose foot is on row posY: its top
// row, how many colour clocks wide a bit of its flag is and its pole is
// (a near pin's are two: its player and its missile are doubled), and its
// flag's rows.
func PinShape(posY, tall int) (top, wide, flagRows int) {
	tall = min(tall, posY+1)
	wide, flagRows = 1, FlagFar
	if tall >= NearTall {
		wide, flagRows = 2, FlagNear
	}
	return posY + 1 - tall, wide, flagRows
}

// Pin puts the pin with its foot on playfield pixel (posX, posY), tall
// rows high: a pole with a flag at its top, both the flag's red (the pole
// is the flag's player's missile). tall 0: none. The pole is written into
// the rows' bytes.
func (scr *Screen) Pin(posX, posY, tall int) {
	for row := range scr.Rows {
		scr.Rows[row][RowLeft0] &^= PoleBit
	}
	scr.Flag, scr.PoleWide = Thing{}, 0
	if tall <= 0 || posY >= PicH {
		return
	}
	top, wide, flagRows := PinShape(posY, tall)
	for row := top; row <= posY; row++ {
		scr.Rows[row][RowLeft0] |= PoleBit
	}
	scr.PoleLeft, scr.PoleWide = Clock(posX), wide
	scr.Flag = Thing{Left: Clock(posX), Wide: wide, Span: 8}
	scr.Flag.rows(top, top+flagRows-1, FlagBits, FlagRed)
}

// BallWide is the ball in flight at size 1 to 3: its width in colour
// clocks. It is one row high.
func BallWide(size int) int { return []int{0, 1, 2, 4}[size] }

// Ball puts the ball in flight on row posY, its left edge on colour clock
// left: size 1 (far) to 3; 0 or a row off the picture hides it. It is the
// missile the aim mark is.
func (scr *Screen) Ball(left, posY, size int) {
	scr.Dot = Thing{}
	if size < 1 || size > 3 || posY < 0 || posY >= PicH || left < 0 {
		return
	}
	scr.Dot = Thing{Left: left, Wide: BallWide(size), Span: 1}
	scr.Dot.rows(posY, posY, 1, White)
}

// AtRest puts the ball at rest in its place, in a colour; show false:
// none.
func (scr *Screen) AtRest(show bool, hue uint8) {
	scr.Rest = Thing{}
	if !show {
		return
	}
	scr.Rest = Thing{Left: RestLeft, Wide: 2, Span: 1}
	scr.Rest.rows(RestRow, RestRow, 1, hue)
}

// AimRows is how many rows high the aim mark is.
const AimRows = 3

// Aim puts the aim mark on colour clock `clock` (the protocol's quarter
// pixels are colour clocks here), standing on row; a row of -1 hides it.
// It is white, and black over a green (onGreen), where all behind it is
// light.
func (scr *Screen) Aim(clock, row int, onGreen bool) {
	scr.Dot = Thing{}
	if row < 0 {
		return
	}
	hue := uint8(White)
	if onGreen {
		hue = Black
	}
	scr.Dot = Thing{Left: min(clock, Clocks-2), Wide: 2, Span: 1}
	scr.Dot.rows(max(row-AimRows+1, 0), row, 1, hue)
}

// The golfer is both players side by side: sixteen pixels of one colour
// clock, the Intellivision's own drawings (a pixel is the same shape
// there).

// GolferRows is the golfer's height, and GolferFeet the row of his feet:
// the ball's row.
const (
	GolferRows = intv.GolferRows
	GolferFeet = intv.GolferFeet
)

// GolferBits is a pose's rows: sixteen bits, the high bit leftmost.
func GolferBits(pose int) [GolferRows]uint16 { return intv.Golfer(pose) }

// The ball at rest and the golfer beside it are always in one place: the
// projector puts the ball at rest on the picture's middle, between its
// pixels 19 and 20 (the tests hold it to that), which is colour clock 80,
// and the kernel sets both players down at fixed clocks as it enters the
// third zone. The ball is two clocks wide: 79 and 80.
const (
	RestRow    = 71              // the ball at rest's row
	GolferLeft = 65              // the golfer's left colour clock
	RestLeft   = GolferLeft + 14 // the ball's: the golfer's right half's last two pixels (its player draws it)
	GolferTop  = RestRow - GolferFeet
)

// FlightLeft is the left colour clock of the ball in flight: posX is the
// script's x in 256ths of a playfield pixel, and the ball stands with its
// middle there, as the ball at rest does.
func FlightLeft(posX, size int) int {
	left := posX*PixClocks>>8 - BallWide(size)/2
	return max(0, min(left, Clocks-BallWide(size)))
}

// Stand puts the golfer in a pose beside the ball at rest, in a seat's
// colour. A pose of -1 takes him away. Both players are his in the third
// zone, so the ball at rest takes his colour there; struck (poses 3 and 4)
// it is gone from his picture.
func (scr *Screen) Stand(pose, seat int) {
	scr.Golfer = Thing{}
	if pose < 0 {
		return
	}
	scr.Golfer = Thing{Left: GolferLeft, Wide: 1, Span: 16}
	for row, line := range GolferBits(pose) {
		scr.Golfer.Bits[GolferTop+row], scr.Golfer.Hue[GolferTop+row] = line, Seat[seat%proto.Seats]
	}
	if scr.Rest.Wide != 0 {
		scr.Rest.Hue[RestRow] = Seat[seat%proto.Seats]
		if pose >= GolferStruck {
			scr.Rest = Thing{}
		}
	}
}

// GolferStruck is the first pose in which the ball has left its place.
const GolferStruck = 3
