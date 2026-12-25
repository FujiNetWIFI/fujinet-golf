package o2

import (
	"fmt"
	"image"
	"image/color"
	"strings"

	"fujigolf/internal/proto"
)

// The words are two rows of sixteen letters under the picture: the four
// quads again, set down a second and a third time. A letter has its own
// colour. The font has the capitals, the digits and a few signs; the arrow
// is a sprite.
//
//	H12 P5 WIND >12    the hole, its par, the wind (an arrow and its speed)
//	H12 P5 45S  >12    ...the shot clock while it runs
//	H12 P5 FALL >2.5   ...on the green, how it falls
//	1W 250Y 412Y FWY   our shot: the club and its carry, the way to the pin,
//	                   the lie (tee, fairway, rough, sand, green)
//	PT 40FT 18FT       ...on the green: the gauge's length, the way to the cup
//	THOM    142Y RGH   another's shot, the name in the seat's colour
//	1W 250Y PWR 85     the gauge up
//	FAIRWAY 235Y       what the last shot did
const (
	WordCols = 16
	WordRows = 2
	WordLeft = 16 // the picture's column of the first letter: a letter is 8 wide
	ArrowCol = 11 // the letter's place the arrow stands in
)

// WordTop is the picture's row of each row of words.
var WordTop = [WordRows]int{164, 194}

// Letter is a letter of the words: a glyph and its colour.
type Letter struct{ Glyph, Ink uint8 }

// code is a letter's glyph (blank: the font has none).
var code = func() (table [128]uint8) {
	for num := range table {
		table[num] = GBlank
	}
	for at, letter := range "0123456789:$ ?LP+WERTUIOQSDFGHJKAZXCVBM.-x" {
		table[letter] = uint8(at)
	}
	table['='], table['Y'], table['N'], table['/'] = 43, 44, 45, 46
	return
}()

// Code is a letter's glyph.
func Code(letter byte) uint8 { return code[letter&127] }

// Screen is all the client has the chip show.
type Screen struct {
	Pic     Picture
	Kind    int
	Up      bool // the gauge shows
	Level   int  // ...filled to this
	Sprites [NSprites]Sprite
	Words   [WordRows][WordCols]Letter
	Arrow   Sprite // the header's: the flag's sprite, used again
}

// NewScreen is a blank one.
func NewScreen() *Screen {
	scr := &Screen{}
	for row := range scr.Words {
		scr.Clear(row)
	}
	return scr
}

// Clear empties a row of words.
func (scr *Screen) Clear(row int) {
	for col := range scr.Words[row] {
		scr.Words[row][col] = Letter{GBlank, White}
	}
}

// Text writes str from a column on, cut at the row's end.
func (scr *Screen) Text(row, col int, ink uint8, str string) {
	for num := 0; num < len(str) && col+num < WordCols; num++ {
		if col+num >= 0 {
			scr.Words[row][col+num] = Letter{Code(str[num]), ink}
		}
	}
}

// The arrows: up, up and to the right, right; the others are these turned.
var arrowArt = [3][]string{
	{"...#...", "..###..", ".#####.", "...#...", "...#...", "...#...", "...#..."},
	{"..#####", "....###", "...#.##", "..#...#", ".#.....", "#......", "......."},
	{".......", "...#...", "....##.", "#######", "....##.", "...#...", "......."},
}

// ArrowShape is the arrow for a direction (0 up, then clockwise by eighths
// of a turn; up is away from the golfer, along the view).
func ArrowShape(dir int) [8]uint8 {
	art := [8]int{0, 1, 2, 1, 0, 1, 2, 1}[dir&7]
	over, back := dir&7 >= 3 && dir&7 <= 5, dir&7 >= 5
	var rows []string
	for row := range arrowArt[art] {
		text := arrowArt[art][row]
		if over {
			text = arrowArt[art][len(arrowArt[art])-1-row]
		}
		if back {
			turned := []byte(text)
			for col := range turned {
				turned[col] = text[len(text)-1-col]
			}
			text = string(turned)
		}
		rows = append(rows, text)
	}
	return dots(rows...)
}

// Header writes the first row: the hole, its par, the shot clock (negative:
// none), and the wind (mph), or on the green (feet) its fall in tenths.
func (scr *Screen) Header(hole, par, clock int, green bool, much, dir int) {
	scr.Clear(0)
	scr.Text(0, 0, Tan, fmt.Sprintf("H%d", hole))
	scr.Text(0, 4, Tan, fmt.Sprintf("P%d", par))
	word, num := "WIND", fmt.Sprintf("%d", much)
	if green {
		word, num = "FALL", fmt.Sprintf("%d.%d", much/10, much%10)
	}
	if clock >= 0 {
		word = fmt.Sprintf("%dS", clock)
	}
	scr.Arrow = Sprite{}
	switch {
	case much > 0:
		scr.Text(0, 12, White, num)
		scr.Arrow = Sprite{On: true, X: WordLeft + 8*ArrowCol, Y: WordTop[0], Ink: White, Bits: ArrowShape(dir)}
	case green:
		scr.Text(0, 12, White, "FLAT")
	default:
		scr.Text(0, 12, White, "CALM")
	}
	if clock >= 0 {
		scr.Text(0, 7, Red, word)
	} else if much > 0 {
		scr.Text(0, 7, Cyan, word)
	}
}

// LieInk is the colour a lie's word is written in, and Lies the words.
var (
	Lies   = []string{"TEE", "FWY", "RGH", "SND", "GRN"}
	LieInk = []uint8{White, Green, Green, Tan, White}
)

// Messages is what the last shot did, in a row's sixteen letters; how far it
// went follows where there is room for it.
var Messages = [proto.NMessages]struct {
	Text  string
	Yards bool
}{
	proto.MsgFairway: {"FAIRWAY", true}, proto.MsgRough: {"ROUGH", true}, proto.MsgSand: {"SAND", true},
	proto.MsgGreen: {"GREEN", true}, proto.MsgWater: {"WATER", true}, proto.MsgOut: {"OUT OF BOUNDS", false},
	proto.MsgTree: {"OFF A TREE", true}, proto.MsgGimme: {"GIMME", false}, proto.MsgPickUp: {"PICKED UP", false},
	proto.MsgAce: {"HOLE IN ONE", false}, proto.MsgAlbatross: {"ALBATROSS", false}, proto.MsgEagle: {"EAGLE", false},
	proto.MsgBirdie: {"BIRDIE", false}, proto.MsgPar: {"PAR", false}, proto.MsgBogey: {"BOGEY", false},
	proto.MsgDouble: {"DOUBLE BOGEY", false}, proto.MsgHoled: {"IN THE HOLE", false}, proto.MsgClock: {"OUT OF TIME", false},
}

// Message writes one, for a shot of so many yards (0: they are not said).
func (scr *Screen) Message(seat, num, yards int) {
	msg := Messages[num]
	text := msg.Text
	if msg.Yards && yards > 0 {
		text = fmt.Sprintf("%s %dY", text, yards)
	}
	scr.Said(seat, text)
}

func far(dist int, feet bool) string {
	if feet {
		return fmt.Sprintf("%dFT", dist)
	}
	return fmt.Sprintf("%dY", dist)
}

// Shot writes the second row for our own shot.
func (scr *Screen) Shot(club string, carry int, putter bool, dist int, feet bool, lie int) {
	scr.Clear(1)
	scr.Text(1, 0, Cyan, club+" "+far(carry, putter))
	scr.Text(1, 8, White, far(dist, feet))
	if !feet {
		scr.Text(1, 13, LieInk[lie], Lies[lie])
	}
}

// Power writes it while the gauge is up.
func (scr *Screen) Power(club string, carry int, putter bool, power int) {
	scr.Clear(1)
	scr.Text(1, 0, Cyan, club+" "+far(carry, putter))
	scr.Text(1, 8, White, fmt.Sprintf("PWR %d", power))
}

// Other writes it for another seat's shot.
func (scr *Screen) Other(seat int, name string, dist int, feet bool, lie int) {
	scr.Clear(1)
	scr.Text(1, 0, SeatInk[seat&7], strings.ToUpper(name))
	where := far(dist, feet)
	scr.Text(1, 12-len(where), White, where)
	scr.Text(1, 13, LieInk[lie], Lies[lie])
}

// Said writes what the last shot did.
func (scr *Screen) Said(seat int, text string) {
	scr.Clear(1)
	scr.Text(1, max(0, (WordCols-len(text))/2), SeatInk[seat&7], text)
}

// What of the screen a television shows, of the picture's columns and rows.
const (
	SeenLeft = 12
	SeenW    = PicW + 2*SeenLeft
	SeenTop  = 12
	SeenH    = 230
)

// Pixels is the whole screen, SeenW by SeenH, a palette index a pixel.
func (scr *Screen) Pixels() []uint8 {
	out := make([]uint8, SeenW*SeenH)
	pic := scr.Pic
	if scr.Up {
		pic.Bands = Gutter(pic.Bands)
		gauge := Gauge(scr.Level)
		pic.Singles = append(append([]Char(nil), pic.Singles...), gauge[:]...)
	}
	inner := pic.Pixels()
	now := 0
	for row := 0; row < PicH+SeenTop; row++ {
		for now+1 < len(pic.Bands) && pic.Bands[now+1].Row <= row-SeenTop {
			now++
		}
		for col := 0; col < SeenW; col++ {
			ink := uint8(Black)
			if len(pic.Bands) > 0 {
				ink = pic.Bands[now].Back
			}
			if col >= SeenLeft && col < SeenLeft+PicW && row >= SeenTop {
				ink = inner[(row-SeenTop)*PicW+col-SeenLeft]
			}
			out[row*SeenW+col] = ink
		}
	}
	for num := NSprites - 1; num >= 0; num-- {
		scr.Sprites[num].draw(out, SeenW, SeenH, SeenLeft, SeenTop)
	}
	for row, letters := range scr.Words {
		for col, letter := range letters {
			bits := Glyph(letter.Glyph)
			for line := 0; line < charLines; line++ {
				for dot := 0; dot < 8; dot++ {
					if bits[line/2]>>(7-dot)&1 != 0 {
						out[(WordTop[row]+line+SeenTop)*SeenW+SeenLeft+WordLeft+8*col+dot] = letter.Ink
					}
				}
			}
		}
	}
	scr.Arrow.draw(out, SeenW, SeenH, SeenLeft, SeenTop)
	return out
}

// Image is pixels as a picture, each `wide` by `tall`.
func Image(pix []uint8, across, wide, tall int) *image.RGBA {
	down := len(pix) / across
	img := image.NewRGBA(image.Rect(0, 0, across*wide, down*tall))
	for spot, ink := range pix {
		rgb := Palette[ink]
		shade := color.RGBA{uint8(rgb >> 16), uint8(rgb >> 8), uint8(rgb), 255}
		for high := 0; high < tall; high++ {
			for col := 0; col < wide; col++ {
				img.SetRGBA(spot%across*wide+col, spot/across*tall+high, shade)
			}
		}
	}
	return img
}
