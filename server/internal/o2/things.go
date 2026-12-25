package o2

import "fujigolf/internal/proto"

// Sprite is one of the chip's four: eight rows of eight dots in one of the
// bright colours, a dot a pixel by two lines, or with Big twice that each
// way. Sprite 0 is in front.
type Sprite struct {
	On   bool
	X, Y int // the picture's pixel and row of its top left
	Big  bool
	Ink  uint8
	Bits [8]uint8 // a row's dots, the left one the low bit
}

// The sprites' numbers.
const (
	SpBall = iota
	SpMark // the aim mark; the gauge's mark; a flying ball's shadow
	SpFlag // the pin
	SpGolfer
	NSprites
)

// SeatInk is the colour of each seat's golfer and name.
var SeatInk = [proto.Seats]uint8{Red, Blue, Tan, Violet, Cyan, White, Grey, Green}

func dots(rows ...string) (out [8]uint8) {
	for row, text := range rows {
		for col, mark := range text {
			if mark == '#' {
				out[row] |= 1 << col
			}
		}
	}
	return
}

// BallShape is the ball at each size (1-3).
var BallShape = [4][8]uint8{
	{},
	dots("#"),
	dots("##", "##"),
	dots(".##.", "####", "####", ".##."),
}

var ballWide = [4]int{0, 1, 2, 4}

// Ball puts the ball down: its size (0: none) and the pixel its foot is on.
func (scr *Screen) Ball(col, row, size int) {
	bits := BallShape[size]
	high := 0
	for high < 8 && bits[high] != 0 {
		high++
	}
	scr.Sprites[SpBall] = Sprite{On: size > 0, X: col - ballWide[size]/2, Y: row - 2*high + 1, Ink: White, Bits: bits}
}

// Shadow is a flying ball's.
func (scr *Screen) Shadow(col, row int) {
	scr.Sprites[SpMark] = Sprite{On: true, X: col - 1, Y: row, Ink: Grey, Bits: dots("###")}
}

// AimShape is the aim mark: a point down at the row it slides along.
var AimShape = dots("#####", ".###.", "..#..")

// Aim puts the aim mark at quarter pixel aim of the row.
func (scr *Screen) Aim(aim, row int) {
	scr.Sprites[SpMark] = Sprite{On: true, X: aim/proto.AimQuarter - 2, Y: max(0, row-5), Ink: White, Bits: AimShape}
}

// MarkShape is the gauge's mark, a point at its right edge.
var MarkShape = dots("..#", ".##", "###", ".##", "..#")

// MarkAt puts the gauge's mark at a height of the gauge.
func (scr *Screen) MarkAt(height int) {
	scr.Sprites[SpMark] = Sprite{On: true, X: GaugeLeft + 9, Y: GaugeRow(height) - 5, Ink: White, Bits: MarkShape}
}

// Pin stands the pin with its foot on a pixel, high rows tall. A sprite is
// 16 lines, or 32 with its dots doubled: a nearer pin is no taller.
func (scr *Screen) Pin(col, row, high int) {
	if high <= 0 {
		scr.Sprites[SpFlag] = Sprite{}
		return
	}
	step := 2
	if high > 16 {
		step = 4
	}
	rows := min(8, max(3, (high+step/2)/step))
	thing := Sprite{On: true, X: col, Y: row + 1 - rows*step, Big: step == 4, Ink: Red}
	for num := 0; num < rows; num++ {
		thing.Bits[num] = 1
	}
	if rows >= 5 {
		thing.Bits[0], thing.Bits[1], thing.Bits[2] = 0x07, 0x1F, 0x07
	} else {
		thing.Bits[0], thing.Bits[1] = 0x0F, 0x0F
	}
	scr.Sprites[SpFlag] = thing
}

// The golfer, seen from behind the ball: he stands at its left, the club's
// head a pixel short of it. One doubled sprite in his seat's colour. Poses:
// address, half way back, the top, through the ball, the finish.
const GolferPoses = 5

var Golfer = [GolferPoses][8]uint8{
	dots(
		"..##....",
		"..##....",
		".####...",
		".##.#...",
		".##.#...",
		".##..#..",
		".#.#.#..",
		".#.#..##"),
	dots(
		"..##....",
		"..##....",
		"#####...",
		"##.##...",
		"..##....",
		"..##....",
		".#.#....",
		".#..#..."),
	dots(
		"##.##...",
		".####...",
		"..###...",
		"..###...",
		"..##....",
		"..##....",
		".#.#....",
		".#..#..."),
	dots(
		"..##....",
		"..##....",
		".####...",
		".##.##.#",
		".##...#.",
		"..##....",
		".#.#....",
		"#..#...."),
	dots(
		"#.##....",
		".###....",
		"..###...",
		"..##....",
		"..##....",
		"..##....",
		"..#.#...",
		".#..#..."),
}

// Stand puts the golfer beside a ball at rest.
func (scr *Screen) Stand(pose, seat, ballX, ballY int) {
	scr.Sprites[SpGolfer] = Sprite{On: true, X: ballX - 18, Y: ballY - 30, Big: true, Ink: SeatInk[seat&7], Bits: Golfer[pose]}
}

// Draw puts a sprite on a picture of `wide` by `high` pixels whose pixel 0
// is the picture's column -left and row -top.
func (thing Sprite) draw(pix []uint8, wide, high, left, top int) {
	if !thing.On {
		return
	}
	step := 1
	if thing.Big {
		step = 2
	}
	for line := 0; line < 16*step; line++ {
		for col := 0; col < 8*step; col++ {
			if thing.Bits[line/(2*step)]>>(col/step)&1 == 0 {
				continue
			}
			across, down := thing.X+col+left, thing.Y+line+top
			if across >= 0 && across < wide && down >= 0 && down < high {
				pix[down*wide+across] = thing.Ink
			}
		}
	}
}

// MapPin is how tall the pin is on a map, rows.
const MapPin = 10
