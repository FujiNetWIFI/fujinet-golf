package zx

import (
	_ "embed"
	"strings"
)

// The golfer: three cells wide and four high. The camera always has the
// ball at the same place, so he always stands on the same cells, and his
// colours end where he does: his seat's from the cap to the belt, black
// under it. A cell he has no pixel in is left as it was.
const (
	GolferCols  = 3
	GolferRows  = 4
	GolferPoses = 5
	ShirtRows   = 2 // the rows of cells in his seat's colour
	golferWide  = GolferCols * Cell
	golferHigh  = GolferRows * Cell
	GolferBall  = 25 // the row of his art the ball's foot is on
)

//go:embed golfer.txt
var golferText string

// Golfer is his poses, a byte for eight pixels: row by row, three to a row.
var Golfer = func() (out [GolferPoses][golferHigh][GolferCols]byte) {
	row := 0
	for _, text := range strings.Split(golferText, "\n") {
		if len(text) != golferWide || strings.HasPrefix(text, "# ") {
			continue
		}
		if row == GolferPoses*golferHigh {
			panic("golfer.txt: too many rows")
		}
		for col, mark := range text {
			if mark == '#' {
				out[row/golferHigh][row%golferHigh][col/Cell] |= 0x80 >> (col % Cell)
			}
		}
		row++
	}
	if row != GolferPoses*golferHigh {
		panic("golfer.txt: too few rows")
	}
	return
}()

// Shirts is each seat's colour, the scorecard's row and the golfer's shirt.
// The second four wear the first four's in stripes: four colours show well
// on grass.
var Shirts = [4]int{Red, Blue, White, Magenta}

// Shirt is a seat's colour and whether its shirt is striped.
func Shirt(seat int) (hue int, striped bool) { return Shirts[seat&3], seat&4 != 0 }

// SeatAttr is the seat's row on a screen of words.
func SeatAttr(seat int) byte {
	hue, striped := Shirt(seat)
	switch {
	case hue == White && striped:
		return Attr(Blue, White)
	case hue == White:
		return Attr(Black, White)
	case striped:
		return Attr(Yellow, hue)
	}
	return Attr(White, hue)
}

// GolferAt is the cell his top left is in.
func GolferAt(ballX, ballY int) (col, row int) {
	return (ballX+1)>>3 - GolferCols, (ballY - GolferBall) >> 3
}

func (sq *Square) golfer(at *Things, col, row int) {
	if at.Pose < 0 {
		return
	}
	left, top := GolferAt(at.GolferX, at.GolferY)
	col, row = col-left, row-top
	if col < 0 || col >= GolferCols || row < 0 || row >= GolferRows {
		return
	}
	var art [8]byte
	any := byte(0)
	for line := range art {
		art[line] = Golfer[at.Pose][row*Cell+line][col]
		any |= art[line]
	}
	if any == 0 {
		return
	}
	ink, striped := Black, false
	if row < ShirtRows {
		ink, striped = Shirt(at.Seat)
	}
	if striped && row == ShirtRows-1 { // (his cap is whole)
		for line := range art {
			if line&3 == 3 {
				art[line] = 0
			}
		}
	}
	paper := sq.ground(ink)
	if paper == ink { // (a white shirt in a bunker)
		ink = Black
	}
	sq.Attr, sq.Bits = Attr(ink, paper), art
}
