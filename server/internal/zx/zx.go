// Package zx is the ZX Spectrum client's screen, kept where the server's
// tools can use it: each class's colours, the bytes a scene becomes, what
// stands and moves on it, the swing gauge, the golfer and the words. The
// client's tables are written from these (cmd/zxgen) and refview's pictures
// are drawn with them, so the reference and the machine's memory are the
// same bytes.
//
// The screen is the ULA's own: 256 by 192 pixels, and a colour byte for
// each cell of eight by eight, two of its eight colours, both BRIGHT or
// neither. Everything here is BRIGHT, so that any class can share a cell
// with any other. The rough is the fairway's green with black dots: in a
// cell with the fairway or a tree that is still two colours and the edge
// between them is exact; in a cell with a third colour the dots go.
package zx

import (
	"fujigolf/internal/proto"
)

// The picture's place on the screen, and its shape.
const (
	Wide  = 256
	High  = 192
	Cols  = 32
	Rows  = 24
	PicW  = 256
	PicH  = 136
	PicR  = PicH / 8 // the picture's rows of cells
	PicY  = 8        // its first line on the screen: a row of words is over it
	Par   = 67       // a PAL set's pixel is a little wider than high
	Cell  = 8
	Scene = 2048 // the most a scene's bytes may be (the largest is 1.7K)
)

// The ULA's colours.
const (
	Black = iota
	Blue
	Red
	Magenta
	Green
	Cyan
	Yellow
	White
)

// Bright is an attribute's BRIGHT bit.
const Bright = 0x40

// Attr is the attribute byte of an ink on a paper, BRIGHT.
func Attr(ink, paper int) byte { return Bright | byte(paper)<<3 | byte(ink) }

// Ink and Paper are an attribute's two colours.
func Ink(attr byte) int   { return int(attr & 7) }
func Paper(attr byte) int { return int(attr >> 3 & 7) }

// Colour is each class's colour; the rough's is its colour without dots. A
// tree is black, its trunk too: a red one took the dots out of every cell it
// stood in.
var Colour = [proto.NClasses]int{
	proto.CSky: Cyan, proto.CRough: Green, proto.CFairway: Green, proto.CGreen: Yellow, proto.CSand: White,
	proto.CWater: Blue, proto.CLeaf: Black, proto.CDark: Black, proto.CTrunk: Black, proto.CCup: Black,
}

// Dots is the rough's black dots, a byte a line, the screen's line and 3:
// one on every line in four pixels, so a strip one line high still shows.
var Dots = [4]byte{0x88, 0x22, 0x88, 0x22}

// Mark is the ink a cell of one colour holds, though nothing shows it: what
// the ball, the pin and the aim mark are drawn in there. White, or black
// where white would not be seen.
func Mark(paper int) int {
	switch paper {
	case Cyan, Yellow, White, Magenta:
		return Black
	}
	return White
}

// RoughAttr is a cell of rough and nothing else: black dots on green. No
// other cell has this attribute (one that shares black and green has them
// the other way about), so it says that the dots may be taken away.
var RoughAttr = Attr(Black, Green)

// A Pair is how a cell shows two classes: its attribute, and for each class
// the kind of byte its pixels are taken from.
type Pair struct {
	Attr byte
	One  int // the class of the cell's first pixel
	Two  int // the other
}

// The kinds.
const (
	FillPaper   = iota // 00
	FillInk            // FF
	FillDots           // Dots
	FillNotDots        // Dots, the other way about
)

// Fill is a kind's byte on a line.
func Fill(kind, line int) byte {
	switch kind {
	case FillInk:
		return 0xFF
	case FillDots:
		return Dots[line&3]
	case FillNotDots:
		return ^Dots[line&3]
	}
	return 0
}

// PairOf is how classes one and two share a cell. A cell that is all one
// class has it twice.
func PairOf(one, two uint8) Pair {
	hueOne, hueTwo := Colour[one], Colour[two]
	dotted := func(class uint8) bool { return class == proto.CRough }
	switch {
	case dotted(one) && dotted(two):
		return Pair{RoughAttr, FillDots, FillDots}
	case dotted(one) && (hueTwo == Green || hueTwo == Black), dotted(two) && (hueOne == Green || hueOne == Black):
		// green on black, the dots its holes
		kind := func(class uint8) int {
			switch {
			case dotted(class):
				return FillNotDots
			case Colour[class] == Green:
				return FillInk
			}
			return FillPaper
		}
		return Pair{Attr(Green, Black), kind(one), kind(two)}
	case hueOne == hueTwo:
		return Pair{Attr(Mark(hueOne), hueOne), FillPaper, FillPaper}
	case hueOne == Green && hueTwo == Black: // (not the rough's attribute)
		return Pair{Attr(Green, Black), FillInk, FillPaper}
	}
	return Pair{Attr(hueTwo, hueOne), FillPaper, FillInk}
}

// Screen is the machine's screen: a byte for eight pixels, in lines from
// the top (not the ULA's order), and the attributes.
type Screen struct {
	Bits [High * Cols]byte
	Attr [Rows * Cols]byte
	// the colour of the border
	Border int
	// the picture as it was decoded, nothing on it: what a cell is made
	// again from when something moves over it
	clean [PicR * Cols]Square
}

// Square is one cell: eight lines and an attribute.
type Square struct {
	Bits [8]byte
	Attr byte
}

// NewScreen is a black screen.
func NewScreen() *Screen {
	scr := &Screen{}
	for idx := range scr.Attr {
		scr.Attr[idx] = Attr(White, Black)
	}
	for idx := range scr.clean {
		scr.clean[idx].Attr = Attr(White, Black)
	}
	return scr
}

// SquareOf is the cell a picture's 64 pixels of at most two classes make.
func SquareOf(pix []uint8, wide, col, row int) Square {
	spot := (row*wide + col) * Cell
	one := pix[spot]
	two := one
	for line := 0; line < Cell && two == one; line++ {
		for _, class := range pix[spot+line*wide : spot+line*wide+Cell] {
			if class != one {
				two = class
				break
			}
		}
	}
	pair := PairOf(one, two)
	out := Square{Attr: pair.Attr}
	for line := range out.Bits {
		var mask byte // the pixels of class two
		for idx, class := range pix[spot+line*wide : spot+line*wide+Cell] {
			if class != one {
				mask |= 0x80 >> idx
			}
		}
		out.Bits[line] = Fill(pair.One, line)&^mask | Fill(pair.Two, line)&mask
	}
	return out
}

// Picture puts a decoded scene's classes on the screen.
func (scr *Screen) Picture(pix []uint8) {
	for row := 0; row < PicR; row++ {
		for col := 0; col < Cols; col++ {
			scr.clean[row*Cols+col] = SquareOf(pix, PicW, col, row)
			scr.put(col, row, scr.clean[row*Cols+col])
		}
	}
}

// put shows a cell of the picture; At is what one shows.
func (scr *Screen) put(col, row int, square Square) {
	for line, bits := range square.Bits {
		scr.Bits[(PicY+row*Cell+line)*Cols+col] = bits
	}
	scr.Attr[(PicY/Cell+row)*Cols+col] = square.Attr
}

func (scr *Screen) At(col, row int) Square {
	var square Square
	for line := range square.Bits {
		square.Bits[line] = scr.Bits[(PicY+row*Cell+line)*Cols+col]
	}
	square.Attr = scr.Attr[(PicY/Cell+row)*Cols+col]
	return square
}

// Memory is the screen as the machine's 6912 bytes at 4000H.
func (scr *Screen) Memory() []byte {
	out := make([]byte, High*Cols+Rows*Cols)
	for line := 0; line < High; line++ {
		spot := (line>>6<<11 | line&7<<8 | line>>3&7<<5)
		copy(out[spot:spot+Cols], scr.Bits[line*Cols:])
	}
	copy(out[High*Cols:], scr.Attr[:])
	return out
}
