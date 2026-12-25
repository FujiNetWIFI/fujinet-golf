// Package arcadia is the Emerson Arcadia 2001 client's screen, kept where
// the server's tools can use it: each class's blocks, the screen codes a
// scene becomes, the sprites and blocks that stand and move on it, the
// gauge, the words, and a painter of the whole screen. The client's tables
// are written from these, so refview's pictures and the machine's screen
// memory are the same codes.
//
// The 2637 has no bitmap. In its block graphics each of the screen's 16 by
// 26 cells is three blocks by two, all in one ink on one ground, and in its
// multicolour mode a cell picks each of them from two: the grounds are
// green and cyan, the inks black and yellow. Everything else a class is
// made of is a pattern of those.
package arcadia

import (
	"image"
	"image/color"

	"fujigolf/internal/proto"
)

// The console's colours, by number.
const (
	White = iota
	Yellow
	Cyan
	GreenTint
	Magenta
	Red
	BlueTint
	Black
)

// Tints is what they look like.
var Tints = [8]uint32{0xFFFFFF, 0xFFFF00, 0x00FFFF, 0x00FF00, 0xFF00FF, 0xFF0000, 0x0000FF, 0x000000}

// The screen, and the picture on it.
const (
	Cols = 16 // cells
	Rows = 26

	CellW   = 3 // blocks in a cell
	CellH   = 2
	PicW    = Cols * CellW // the picture, blocks
	PicRows = 24           // ...and its rows of cells: the screen's first
	PicH    = PicRows * CellH
	Par     = 73 // a block's width over its height, in 64ths

	DotsW = 128 // the screen in dots (a block is 3, 3 or 2 wide)
	DotsH = 208 // ...and lines (a block is 4 high)
)

// A cell's code: six bits of blocks (bit 2 the top left, bit 0 the top
// right, bits 5 to 3 the same under them) and which ink and which ground.
const (
	OnCyan   = 0x80 // the ground is cyan, else green
	InYellow = 0x40 // the ink is yellow, else black
	Blocks   = 0x3F

	// ToText is a cell that turns its row to characters: with no blocks set
	// a cell must be black's, or it would do this (or OnCyan|InYellow, the
	// contrary).
	ToText = InYellow
)

// Bit is the code's bit for a cell's block, numbered as it is read.
func Bit(spot int) uint8 { return 1 << (spot/CellW*CellW + CellW - 1 - spot%CellW) }

// A block's colours in a fill.
const (
	Lawn = iota // the green ground
	Sky         // the cyan
	Ink         // black
	Gold        // yellow
)

// Fill says which of the four a block of a class is.
type Fill func(col, row int) uint8

func flat(value uint8) Fill { return func(int, int) uint8 { return value } }

func checked(one, two uint8) Fill {
	return func(col, row int) uint8 {
		if (col+row)&1 == 0 {
			return two
		}
		return one
	}
}

func slanted(ground, dot uint8) Fill { // a block in three
	return func(col, row int) uint8 {
		if (col+row)%3 == 0 {
			return dot
		}
		return ground
	}
}

func waves(col, row int) uint8 { // a dash in every other row, by turns
	if row&1 == 0 && (col+row/2*3)%6 < 2 {
		return Ink
	}
	return Sky
}

func sprinkled(ground, dot uint8) Fill { // a block in six
	return func(col, row int) uint8 {
		if row&1 == 0 && (col+row/2)%3 == 0 {
			return dot
		}
		return ground
	}
}

// Class is each class's fill.
var Class = [proto.NClasses]Fill{
	proto.CSky:     flat(Sky),
	proto.CRough:   slanted(Lawn, Ink),
	proto.CFairway: flat(Lawn),
	proto.CGreen:   checked(Lawn, Gold),
	proto.CSand:    flat(Gold),
	proto.CWater:   waves,
	proto.CLeaf:    checked(Lawn, Ink),
	proto.CDark:    flat(Ink),
	proto.CTrunk:   flat(Ink),
	proto.CCup:     flat(Ink),
}

// PuttClass is a putt's, which is the green nearly all over: there it has
// a yellow block in six, so that what stands on it shows.
var PuttClass = func() [proto.NClasses]Fill {
	fills := Class
	fills[proto.CGreen] = sprinkled(Lawn, Gold)
	return fills
}()

// Fills is the fills of a kind of picture.
func Fills(kind int) *[proto.NClasses]Fill {
	if kind == proto.SkPutt {
		return &PuttClass
	}
	return &Class
}

// Code is the code of a cell of six blocks. The ground is the one more of
// them want, the lawn's when as many want either; so is the ink, yellow
// when as many want either, and black whatever is wanted if one of them is
// the cup's. A block that wanted another ink shows the ground.
func Code(want [CellW * CellH]uint8, cup bool) uint8 {
	var count [4]int
	for _, value := range want {
		count[value]++
	}
	code, ink := uint8(0), uint8(Ink)
	if count[Sky] > count[Lawn] {
		code = OnCyan
	}
	if count[Gold] > 0 && count[Gold] >= count[Ink] && !cup {
		code, ink = code|InYellow, Gold
	}
	for spot, value := range want {
		if value == ink {
			code |= Bit(spot)
		}
	}
	return code
}

// CellCode is the code of the picture's cell (cellCol, cellRow).
func CellCode(pix []uint8, kind, cellCol, cellRow int) uint8 {
	var want [CellW * CellH]uint8
	cup := false
	fills := Fills(kind)
	for spot := range want {
		col, row := cellCol*CellW+spot%CellW, cellRow*CellH+spot/CellW
		class := pix[row*PicW+col]
		want[spot] = fills[class](col, row)
		cup = cup || class == proto.CCup
	}
	return Code(want, cup)
}

// Sprite is one of the four: eight rows of eight dots, bit 7 leftmost, one
// colour; Tall ones have rows two lines high. They are drawn from the
// first to the last.
type Sprite struct {
	On, Tall  bool
	Left, Top int // dots and lines of the screen
	Tint      uint8
	Art       [8]uint8
}

// The sprites: what each is.
const (
	Shirt = iota
	Flag
	Mark // the aim mark, the ball's shadow, or the gauge's falling mark
	Ball
)

// Screen is the screen: its codes, its own characters and its sprites.
type Screen struct {
	Cells   [Rows * Cols]uint8
	Own     [4][8]uint8 // characters 3C to 3F: the first four are the sprites'
	Sprites [4]Sprite
	Kind    int
}

// NewScreen is an empty screen.
func NewScreen() *Screen {
	scr := &Screen{Own: OwnArt}
	for spot := range scr.Cells {
		scr.Cells[spot] = OnCyan
	}
	return scr
}

// Picture puts a scene on the screen: a class a block, PicW by PicH.
func (scr *Screen) Picture(pix []uint8, kind int) {
	scr.Kind = kind
	for spot := 0; spot < PicRows*Cols; spot++ {
		scr.Cells[spot] = CellCode(pix, kind, spot%Cols, spot/Cols)
	}
}

// Block draws one block of the picture in an ink over what is there: a cell
// that was in the other ink gives its blocks up.
func (scr *Screen) Block(col, row int, yellow bool) {
	if col < 0 || row < 0 || col >= PicW || row >= PicH {
		return
	}
	cell := &scr.Cells[row/CellH*Cols+col/CellW]
	bit, ink := Bit(row%CellH*CellW+col%CellW), uint8(0)
	if yellow {
		ink = InYellow
	}
	if *cell&InYellow != ink {
		*cell = *cell&OnCyan | ink
	}
	*cell |= bit
}

// Dot is the first dot of a block's column.
func Dot(col int) int {
	if col < 0 {
		return col*8/3 - 1
	}
	return col/3*8 + col%3*3
}

// Image paints the screen as a television shows it, with `edge` dots of
// the border round it: a dot is `wide` by `tall` (5 by 3 is its shape).
func (scr *Screen) Image(wide, tall, edge int) *image.RGBA {
	cols, rows := DotsW+2*edge, DotsH+2*edge
	img := image.NewRGBA(image.Rect(0, 0, cols*wide, rows*tall))
	set := func(col, row int, value uint8) {
		tint := Tints[value]
		for down := 0; down < tall; down++ {
			for across := 0; across < wide; across++ {
				img.SetRGBA((col+edge)*wide+across, (row+edge)*tall+down, color.RGBA{uint8(tint >> 16), uint8(tint >> 8), uint8(tint), 255})
			}
		}
	}
	for line := -edge; line < DotsH+edge; line++ {
		for col := -edge; col < DotsW+edge; col++ {
			set(col, line, Cyan)
		}
		if line < 0 || line >= DotsH {
			continue
		}
		text := false
		for cell := 0; cell < Cols; cell++ {
			code := scr.Cells[line/8*Cols+cell]
			switch code {
			case ToText:
				text = true
			case OnCyan | InYellow:
				text = false
			}
			bits := uint8(0)
			switch num := code & Blocks; {
			case !text:
				three := num >> (line % 8 / 4 * 3)
				for part, dots := range [3]uint8{0x03, 0x1C, 0xE0} {
					if three>>part&1 != 0 {
						bits |= dots
					}
				}
			case int(num) < len(Font):
				bits = Font[num][line%8]
			case num >= 0x3C:
				bits = scr.Own[num-0x3C][line%8]
			}
			ink, paper := uint8(Black), uint8(GreenTint)
			if code&InYellow != 0 {
				ink = Yellow
			}
			if code&OnCyan != 0 {
				paper = Cyan
			}
			for across := 0; across < 8; across++ {
				if bits&(0x80>>across) != 0 {
					set(cell*8+across, line, ink)
				} else {
					set(cell*8+across, line, paper)
				}
			}
		}
	}
	for _, sprite := range scr.Sprites {
		if !sprite.On {
			continue
		}
		high := 1
		if sprite.Tall {
			high = 2
		}
		for down := 0; down < 8*high; down++ {
			for across := 0; across < 8; across++ {
				col, line := sprite.Left+across, sprite.Top+down
				if sprite.Art[down/high]&(0x80>>across) != 0 && col >= -edge && col < DotsW+edge && line >= -edge && line < DotsH+edge {
					set(col, line, sprite.Tint)
				}
			}
		}
	}
	return img
}
