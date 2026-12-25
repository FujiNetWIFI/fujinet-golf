package astro

import (
	"image"
	"image/color"

	"fujigolf/internal/intv"
	"fujigolf/internal/proto"
)

// Band is a band of a picture as the server sends it (project.SplitBand):
// from Row down, the byte the colour boundary is on, the pixel value the
// margins show, and each side's inks, a slot each (an ink's shade in its
// high four bits).
type Band struct {
	Row         int
	Split       int
	Margin      uint8
	Left, Right [4]uint8
}

// Regs is the display's registers while a line goes by: the eight colours
// (0-3 right of the boundary, 4-7 left of it), the boundary's byte, and
// the pixel value the margins show.
type Regs struct {
	Colour [8]uint8
	Split  uint8
	Margin uint8
}

// Screen is the client's screen: its memory, two bits a pixel, and the
// registers each line is shown with.
type Screen struct {
	Look  *Look
	Seat  int // whose shot it is: the golfer's colour
	Mem   [Lines * LineBytes]uint8
	Line  [Lines]Regs
	Bands []Band // the picture's, the end's last
	gauge bool
}

// The words' pixel values: a row of words is the right-hand registers, and
// left of its boundary the left-hand ones, each black and three inks.
const (
	TextAccent = 1 // a colour of the row's own: a seat's, a lie's
	TextYellow = 2
	TextWhite  = 3
	Yellow     = 0x6F
	Cyan       = 0xD6
	WordsSplit = 20 // the words' boundary: the name's half, the lie's half
)

// NewScreen is a blank screen in a look, for seat's shot.
func NewScreen(lk *Look, seat int) *Screen {
	scr := &Screen{Look: lk, Seat: seat}
	text := Regs{Colour: [8]uint8{Black, Cyan, Yellow, White, Black, Cyan, Yellow, White}}
	for line := range scr.Line {
		scr.Line[line] = text
	}
	scr.WordsColours(lk.Seat[seat&(proto.Seats-1)], White)
	return scr
}

// WordsColours sets the accents of the row of words under the picture:
// left of its boundary and right of it.
func (scr *Screen) WordsColours(left, right uint8) {
	for line := UnderLine; line < Lines; line++ {
		scr.Line[line] = Regs{Colour: [8]uint8{Black, right, Yellow, White, Black, left, Yellow, White}, Split: WordsSplit}
	}
}

// Plot sets the screen's pixel (col, line) to a value.
func (scr *Screen) Plot(col, line int, value uint8) {
	if col < 0 || col >= PicW || line < 0 || line >= Lines {
		return
	}
	shift := uint(6 - 2*(col&3))
	at := line*LineBytes + col/4
	scr.Mem[at] = scr.Mem[at]&^(3<<shift) | value&3<<shift
}

// At is the screen's pixel (col, line).
func (scr *Screen) At(col, line int) uint8 {
	return scr.Mem[line*LineBytes+col/4] >> uint(6-2*(col&3)) & 3
}

// regs is the registers a band leaves, for seat's shot.
func (scr *Screen) regs(band Band) Regs {
	out := Regs{Split: uint8(band.Split), Margin: band.Margin}
	for slot := 0; slot < 4; slot++ {
		out.Colour[slot] = scr.Look.Colour(band.Right[slot], scr.Seat)
		out.Colour[4+slot] = scr.Look.Colour(band.Left[slot], scr.Seat)
	}
	return out
}

// band is the band row is in.
func (scr *Screen) band(row int) Band {
	at := 0
	for at+2 < len(scr.Bands) && scr.Bands[at+1].Row <= row {
		at++
	}
	return scr.Bands[at]
}

// Picture puts a picture on the screen: its pixels' slots, and its bands.
// The lines over and under it are value 0, which is black in the words'
// registers and in the picture's first band and after its end.
func (scr *Screen) Picture(slots []uint8, bands []Band) {
	scr.Bands = append([]Band(nil), bands...)
	scr.gauge = false
	for row := 0; row < PicH; row++ {
		for col := 0; col < PicW; col++ {
			scr.Plot(col, PicLine+row, slots[row*PicW+col])
		}
		scr.Line[PicLine+row] = scr.regs(scr.band(row))
	}
}

// slot is the pixel value that shows an ink at the picture's (col, row),
// and whether its band's side holds it: the lowest slot whose colour is
// the ink's (the client knows a band's slots by their colours).
func (scr *Screen) slot(col, row int, ink uint8) (uint8, bool) {
	band := scr.band(row)
	inks := band.Right
	if col/4 < band.Split && !scr.gauge {
		inks = band.Left
	}
	want := scr.Look.Colour(ink, scr.Seat)
	for slot, held := range inks {
		if scr.Look.Colour(held, scr.Seat) == want {
			return uint8(slot), true
		}
	}
	return 0, false
}

// Light is how light a colour is, 0 to 255: what the client goes by where
// something white has no white to be drawn in (its table is these).
func Light(colour uint8) uint8 { return uint8(paletteLab[colour].L*255 + 0.5) }

// light is the pixel value of the lightest colour its band's side has at
// the picture's (col, row), the lowest slot of those alike: what something
// white is drawn in where there is no white.
func (scr *Screen) light(col, row int) uint8 {
	band := scr.band(row)
	inks := band.Right
	if col/4 < band.Split && !scr.gauge {
		inks = band.Left
	}
	best, most := uint8(0), -1
	for slot, held := range inks {
		if lum := int(Light(scr.Look.Colour(held, scr.Seat))); lum > most {
			best, most = uint8(slot), lum
		}
	}
	return best
}

// dot draws a pixel of the picture in an ink: in its slot where the band
// has it, else (white, the golfer) in the lightest there is.
func (scr *Screen) dot(col, row int, ink uint8) {
	if col < 0 || col >= PicW || row < 0 || row >= PicH {
		return
	}
	value, ok := scr.slot(col, row, ink)
	if !ok && ink == proto.InkGolfer {
		value, ok = scr.slot(col, row, proto.InkWhite)
	}
	if !ok {
		value = scr.light(col, row)
	}
	scr.Plot(col, PicLine+row, value)
}

// Ball draws the ball with its foot on the picture's (ballX, ballY): size
// 1 a pixel, 2 two side by side, 3 two rows of them.
func (scr *Screen) Ball(ballX, ballY, size int) {
	if size < 1 {
		return
	}
	scr.dot(ballX, ballY, proto.InkWhite)
	if size >= 2 {
		scr.dot(ballX+1, ballY, proto.InkWhite)
	}
	if size >= 3 {
		scr.dot(ballX, ballY-1, proto.InkWhite)
		scr.dot(ballX+1, ballY-1, proto.InkWhite)
	}
}

// AimArt is the aim mark: three pixels by two, its point on its row.
var AimArt = [2]uint8{0xA0, 0x40}

// Aim draws the aim mark at quarter (quarter pixels) on a row, all of it
// in the picture (a pixel in from either edge at the furthest).
func (scr *Screen) Aim(quarter, row int) {
	left, top, _, _ := AimBox(max(1, min(PicW-2, quarter/proto.AimQuarter)), row)
	for line, bits := range AimArt {
		for col := 0; col < 3; col++ {
			if bits&(0x80>>col) != 0 {
				scr.dot(left+col, top+line, proto.InkWhite)
			}
		}
	}
}

// Golfer draws the golfer in a pose beside a ball at rest on (ballX,
// ballY).
func (scr *Screen) Golfer(pose, ballX, ballY int) {
	left, top, _, _ := GolferBox(ballX, ballY)
	for row, bits := range intv.Golfer(pose) {
		for col := 0; col < GolferW; col++ {
			if bits&(0x8000>>col) != 0 {
				scr.dot(left+col, top+row, proto.InkGolfer)
			}
		}
	}
}

// Text writes letters on the screen from letter cell col, their five lines
// from `line` down, in a pixel value (ink) on another (paper).
func (scr *Screen) Text(line, col int, ink, paper uint8, str string) {
	for _, char := range str {
		glyph := Glyph(byte(char))
		for row := 0; row < 5; row++ {
			for bit := 0; bit < 4; bit++ {
				value := paper
				if glyph[row]&(0x80>>bit) != 0 {
					value = ink
				}
				scr.Plot(col*4+bit, line+row, value)
			}
		}
		col++
	}
}

// Glyph is a character's five rows (the font's lower five): its ink in the
// high four bits. Codes 80H to 87H are the eight arrows.
func Glyph(char byte) [5]uint8 {
	var out [5]uint8
	switch {
	case char >= 0x80 && char < 0x88:
		return Arrows[char-0x80]
	case char >= 'a' && char <= 'z':
		char -= 32
	}
	if char >= 0x20 && char < 0x60 {
		copy(out[:], Font[char-0x20][1:])
	}
	return out
}

// Arrows is the eight arrows, a letter's size: up, then clockwise by
// eighths of a turn. Up is away from the golfer, along the view.
var Arrows = func() (all [8][5]uint8) {
	art := [8][5]string{
		{".#..", "###.", ".#..", ".#..", ".#.."},
		{".###", "..##", ".#.#", "#...", "...."},
		{"....", "..#.", "####", "..#.", "...."},
		{"....", "#...", ".#.#", "..##", ".###"},
		{".#..", ".#..", ".#..", "###.", ".#.."},
		{"....", "...#", "#.#.", "##..", "###."},
		{"....", ".#..", "####", ".#..", "...."},
		{"###.", "##..", "#.#.", "...#", "...."},
	}
	for dir, rows := range art {
		for row, text := range rows {
			for col, mark := range text {
				if mark == '#' {
					all[dir][row] |= 0x80 >> col
				}
			}
		}
	}
	return all
}()

// Image paints the screen as the tube shows it: a pixel `wide` by `tall`
// (a line is two scanlines: `tall` counts both), with `edge` pixels of the
// margins on each side and that many lines of the border above and below.
func (scr *Screen) Image(wide, tall, edge int) *image.RGBA {
	img := image.NewRGBA(image.Rect(0, 0, (PicW+2*edge)*wide, (Lines+2*edge)*tall))
	fill := func(col, line int, colour uint8) {
		rgb := Palette[colour]
		shade := color.RGBA{uint8(rgb >> 16), uint8(rgb >> 8), uint8(rgb), 255}
		for down := 0; down < tall; down++ {
			for over := 0; over < wide; over++ {
				img.SetRGBA((col+edge)*wide+over, (line+edge)*tall+down, shade)
			}
		}
	}
	for line := -edge; line < Lines+edge; line++ {
		for col := -edge; col < PicW+edge; col++ {
			if line < 0 || line >= Lines {
				fill(col, line, Black)
				continue
			}
			regs := scr.Line[line]
			value := regs.Margin
			if col >= 0 && col < PicW {
				value = scr.At(col, line)
			}
			// left of the boundary, and all the left margin: the left four
			if col < int(regs.Split)*4 {
				fill(col, line, regs.Colour[4+value])
			} else {
				fill(col, line, regs.Colour[value])
			}
		}
	}
	return img
}

// WordsBlock is the registers of the row of words under the picture, as
// TextBlock has them.
func (scr *Screen) WordsBlock() [9]uint8 {
	regs := scr.Line[WordsLine]
	return TextBlock(true, regs.Colour[4+TextAccent], regs.Colour[TextAccent])
}

// Shown is what the tube shows of the screen's 160 columns: a colour byte
// a pixel, line after line (the margins left out).
func (scr *Screen) Shown() []uint8 {
	out := make([]uint8, 0, Lines*PicW)
	for line := 0; line < Lines; line++ {
		regs := scr.Line[line]
		for col := 0; col < PicW; col++ {
			value := scr.At(col, line)
			if col < int(regs.Split)*4 {
				out = append(out, regs.Colour[4+value])
			} else {
				out = append(out, regs.Colour[value])
			}
		}
	}
	return out
}
