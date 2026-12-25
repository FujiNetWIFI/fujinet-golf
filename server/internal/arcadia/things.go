package arcadia

import "fujigolf/internal/proto"

// What stands and moves on the picture: sprites, and black or yellow blocks
// put over its cells, which the client puts back.

// BallArt is the ball by its size (1 to 3), a dot 1.7 lines wide.
var BallArt = [4][8]uint8{
	{},
	{0x80, 0x80},
	{0xE0, 0xE0, 0xE0, 0xE0},
	{0x60, 0xF0, 0xF0, 0xF0, 0x60},
}

// BallShape is each size's width in dots and height in lines.
var BallShape = [4][2]int{{0, 0}, {1, 2}, {3, 4}, {4, 5}}

// SetBall puts the ball with its foot on the picture's block (col, row),
// size 1 to 3 (0 hides it), and its shadow on row `shadow` (-1: none).
func (scr *Screen) SetBall(col, row, size, shadow int) {
	if size < 1 || size > 3 {
		scr.Sprites[Ball].On = false
		return
	}
	shape := BallShape[size]
	scr.Sprites[Ball] = Sprite{On: true, Left: Dot(col), Top: row*4 + 4 - shape[1], Tint: White, Art: BallArt[size]}
	if shadow >= 0 {
		scr.Sprites[Mark] = Sprite{On: true, Left: Dot(col), Top: shadow*4 + 2, Tint: Black, Art: [8]uint8{0xE0, 0xE0}}
	}
}

// The aim mark: a point down at the horizon, hung over it clear of the
// pin; putting, a point up under the cup.
var (
	AimDown = [8]uint8{0xFE, 0xFE, 0x7C, 0x7C, 0x38, 0x38, 0x10, 0x10}
	AimUp   = [8]uint8{0x10, 0x10, 0x38, 0x38, 0x7C, 0x7C, 0xFE, 0xFE}
)

const (
	AimOver = 26 // in a view its tip is this many lines over the aim row
	AimOff  = 8  // putting, this many under it
	AimMid  = 3  // its middle dot
)

// Aim puts the aim mark at quarter (quarter blocks) for the aim row.
func (scr *Screen) Aim(quarter, row int) {
	mark := Sprite{On: true, Left: quarter*2/3 - AimMid, Top: max(0, row*4-AimOver-8), Tint: Magenta, Art: AimDown}
	if scr.Kind == proto.SkPutt {
		mark.Top, mark.Art = row*4+AimOff, AimUp
	}
	scr.Sprites[Mark] = mark
}

// FlagArt is the flag by its rows' shape: the pole's first dots are its left
// column. A pin of FlagRows rows or fewer is all in the sprite; a taller
// one goes on under it in yellow blocks.
const FlagRows = 4

// FlagArt is the flag's sprite, tall, for a pin `tall` rows high.
func FlagArt(tall int) (art [8]uint8) {
	cloth := min(max(tall, 1), 4) // rows of the sprite: a row of blocks is two
	for row := range art {
		if row < 2*tall {
			art[row] = 0x80
		}
		if row < cloth {
			art[row] = [5][4]uint8{{}, {0xC0}, {0xE0, 0xC0}, {0xF8, 0xF0, 0xC0}, {0xFC, 0xFF, 0xFC, 0xE0}}[cloth][row]
		}
	}
	return art
}

// Pin puts the pin with its foot on the block (col, row), tall rows high.
func (scr *Screen) Pin(col, row, tall int) {
	if tall <= 0 {
		return
	}
	scr.Sprites[Flag] = Sprite{On: true, Tall: true, Left: Dot(col), Top: (row - tall + 1) * 4, Tint: Red, Art: FlagArt(tall)}
	for up := 0; up < tall-FlagRows; up++ {
		scr.Block(col, row-up, true)
	}
}

// ShirtOf is a seat's shirt: its colour, and whether it is striped.
type ShirtOf struct {
	Tint    uint8
	Striped bool
}

// Seat is each seat's shirt. Black shows through the stripes.
var Seat = [8]ShirtOf{
	{White, false}, {Red, false}, {Yellow, false}, {Magenta, false},
	{Cyan, false}, {BlueTint, false}, {White, true}, {Yellow, true},
}

// The golfer stands to the ball's left, in black blocks with the shirt a
// sprite over them, and faces right. Original art; s is under the shirt.
const (
	GolferW     = 12
	GolferRows  = 14
	GolferPoses = 5
	ShirtRow    = 3 // the shirt's first row
	ShirtLeft   = 3 // ...and its first column
)

var golferArt = [GolferPoses][GolferRows]string{
	{ // 0 address
		"...###......",
		"...####.....",
		"...###......",
		"...sss......",
		"...sss#.....",
		"...sss##....",
		"...sss.##...",
		"...###..#...",
		"...###..#...",
		"...####..#..",
		"...#..#..#..",
		"...#..#..#..",
		"...#..#...#.",
		"...##.##..##",
	},
	{ // 1 half way back
		"...###......",
		"...####.....",
		"...###......",
		"#..sss......",
		".#.sss......",
		"..#sss......",
		"..##ss......",
		"...###......",
		"...###......",
		"...####.....",
		"...#..#.....",
		"...#..#.....",
		"...#..##....",
		"...##..##...",
	},
	{ // 2 the top of the swing
		"...###..##..",
		".######.#...",
		".######.....",
		"..#sss......",
		"...sss......",
		"...sss......",
		"...sss......",
		"...###......",
		"...###......",
		"...####.....",
		"...#..#.....",
		"...#..#.....",
		"...#..##....",
		"...##..##...",
	},
	{ // 3 through the ball
		"...###......",
		"...####.....",
		"...###......",
		"...sss......",
		"...sss#.....",
		"...sss###...",
		"...sss..##..",
		"...###....#.",
		"...###.....#",
		"...####.....",
		"...#..#.....",
		"..##..#.....",
		"..#...#.....",
		"..##..##....",
	},
	{ // 4 the finish
		"#..###......",
		".#.####.....",
		"..#####.....",
		"...sss##....",
		"...sss#.....",
		"...sss......",
		"...sss......",
		"...###......",
		"...###......",
		"....###.....",
		"....#.#.....",
		"...#..#.....",
		"..##..#.....",
		"..#...##....",
	},
}

// GolferPose is a pose's rows, for the client's tables.
func GolferPose(pose int) [GolferRows]string { return golferArt[pose] }

// GolferAt is where the golfer stands for a ball at rest: his left column
// and his top row. He keeps to whole cells across, so that his cells are
// the same ones in every pose and place.
func GolferAt(ballX, ballY int) (left, top int) {
	return (ballX - GolferW) / CellW * CellW, max(0, min(PicH-GolferRows, ballY-GolferRows+1))
}

// Golfer puts him beside a ball at rest on (ballX, ballY); pose -1: nobody.
func (scr *Screen) Golfer(pose, ballX, ballY, seat int) {
	if pose < 0 {
		scr.Sprites[Shirt].On = false
		return
	}
	left, top := GolferAt(ballX, ballY)
	for row, text := range golferArt[pose] {
		for col, mark := range text {
			if mark != '.' {
				scr.Block(left+col, top+row, false)
			}
		}
	}
	wear := Seat[seat&7]
	art := [8]uint8{0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF}
	if wear.Striped {
		art = [8]uint8{0xFF, 0xFF, 0, 0xFF, 0xFF, 0, 0xFF, 0xFF}
	}
	scr.Sprites[Shirt] = Sprite{On: true, Tall: true, Left: Dot(left + ShirtLeft), Top: (top + ShirtRow) * 4, Tint: wear.Tint, Art: art}
}
