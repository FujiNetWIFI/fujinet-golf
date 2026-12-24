// Package intv is the Intellivision client's screen, kept where the
// server's tools can use it: the STIC's colours and each class's, where
// GRAM's cards go, the display words and GRAM bytes a scene becomes, the
// things that move as MOBs, the gauge, and a painter of the whole screen
// (background cards, GRAM, the console's own GROM, the eight MOBs). The
// client's tables are written from these (cmd/intvgen), so refview's
// pictures and the machine's memory are the same words.
//
// The display is in foreground/background mode on every screen: a card is
// two colours, a primary in front and any of the sixteen behind, and the
// cards are GRAM's 64 and the GROM's first 64 (capitals, digits,
// punctuation).
package intv

import (
	"errors"
	"fmt"
	"image"
	"image/color"
	"os"
	"path/filepath"
	"strings"

	"fujigolf/internal/proto"
)

// The STIC's sixteen colours. A card's foreground is one of the first
// eight (the primaries); its background, and a MOB, any.
const (
	Black = iota
	Blue
	Red
	Tan
	DarkGreen
	Green
	Yellow
	White
	Grey
	Cyan
	Orange
	Brown
	Pink
	LightBlue
	YellowGreen
	Purple
)

// Palette is the colours as jzIntv shows them.
var Palette = [16]uint32{
	0x000000, 0x002DFF, 0xFF3D10, 0xC9CFAB, 0x386B3F, 0x00A756, 0xFAEA50, 0xFFFCFF,
	0xBDACC8, 0x24B8FF, 0xFFB41F, 0x546E00, 0xFF4E57, 0xA496FF, 0x75CC80, 0xB51A58,
}

// Class is each class's colour. The sky, the rough and the greens are
// pastels: they can only be a card's background, which is what the
// client's HELLO tells the server (FgMask).
var Class = [proto.NClasses]uint8{
	proto.CSky: Cyan, proto.CRough: Brown, proto.CFairway: Green, proto.CGreen: YellowGreen,
	proto.CSand: Tan, proto.CWater: Blue, proto.CLeaf: DarkGreen, proto.CDark: DarkGreen,
	proto.CTrunk: Black, proto.CCup: Black,
}

// FgMask is the classes that may be a card's foreground, a bit a class:
// those whose colour is a primary.
func FgMask() int {
	mask := 0
	for class, colour := range Class {
		if colour < 8 {
			mask |= 1 << class
		}
	}
	return mask
}

// Seat is each seat's colour: the golfer's when it is that seat's shot,
// and what the seat's name is written on. None is a colour of the ground
// he stands on, nor the ball's white.
var Seat = [proto.Seats]uint8{Red, Yellow, Blue, LightBlue, Orange, Purple, Cyan, Pink}

// The screen: twenty cards by twelve. The picture is ten rows of them,
// under a header row and over a row of words.
const (
	Cols     = 20
	Rows     = 12
	PicRow   = 1 // the picture's first row of cards
	PicRows  = 10
	PicW     = Cols * 8
	PicH     = PicRows * 8
	WordsRow = PicRow + PicRows
)

// GRAM's 64 cards. What moves and the gauge have the first 24; the rest is
// the pool a picture's patterns load into, in the order they are sent.
const (
	GramGolfer = 0  // four: two MOBs of 8 by 16, left then right
	GramBall   = 4  // three: the ball's sizes
	GramAim    = 7  // the aim mark
	GramFlag   = 8  // the pin's flag, made for each scene
	GramMark   = 9  // the gauge's falling mark
	GramPole   = 10 // two: the pin's pole, made for each scene
	GramWind   = 12 // the wind's arrow
	GramFall   = 13 // the green's fall's arrow
	GramGauge  = 14 // ten: the gauge's cells, top to bottom
	GramPool   = 24 // the picture's patterns
	PoolCards  = 40
	GramCards  = 64
)

// The MOBs, in the order the STIC stacks them: 0 is in front.
const (
	MobBall   = 0
	MobAim    = 1
	MobMark   = 2
	MobFlag   = 3
	MobPole   = 4
	MobGolfer = 5 // and 6
	MobShadow = 7
)

// A MOB's register bits.
const (
	MobVisible = 0x0200 // the X register
	MobWide    = 0x0400
	MobYRes    = 0x0080 // the Y register: sixteen rows, from two cards (the first an even one)
	MobRowHalf = 0x0000 // ...a row of its picture is one scanline,
	MobRow1    = 0x0100 // one pixel,
	MobRow2    = 0x0200 // two,
	MobRow4    = 0x0300 // four
	MobFlipX   = 0x0400
	MobFlipY   = 0x0800
	MobGram    = 0x0800 // the attribute register
	MobBehind  = 0x2000

	// the object field begins eight pixels left of the display and eight above
	mobEdge = 8
	picTop  = PicRow * 8
)

// Mob is a MOB's three registers.
type Mob struct{ XReg, YReg, Attr uint16 }

// MobAttr is a MOB's attribute register: a GRAM card in a colour.
func MobAttr(card int, colour uint8) uint16 {
	return uint16(colour&7) | uint16(card&63)<<3 | MobGram | uint16(colour>>3&1)<<12
}

// Word is a display word in foreground/background mode: a card (GRAM's,
// or one of the GROM's first 64), a primary in front, any colour behind.
//
//	13   12   11    10   9    8-3    2-0
//	bg2  bg3  GRAM  bg1  bg0  card   fg
func Word(card int, gram bool, front, back uint8) uint16 {
	word := uint16(front&7) | uint16(card&63)<<3 | uint16(back&3)<<9 | uint16(back>>2&1)<<13 | uint16(back>>3&1)<<12
	if gram {
		word |= 0x0800
	}
	return word
}

// Flat is a display word with its card taken off: the whole card is the
// colour behind. A picture goes flat while a new one's cards load.
func Flat(word uint16) uint16 { return word &^ 0x09F8 }

// Cell is one card of a picture as the server sends it: all Back (Card 0),
// or pattern Card-1 with its set bits Front. Front and Back are classes.
type Cell struct {
	Card        int
	Front, Back uint8
}

// CellWord is a picture's cell as a display word: the GROM's blank card,
// or the pool's card for the pattern.
func CellWord(cell Cell) uint16 {
	if cell.Card == 0 {
		return Word(0, false, Class[cell.Front], Class[cell.Back])
	}
	return Word(GramPool+cell.Card-1, true, Class[cell.Front], Class[cell.Back])
}

// Screen is what the STIC shows: the 240 display words, GRAM, the MOBs'
// registers and the border's colour.
type Screen struct {
	Backtab [Cols * Rows]uint16
	Gram    [GramCards][8]byte
	Mobs    [8]Mob
	Border  uint8
}

// The cards that never change: the ball's sizes, the aim mark, the gauge's
// mark. The ball and the aim mark are drawn a scanline a row (half a
// pixel), their foot in the card's last row.
var fixedCards = map[int][8]byte{
	GramBall:     {0, 0, 0, 0, 0, 0, 0, 0xC0},
	GramBall + 1: {0, 0, 0, 0, 0, 0, 0xC0, 0xC0},
	GramBall + 2: {0, 0, 0, 0, 0, 0xF0, 0xF0, 0xF0},
	GramAim:      {0, 0, 0, 0xC0, 0xC0, 0xC0, 0xC0, 0xC0},
	GramMark:     {0xFF, 0, 0, 0, 0, 0, 0, 0},
}

// NewScreen is a screen of blank cards on black, the fixed cards loaded.
func NewScreen() *Screen {
	scr := &Screen{}
	for card, rows := range fixedCards {
		scr.Gram[card] = rows
	}
	return scr
}

// Text writes str along a row from column col in the console's own
// letters: front on back.
func (scr *Screen) Text(row, col int, front, back uint8, str string) {
	for _, char := range strings.ToUpper(str) {
		if col >= Cols {
			return
		}
		card := int(char) - 32
		if card < 0 || card > 63 {
			card = 0
		}
		scr.Backtab[row*Cols+col] = Word(card, false, front, back)
		col++
	}
}

// Card puts one of GRAM's cards on the screen.
func (scr *Screen) Card(row, col, card int, front, back uint8) {
	scr.Backtab[row*Cols+col] = Word(card, true, front, back)
}

// Picture puts a scene on the screen: its patterns (eight bytes each) into
// the pool, its cells into the picture's rows.
func (scr *Screen) Picture(pats []byte, cells []Cell) error {
	count := len(pats) / 8
	if len(pats)%8 != 0 || count > PoolCards {
		return fmt.Errorf("intv: %d bytes of patterns", len(pats))
	}
	if len(cells) != Cols*PicRows {
		return fmt.Errorf("intv: %d cells", len(cells))
	}
	for idx := 0; idx < count; idx++ {
		copy(scr.Gram[GramPool+idx][:], pats[idx*8:])
	}
	for idx, cell := range cells {
		if cell.Card > count {
			return errors.New("intv: a cell of a pattern not sent")
		}
		scr.Backtab[PicRow*Cols+idx] = CellWord(cell)
	}
	return nil
}

// Ball puts the ball with its foot on the picture's (posX, posY): size 1
// to 3, 0 hides it. shadow is its shadow's row, or -1.
func (scr *Screen) Ball(posX, posY, size, shadow int) {
	scr.Mobs[MobBall], scr.Mobs[MobShadow] = Mob{}, Mob{}
	if shadow >= 0 && shadow < PicH {
		scr.Mobs[MobShadow] = Mob{XReg: uint16(posX+mobEdge) | MobVisible,
			YReg: uint16(shadow-3+picTop+mobEdge) | MobRowHalf, Attr: MobAttr(GramBall, Black)}
	}
	if size < 1 || size > 3 || posY >= PicH {
		return
	}
	scr.Mobs[MobBall] = Mob{XReg: uint16(posX+mobEdge) | MobVisible,
		YReg: uint16(posY-3+picTop+mobEdge) | MobRowHalf, Attr: MobAttr(GramBall+size-1, White)}
}

// Aim puts the aim mark at quarter (quarter pixels) standing on row; a row
// of -1 hides it. It is white, and black over a green (onGreen), where
// everything behind it is light.
func (scr *Screen) Aim(quarter, row int, onGreen bool) {
	scr.Mobs[MobAim] = Mob{}
	if row < 0 {
		return
	}
	row = max(row, 3)
	colour := uint8(White)
	if onGreen {
		colour = Black
	}
	scr.Mobs[MobAim] = Mob{XReg: uint16(quarter/4+mobEdge) | MobVisible,
		YReg: uint16(row-4+picTop+mobEdge) | MobRowHalf, Attr: MobAttr(GramAim, colour)}
}

// PinShape is a pin `tall` rows high whose foot is on row posY, as the
// pole's MOB can show it: the Y register's size bits, the rows of its
// picture that are lit (from the top), and the picture's rows it then
// covers. A pole of more than sixteen rows is drawn two or four to a row
// of its picture, and never reaches above the picture.
func PinShape(posY, tall int) (size uint16, lit, shown int) {
	tall = min(tall, posY+1)
	rows, each := 8, 1
	size = MobRow1
	switch {
	case tall > 32:
		rows, each, size = 16, 4, MobYRes|MobRow4
	case tall > 16:
		rows, each, size = 16, 2, MobYRes|MobRow2
	case tall > 8:
		rows, each, size = 16, 1, MobYRes|MobRow1
	}
	lit = min((tall+each-1)/each, rows)
	for lit*each > posY+1 {
		lit--
	}
	return size, lit, lit * each
}

// FlagShape is the flag of a pin `tall` rows high: its rows and its width.
func FlagShape(tall int) (rows, wide int) {
	rows, wide = min(max(tall/3, 2), 6), 4
	if tall > 14 {
		wide = 7
	}
	return rows, wide
}

// Pin puts the pin with its foot on (posX, posY), tall rows high: a white
// pole and a red flag at its top. tall 0: none.
func (scr *Screen) Pin(posX, posY, tall int) {
	scr.Mobs[MobFlag], scr.Mobs[MobPole] = Mob{}, Mob{}
	if tall <= 0 || posY >= PicH {
		return
	}
	size, lit, shown := PinShape(posY, tall)
	top := posY + 1 - shown
	for row := 0; row < 16; row++ {
		var bits byte
		if row < lit {
			bits = 0x80
		}
		scr.Gram[GramPole+row/8][row%8] = bits
	}
	scr.Mobs[MobPole] = Mob{XReg: uint16(posX+mobEdge) | MobVisible,
		YReg: uint16(top+picTop+mobEdge) | size, Attr: MobAttr(GramPole, White)}
	flagRows, flagWide := FlagShape(shown)
	for row := 0; row < 8; row++ {
		var bits byte
		if row < flagRows {
			bits = byte(0xFF << (8 - flagWide))
		}
		scr.Gram[GramFlag][row] = bits
	}
	scr.Mobs[MobFlag] = Mob{XReg: uint16(posX+mobEdge) | MobVisible,
		YReg: uint16(top+picTop+mobEdge) | MobRow1, Attr: MobAttr(GramFlag, Red)}
}

// GolferAt is where the golfer stands for a ball on (ballX, ballY): his
// left edge and his top row. He is to the ball's left, his feet on its
// row.
func GolferAt(ballX, ballY int) (left, top int) {
	return max(ballX-16, 1-mobEdge), max(ballY-GolferFeet, 0)
}

// Golfer puts the golfer in a pose beside a ball on (ballX, ballY), in a
// colour. A pose of -1 takes him away.
func (scr *Screen) Golfer(pose, ballX, ballY int, colour uint8) {
	scr.Mobs[MobGolfer], scr.Mobs[MobGolfer+1] = Mob{}, Mob{}
	if pose < 0 {
		return
	}
	for row, bits := range Golfer(pose) {
		scr.Gram[GramGolfer+row/8][row%8] = byte(bits >> 8)
		scr.Gram[GramGolfer+2+row/8][row%8] = byte(bits)
	}
	left, top := GolferAt(ballX, ballY)
	for half := 0; half < 2; half++ {
		scr.Mobs[MobGolfer+half] = Mob{XReg: uint16(left+8*half+mobEdge) | MobVisible,
			YReg: uint16(top+picTop+mobEdge) | MobYRes | MobRow1, Attr: MobAttr(GramGolfer+2*half, colour)}
	}
}

// GROM reads the console's graphics ROM, whose letters the screen's words
// are: the file INTV_GROM names, or rom/grom.bin of the jzIntv tree
// (JZINTV_DIR; ~/Workspace/jzintv-20200712-src when unset). It is not ours
// to keep in this repository.
func GROM() ([]byte, error) {
	name := os.Getenv("INTV_GROM")
	if name == "" {
		dir := os.Getenv("JZINTV_DIR")
		if dir == "" {
			home, err := os.UserHomeDir()
			if err != nil {
				return nil, err
			}
			dir = filepath.Join(home, "Workspace", "jzintv-20200712-src")
		}
		name = filepath.Join(dir, "rom", "grom.bin")
	}
	rom, err := os.ReadFile(name)
	if err != nil {
		return nil, err
	}
	if len(rom) < 64*8 {
		return nil, fmt.Errorf("%s: %d bytes is no GROM", name, len(rom))
	}
	return rom, nil
}

// Pixels is the screen as the STIC shows it: a colour for each pixel of
// 160 columns by 192 scanlines (a row of cards' pixels is two scanlines; a
// MOB may be drawn a scanline a row). grom is the console's GROM; with
// none, the GROM's cards are blank.
func (scr *Screen) Pixels(grom []byte) []uint8 {
	const wide, lines = Cols * 8, Rows * 16
	pix := make([]uint8, wide*lines)
	front := make([]bool, wide*lines) // a card's foreground: what a MOB sent behind is hidden by
	for cell, word := range scr.Backtab {
		card := int(word >> 3 & 63)
		fore := uint8(word & 7)
		back := uint8(word>>9&3 | word>>11&4 | word>>9&8)
		for row := 0; row < 8; row++ {
			var bits byte
			switch {
			case word&0x0800 != 0:
				bits = scr.Gram[card][row]
			case len(grom) >= (card+1)*8:
				bits = grom[card*8+row]
			}
			for col := 0; col < 8; col++ {
				spot := (cell/Cols*8+row)*2*wide + cell%Cols*8 + col
				colour, lit := back, bits&(0x80>>col) != 0
				if lit {
					colour = fore
				}
				pix[spot], pix[spot+wide] = colour, colour
				front[spot], front[spot+wide] = lit, lit
			}
		}
	}
	for num := len(scr.Mobs) - 1; num >= 0; num-- {
		mob := scr.Mobs[num]
		if mob.XReg&MobVisible == 0 || mob.XReg&0xFF == 0 {
			continue
		}
		rows, card := 8, int(mob.Attr>>3&63)
		if mob.YReg&MobYRes != 0 {
			rows, card = 16, card&^1
		}
		each := []int{1, 2, 4, 8}[mob.YReg>>8&3] // scanlines a row of its picture
		step := 1
		if mob.XReg&MobWide != 0 {
			step = 2
		}
		colour := uint8(mob.Attr&7 | mob.Attr>>9&8)
		left, top := int(mob.XReg&0xFF)-mobEdge, (int(mob.YReg&0x7F)-mobEdge)*2
		for row := 0; row < rows; row++ {
			from := row
			if mob.YReg&MobFlipY != 0 {
				from = rows - 1 - row
			}
			var bits byte
			switch {
			case mob.Attr&MobGram != 0:
				bits = scr.Gram[(card+from/8)&63][from%8]
			case len(grom) >= (card+from/8+1)*8:
				bits = grom[(card+from/8)*8+from%8]
			}
			if mob.YReg&MobFlipX != 0 {
				bits = reverse(bits)
			}
			for col := 0; col < 8; col++ {
				if bits&(0x80>>col) == 0 {
					continue
				}
				for line := top + row*each; line < top+(row+1)*each; line++ {
					for dot := left + col*step; dot < left+(col+1)*step; dot++ {
						if line < 0 || line >= lines || dot < 0 || dot >= wide {
							continue
						}
						if mob.Attr&MobBehind != 0 && front[line*wide+dot] {
							continue
						}
						pix[line*wide+dot] = colour
					}
				}
			}
		}
	}
	return pix
}

func reverse(bits byte) byte {
	var out byte
	for col := 0; col < 8; col++ {
		if bits&(1<<col) != 0 {
			out |= 0x80 >> col
		}
	}
	return out
}

// Image paints card rows first to last of the screen as a television shows
// them: a pixel `wide` by `tall` (6 by 7 is its shape: one colour clock
// across, two scanlines down), with `edge` pixels of border round it.
func (scr *Screen) Image(grom []byte, first, last, wide, tall, edge int) *image.RGBA {
	pix := scr.Pixels(grom)
	rows := (last - first + 1) * 8
	img := image.NewRGBA(image.Rect(0, 0, (Cols*8+2*edge)*wide, (rows+2*edge)*tall))
	shade := func(colour uint8) color.RGBA {
		rgb := Palette[colour&15]
		return color.RGBA{uint8(rgb >> 16), uint8(rgb >> 8), uint8(rgb), 255}
	}
	border := shade(scr.Border)
	for off := 0; off < len(img.Pix); off += 4 {
		img.Pix[off], img.Pix[off+1], img.Pix[off+2], img.Pix[off+3] = border.R, border.G, border.B, 255
	}
	for row := 0; row < rows; row++ {
		for half := 0; half < 2; half++ {
			// the row's two scanlines share its height
			from, upto := row*tall+half*(tall/2), row*tall+tall/2+half*(tall-tall/2)
			for col := 0; col < Cols*8; col++ {
				tint := shade(pix[((first*8+row)*2+half)*Cols*8+col])
				for down := from; down < upto; down++ {
					for across := 0; across < wide; across++ {
						img.SetRGBA((edge+col)*wide+across, edge*tall+down, tint)
					}
				}
			}
		}
	}
	return img
}
