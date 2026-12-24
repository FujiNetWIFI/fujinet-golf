// Package h19 is the Heathkit H89's screen as FujiNet Golf's client makes
// it (src/h89): the H19 terminal's 80 by 25 characters, of which 64 by 22
// are the picture; which character each class is; the bytes the client
// sends down the terminal's serial line to make one screen out of another,
// and how many. The line is what the port is measured by: 9600 baud is
// 960 bytes a second.
//
// The picture is the server's card family with cells of two pixels by
// two: a cell is a class, or two classes in the four quarters of a
// character. The H19 has those quarters only as white on black, so the
// client's HELLO names its white classes as the cards' ink and its black
// ones as their paper (project.Caps.Paper), and every other cell is one
// class: one character from the terminal's ROM, drawn at the size of a dot.
package h19

import (
	"math/bits"

	"fujigolf/internal/proto"
)

// The screen. The picture's rows have the panel beside them (the words
// about the shot, and the swing gauge); the header is over both and two
// rows of messages under: row 23 and the 25th line.
const (
	Cols, Rows = 80, 25
	PicCols    = 64
	PicRows    = 22
	PanelCols  = Cols - PicCols
	PicRow     = 1 // the picture's first row
	PicW, PicH = PicCols * 2, PicRows * 2
	MsgRow     = PicRow + PicRows // the row under the picture
	LastRow    = Rows - 1         // the 25th line
	// A character is 2.4 times as tall as it is wide (80 by 25 on a 4:3
	// tube), and so is a quarter of one: a pixel's width over its height,
	// in 64ths.
	Par = 27
)

// PicCol is the picture's first column: 16 with the panel at its left, 0
// with it at its right. The terminal's erase to the end of a line (ESC K)
// takes everything to column 79, so only a picture at the right can use it.
const PicCol = PanelCols

// PanelCol is the panel's first column.
const PanelCol = (PicCol + PicCols) % Cols

// Cell is one character of the screen: the code as it is sent with the
// terminal in graphics mode (20h-5Dh are themselves, 5Eh-7Eh the graphics),
// and Rev when it is in reverse video.
type Cell = uint8

const Rev = 0x80

// Caret is the text's ^: the one character the terminal has only out of
// graphics mode (it is sent ESC G ^ ESC F).
const Caret Cell = 0x7F

// The characters the picture is made of.
const (
	Blank  Cell = ' '
	Solid  Cell = ' ' | Rev
	Check  Cell = 'i' // one dot in two: grey
	Bar    Cell = '`' // a line down the middle
	Dash   Cell = 'a' // a line across the middle
	Over   Cell = 'z' // a line along the top
	Under  Cell = '{' // a line along the bottom
	Left   Cell = '|' // a line down the left edge
	Right  Cell = '}' // a line down the right edge
	Cross  Cell = 'w' // an X
	Slash  Cell = 'x'
	Back   Cell = 'y'
	Dot    Cell = '^' // a disc: the ball, near; a tree from above
	Bush   Cell = '~' // a blob on a stalk
	East   Cell = 'h' // an arrow to the right
	South  Cell = 'k' // an arrow down
	Upper  Cell = 'p' // the upper half
	Half   Cell = 'q' // the right half
	TriLft Cell = 'r' // the corner at the upper left
	TriRgt Cell = '_' // the corner at the upper right
)

// Quad is the character that shows a cell's four quarters: bit 0 the upper
// left, 1 the upper right, 2 the lower left, 3 the lower right. The ROM
// has one quarter, the upper half and the right half; reverse video gives
// their negatives. It has no pair of opposite corners: those are the grey.
var Quad = [16]Cell{
	Blank, 'n', 'o', Upper, 'm', Half | Rev, Check, 'l' | Rev,
	'l', Check, Half, 'm' | Rev, Upper | Rev, 'o' | Rev, 'n' | Rev, Solid,
}

// Look is which character each class is, for each kind of scene: a view,
// the putting view (where the green is nearly all of the picture, and so
// is the terminal's black) and the map. Edge is the horizon: what a black
// cell of the first row of ground is in a view.
type Look struct {
	Name string
	Fill [3][proto.NClasses]Cell
	Edge Cell
}

// Ink and Paper are the classes HELLO names: the white ones and the black
// ones of a view. (The other kinds' quarters are drawn with whatever their
// own tables make of the same two classes.)
func (look *Look) Ink() int   { return look.mask(Solid) }
func (look *Look) Paper() int { return look.mask(Blank) }

func (look *Look) mask(want Cell) int {
	set := 0
	for class, fill := range look.Fill[proto.SkView] {
		if fill == want {
			set |= 1 << class
		}
	}
	return set
}

// Glyph is the character of one cell of a scene: all class bg (card 0), or
// class fg in the quarters `quad` names over class bg. Where the two are
// not white and black there is no such character, and the cell is whichever
// has more of it (the ink, when it is two quarters each).
func (look *Look) Glyph(kind, card int, quad, fg, bg uint8) Cell {
	table := &look.Fill[kind]
	if card == 0 {
		return table[bg]
	}
	front, back := table[fg], table[bg]
	switch {
	case front == Solid && back == Blank:
		return Quad[quad&15]
	case front == Blank && back == Solid:
		return Quad[^quad&15]
	case bits.OnesCount8(quad&15) >= 2:
		return front
	}
	return back
}

func fills(sky, rough, fairway, green, sand, water, leaf, dark, trunk, cup Cell) [proto.NClasses]Cell {
	return [proto.NClasses]Cell{
		proto.CSky: sky, proto.CRough: rough, proto.CFairway: fairway, proto.CGreen: green, proto.CSand: sand,
		proto.CWater: water, proto.CLeaf: leaf, proto.CDark: dark, proto.CTrunk: trunk, proto.CCup: cup,
	}
}

// Sand is white with specks; Cup the hole.
const (
	Sand Cell = ':' | Rev
	Cup  Cell = 'O'
)

// Looks is the look: the client's (Looks[0]) and no other now. Two more
// were drawn for the choice (the green white and the fairway grey; that
// with the fairway only its edge); a candidate is an entry here, and
// refview's -set NAME shows it.
//
// The sky and the rough are black, which costs the line nothing; a line
// is drawn at the horizon; the trees and the fairway are white, with
// edges the quarters draw at twice the cells' sharpness; the green is the
// grey. On the putting view the green is the black, and the cup, which
// close to is a dozen cells, is grey: as a dozen of the letter it looked
// like a word.
var Looks = []Look{
	{
		Name: "fairway",
		Fill: [3][proto.NClasses]Cell{
			proto.SkView: fills(Blank, Blank, Solid, Check, Sand, Dash, Solid, Solid, Bar, Cup),
			proto.SkPutt: fills(Blank, Check, Solid, Blank, ':', Dash, Solid, Solid, Bar, Check),
			proto.SkMap:  fills(Blank, Blank, Solid, Check, Sand, Dash, Dot, Dot, Bar, Cup),
		},
		Edge: Over,
	},
}

// LookNamed finds a look (nil: none).
func LookNamed(name string) *Look {
	for idx := range Looks {
		if Looks[idx].Name == name {
			return &Looks[idx]
		}
	}
	return nil
}

// PicCell is one cell of a card scene as the client is sent it.
type PicCell struct {
	Card      int
	Ink, Back uint8
}

// Screen is what the client wants the terminal to show.
type Screen struct {
	Want [Rows][Cols]Cell
}

// NewScreen is a blank one.
func NewScreen() *Screen {
	scr := &Screen{}
	scr.Wipe()
	return scr
}

// Wipe blanks every cell.
func (scr *Screen) Wipe() {
	for row := range scr.Want {
		for col := range scr.Want[row] {
			scr.Want[row][col] = Blank
		}
	}
}

// Picture puts a scene's cells in the picture's rows: pats is the scene's
// patterns, two bytes each (a row of the cell in a byte's top two bits),
// horizon its row of pixels (255: none).
func (scr *Screen) Picture(look *Look, kind, horizon int, pats []byte, cells []PicCell) {
	if len(cells) > PicCols*PicRows {
		cells = cells[:PicCols*PicRows]
	}
	for idx, cell := range cells {
		var quad uint8
		if cell.Card > 0 && cell.Card*2 <= len(pats) {
			top, low := pats[cell.Card*2-2], pats[cell.Card*2-1]
			quad = top>>7&1 | top>>6&1<<1 | low>>7&1<<2 | low>>6&1<<3
		}
		char := look.Glyph(kind, cell.Card, quad, cell.Ink, cell.Back)
		row := idx / PicCols
		if char == Blank && kind == proto.SkView && horizon != proto.NoHorizon && row == horizon/2 {
			char = look.Edge
		}
		scr.Want[PicRow+row][PicCol+idx%PicCols] = char
	}
}

// Text writes s from a row and column on, cut at the screen's edge. With
// rev the letters are in reverse video.
func (scr *Screen) Text(row, col int, text string, rev bool) {
	for idx := 0; idx < len(text) && col+idx < Cols; idx++ {
		char := Cell(text[idx])
		if rev {
			char |= Rev
		}
		scr.Want[row][col+idx] = char
	}
}

// Symbol is what the terminal keeps for a cell: its character ROM's entry
// for the code in graphics mode, and bit 7 for reverse video. (5Eh is entry
// 127, 5Fh entry 31, 60h-7Eh entries 0-30.)
func Symbol(cell Cell) uint8 {
	code := cell & 0x7F
	switch {
	case code == 0x5E:
		code = 127
	case code == 0x5F:
		code = 31
	case code >= 0x60 && code < 0x7F:
		code -= 0x60
	case code == Caret:
		code = '^'
	}
	return code | cell&Rev
}
