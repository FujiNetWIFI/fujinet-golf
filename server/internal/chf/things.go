package chf

import "fujigolf/internal/proto"

// What stands and moves on the picture. The console has no sprites: these
// are pixels of the bitmap, and the client puts back what was under them.
// From the back: the pin, the golfer, the aim mark, the ball's shadow, the
// ball, the gauge.

// BallShape is the ball's width and height by its size (1 to 3).
var BallShape = [4][2]int{{0, 0}, {1, 1}, {2, 1}, {2, 2}}

// Ball draws the ball with its foot on the picture's (col, row): size 1 to
// 3, 0 hides it. shadow is its shadow's row, or -1.
func (scr *Screen) Ball(col, row, size, shadow int) {
	if shadow >= 0 && size > 0 {
		scr.dot(col, shadow, Blue)
	}
	if size < 1 || size > 3 {
		return
	}
	shape := BallShape[size]
	for down := 0; down < shape[1]; down++ {
		for across := 0; across < shape[0]; across++ {
			scr.chalk(col+across, row-down)
		}
	}
}

// AimArt is the aim mark, from the top: a blue point with the row's pale
// colour round it, so that it shows on trees, sky and ground alike.
const (
	AimW    = 5
	AimOver = 7 // in a view its tip is this many rows over the horizon
	AimOff  = 2 // putting, this many under the cup's row
)

var AimArt = [6]string{
	"ooooo",
	"obbbo",
	"obbbo",
	"obbbo",
	"ooboo",
	".obo.",
}

// Aim draws the aim mark at quarter (quarter pixels) for the aim row. In a
// view it hangs in the sky and points down at the horizon, clear of the pin
// that stands there; putting, it stands on its head under the cup.
func (scr *Screen) Aim(quarter, row int) {
	foot, step := max(row-AimOver, len(AimArt)-1), -1
	if scr.Kind == proto.SkPutt {
		foot, step = row+AimOff, 1
	}
	for up := range AimArt {
		for across, mark := range AimArt[len(AimArt)-1-up] {
			value := uint8(Pale)
			switch mark {
			case 'b':
				value = Blue
			case '.':
				continue
			}
			scr.dot(quarter/4-AimW/2+across, foot+up*step, value)
		}
	}
}

// FlagShape is the flag of a pin `tall` rows high: its rows and its width.
func FlagShape(tall int) (rows, wide int) {
	rows = min(max(tall/3, 1), 5)
	return rows, min(rows+2, 7)
}

// Pin draws the pin with its foot on (col, row), tall rows high: a pole and
// a flag at its top, both red, which nothing behind a pin is. tall 0: none.
func (scr *Screen) Pin(col, row, tall int) {
	if tall <= 0 {
		return
	}
	for up := 0; up < tall; up++ {
		scr.dot(col, row-up, Red)
	}
	rows, wide := FlagShape(tall)
	for down := 0; down < rows; down++ {
		for across := 1; across <= wide-down*wide/(rows+1); across++ {
			scr.dot(col+across, row-tall+1+down, Red)
		}
	}
}

// Shirt is what a seat's golfer wears: his shirt's two values, by turns
// down its rows, and his trousers'. Only blue and red stand out on both the
// rough and the fairway, so the seats are told apart by stripes as well.
type Shirt struct{ One, Two, Legs uint8 }

// Seat is each seat's golfer.
var Seat = [8]Shirt{
	{Red, Red, Blue}, {Blue, Blue, Red}, {Red, Pale, Blue}, {Blue, Pale, Red},
	{Red, Blue, Blue}, {Red, Red, Red}, {Blue, Blue, Blue}, {Red, Blue, Red},
}

// SeatInk is the ink of a seat's name on light grey.
func SeatInk(seat int) uint8 { return Seat[seat&7].One }

// GolferAt is where the golfer stands for a ball on (ballX, ballY): his
// left column and his top row.
func GolferAt(ballX, ballY int) (left, top int) { return ballX - GolferW, ballY - GolferRows + 1 }

// Golfer draws the golfer in a pose beside a ball on (ballX, ballY), in a
// seat's clothes. A pose of -1: nobody.
func (scr *Screen) Golfer(pose, ballX, ballY, seat int) {
	if pose < 0 {
		return
	}
	left, top := GolferAt(ballX, ballY)
	wear := Seat[seat&7]
	for row, text := range golferArt[pose] {
		for col, mark := range text {
			value := wear.One
			switch mark {
			case 's':
				if row&1 != 0 {
					value = wear.Two
				}
			case 't':
				value = wear.Legs
			case 'h', 'k': // his cap, his shoes, the club
				value = Blue
			case 'f': // his face and hands
				value = Red
			default:
				continue
			}
			scr.dot(left+col, top+row, value)
		}
	}
}
