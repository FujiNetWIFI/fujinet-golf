package studio2

import "strings"

// Halo is a shape with a lit dot wherever a dark one is beside, over or
// under an empty one: what tells it from dark ground.
func Halo(shape []string) []string {
	tall, wide := len(shape), len(shape[0])
	dark := func(col, row int) bool {
		return row >= 0 && row < tall && col >= 0 && col < wide && shape[row][col] == '#'
	}
	out := make([]string, tall)
	for row := range out {
		line := []byte(shape[row])
		for col := range line {
			if line[col] == '.' && (dark(col-1, row) || dark(col+1, row) || dark(col, row-1) || dark(col, row+1)) {
				line[col] = 'o'
			}
		}
		out[row] = string(line)
	}
	return out
}

// The golfer, seen from behind the ball, which is at his right: lit, with a
// dark halo (the ground around him is dark or grey). The drawings are 12
// dots by 16, each row two lines, and a halo around them: 14 dots by 34
// lines, which are four of the cartridge's sprites. Poses: at the ball, the
// club back, the top, the strike, the finish.
const (
	GolferLeft = -12 // the shape's first dot, from the ball's
	GolferTop  = -31 // its first line, from the ball's
	GolferW    = 14
	GolferH    = 34
	NPoses     = 5
)

var golfers = [NPoses][16]string{
	{ // at the ball
		"....###.....",
		"....####....",
		"....###.....",
		"...###......",
		"..#####.....",
		"..######....",
		"..###.###...",
		"..###...##..",
		"..###....#..",
		"..####...#..",
		"..#####...#.",
		"..##.##...#.",
		"..##.##...#.",
		"..##.##...#.",
		"..##.##...#.",
		"..###.##..##",
	},
	{ // the club back
		"#...###.....",
		"#...####....",
		"##..###.....",
		".#.###......",
		".######.....",
		"..#####.....",
		"...####.....",
		"...###......",
		"...###......",
		"..#####.....",
		"..#####.....",
		"..##.##.....",
		"..##.##.....",
		"..##.##.....",
		"..##.##.....",
		"..###.##....",
	},
	{ // the top
		"..########..",
		".##.........",
		".##.###.....",
		".##.####....",
		"..#.###.....",
		"..#####.....",
		"..######....",
		"...####.....",
		"...###......",
		"...####.....",
		"..#####.....",
		"..##.##.....",
		"..##.##.....",
		"..##.##.....",
		"..##.##.....",
		"..###.##....",
	},
	{ // the strike
		"....###.....",
		"....####....",
		"....###.....",
		"...###......",
		"..#####.....",
		"..######....",
		"..###.###...",
		"..###..###..",
		"..###....##.",
		"..####....##",
		"..#####....#",
		"..##.##.....",
		"..##.##.....",
		"..##.##.....",
		"..##.##.....",
		"..###.##....",
	},
	{ // the finish
		"....###..#..",
		"#...####.##.",
		".#..###..##.",
		"..#.##.###..",
		"...######...",
		"....####....",
		"....###.....",
		"....###.....",
		"....###.....",
		"...####.....",
		"...#####....",
		"...##.##....",
		"...##.##....",
		"..##..##....",
		"..##..##....",
		"..###.###...",
	},
}

// Golfer is a pose with its halo: 'o' lit, '#' dark, '.' what is behind.
func Golfer(pose int) []string {
	shape := []string{"..............", ".............."}
	for _, row := range golfers[pose] {
		shape = append(shape, "."+row+".", "."+row+".")
	}
	shape = append(shape[1:], "..............")
	return Swap(Halo(shape))
}

// Swap is a shape with its lit and its dark dots exchanged.
func Swap(shape []string) []string {
	out := make([]string, len(shape))
	for row := range shape {
		out[row] = strings.NewReplacer("#", "o", "o", "#").Replace(shape[row])
	}
	return out
}

// Golfer draws the golfer at a ball.
func (scr *Screen) Golfer(pose, ballX, ballY int) {
	scr.Stamp(ballX+GolferLeft, ballY+GolferTop, Golfer(pose))
}

// PinLeast is the shortest a pin is drawn: a far one's own height (six
// lines) is lost in the trees behind it.
const PinLeast = 12

// Pin is the pin's shape, tall lines from the flag's top to the foot: a
// pole one dot wide on the second column of five, a flag to its right.
// tall is at most 24, an image's height; a taller pin loses its top.
func Pin(tall int) []string {
	tall = max(PinLeast, min(tall, 24))
	flag := max(3, tall/3)
	shape := make([]string, tall)
	for row := range shape {
		shape[row] = ".#..."
		if row < flag {
			shape[row] = ".####"
			if row == flag-1 || row == 0 && flag > 3 {
				shape[row] = ".##.."
			}
			if tall < 14 { // a far one's
				shape[row] = ".###."
			}
		}
	}
	return Halo(shape)
}

// Pin puts the pin with its foot at a dot of the picture.
func (scr *Screen) Pin(posX, posY, tall int) {
	if tall > 0 {
		shape := Pin(tall)
		scr.Stamp(posX-1, posY+1-len(shape), shape)
	}
}

// Ball is the ball: lit with a dark ring. Size 1 is a dot by a line, 2 by
// two lines, 3 by three.
func (scr *Screen) Ball(posX, posY, size int) {
	shape := BallShape(size)
	scr.Stamp(posX-1, posY+2-len(shape), shape)
}

// BallShape is a ball of a size.
func BallShape(size int) []string {
	shape := []string{"###"}
	for line := 0; line < size; line++ {
		shape = append(shape, "#o#")
	}
	return append(shape, "###")
}

// AimShape is the aim mark: a lit arrow with a dark ring, its point just
// under the row it slides along, so that it never covers the pin.
var AimShape = Swap(Halo([]string{".......", "...#...", "..###..", "..###..", ".#####.", ".#####.", "......."}))

// Aim draws the aim mark with its point at a dot of row's.
func (scr *Screen) Aim(posX, row int) { scr.Stamp(posX-3, row+2, AimShape) }
