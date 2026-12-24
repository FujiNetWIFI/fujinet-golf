// Package apple2 is the Apple II client's picture, kept where the server's
// tools can use it: each class's fill in hi-res and in double hi-res, the
// page bytes a decoded scene becomes, and the screens that show them. The
// client's own tables are written from these (Tables), so refview's
// pictures and the machine's memory are the same bytes.
package apple2

import (
	"image"
	"image/color"

	"fujigolf/internal/proto"
)

// A hi-res byte is seven dots and a palette bit: with it clear a lone dot
// is violet (an even column) or green (odd), with it set blue or orange.
// Dots side by side are white whatever the bit. So a class whose fill has
// colour belongs to one half, and a class of black and white to either.
const (
	HalfA  = iota // palette bit clear: violet, green
	HalfB         // palette bit set: blue, orange
	Either        // black and white only
)

// HGRFill is a class in hi-res: its half, and four rows of dots. A row is
// eight dots across, bit 7 the dot whose x is a multiple of 8.
type HGRFill struct {
	Half uint8
	Rows [4]uint8
}

// HGR is each class's fill. Green things are half A, from the pines' near
// black up to the green's green and white; blue things are half B. The
// sand, the trunks and the cup are black and white, so they sit beside
// either, and the cup's black is the outline where the halves meet.
var HGR = [proto.NClasses]HGRFill{
	proto.CSky:     {HalfB, [4]uint8{0xAA, 0xAA, 0xAA, 0xAA}},  // blue
	proto.CRough:   {HalfA, [4]uint8{0x54, 0x45, 0x54, 0x45}},  // green, a pixel in four black
	proto.CFairway: {HalfA, [4]uint8{0x55, 0x55, 0x55, 0x55}},  // green
	proto.CGreen:   {HalfA, [4]uint8{0x77, 0xDD, 0x77, 0xDD}},  // green and white, checked
	proto.CSand:    {Either, [4]uint8{0xFF, 0xCF, 0xFF, 0xFC}}, // white, dotted black
	proto.CWater:   {HalfB, [4]uint8{0x88, 0x22, 0x88, 0x22}},  // blue and black, checked
	proto.CLeaf:    {HalfA, [4]uint8{0x44, 0x11, 0x44, 0x11}},  // green and black, checked
	proto.CDark:    {HalfA, [4]uint8{0x40, 0x00, 0x04, 0x00}},  // black, a green dot here and there
	proto.CTrunk:   {Either, [4]uint8{0, 0, 0, 0}},
	proto.CCup:     {Either, [4]uint8{0, 0, 0, 0}},
}

// HGRMono is each class's fill for a screen of one colour, where the dots
// are only light and dark: the sky all lit, the grass darker by its kind,
// the water in rows, the trees dark. No class has a half, so nothing is
// outlined.
var HGRMono = [proto.NClasses]HGRFill{
	proto.CSky:     {Either, [4]uint8{0xFF, 0xFF, 0xFF, 0xFF}},
	proto.CRough:   {Either, [4]uint8{0x55, 0xAA, 0x55, 0xAA}},
	proto.CFairway: {Either, [4]uint8{0x77, 0xFF, 0xDD, 0xFF}},
	proto.CGreen:   {Either, [4]uint8{0x77, 0xFF, 0xFF, 0xFF}},
	proto.CSand:    {Either, [4]uint8{0x66, 0x99, 0x66, 0x99}},
	proto.CWater:   {Either, [4]uint8{0x00, 0xFF, 0x00, 0xFF}},
	proto.CLeaf:    {Either, [4]uint8{0x11, 0x44, 0x11, 0x44}},
	proto.CDark:    {Either, [4]uint8{0, 0, 0, 0}},
	proto.CTrunk:   {Either, [4]uint8{0, 0, 0, 0}},
	proto.CCup:     {Either, [4]uint8{0, 0, 0, 0}},
}

// HGRMasks is the classes each half can show with these fills, a bit a
// class: what a hi-res client's HELLO says.
func HGRMasks(fills *[proto.NClasses]HGRFill) (a, b int) {
	for c, f := range fills {
		if f.Half != HalfB {
			a |= 1 << c
		}
		if f.Half != HalfA {
			b |= 1 << c
		}
	}
	return a, b
}

// HGRByte is the fill's byte for class c in row y, byte column col: its
// dots there, and the palette bit when the class is half B's. The client's
// table is these, for y&3 and col&7.
func HGRByte(fills *[proto.NClasses]HGRFill, c uint8, y, col int) byte {
	f := fills[c]
	var b byte
	for i := 0; i < 7; i++ {
		if f.Rows[y&3]>>(7-uint((7*col+i)&7))&1 != 0 {
			b |= 1 << i
		}
	}
	if f.Half == HalfB {
		b |= 0x80
	}
	return b
}

// HGRMapClass is the class a hi-res map paints class c as: a view's leaf
// is told from the rough by the shade and the sky behind it, and from
// above by nothing, so on the map the trees are all dark.
func HGRMapClass(c uint8) uint8 {
	if c == proto.CLeaf {
		return proto.CDark
	}
	return c
}

// HGRPage is the hi-res page for a picture of classes, w dots wide (a
// multiple of 7): h rows of w/7 bytes. A byte is each of its classes'
// fills where that class's dots are, and the palette bit of any of them.
// onMap: the picture is the map (HGRMapClass).
func HGRPage(fills *[proto.NClasses]HGRFill, pix []uint8, w, h int, onMap bool) []byte {
	cols := w / 7
	page := make([]byte, cols*h)
	for y := 0; y < h; y++ {
		for col := 0; col < cols; col++ {
			var b byte
			for i := 0; i < 7; i++ {
				c := pix[y*w+7*col+i]
				if onMap {
					c = HGRMapClass(c)
				}
				b |= HGRByte(fills, c, y, col) & (1<<i | 0x80)
			}
			page[y*cols+col] = b
		}
	}
	return page
}

// The sixteen double hi-res colours, numbered by their four dots (the first
// dot the high bit).
const (
	Black = iota
	Magenta
	Brown
	Orange
	DarkGreen
	Grey1
	Green
	Yellow
	DarkBlue
	Violet
	Grey2
	Pink
	MediumBlue
	LightBlue
	Aqua
	White
)

// DHGRFill is a class in double hi-res: colour A, or A and B checked (A
// where x+y is even).
type DHGRFill struct{ A, B uint8 }

// DHGR is each class's fill. Two colours checked are a dot apart, so a
// composite screen shows their mix and no third colour.
var DHGR = [proto.NClasses]DHGRFill{
	proto.CSky:     {MediumBlue, MediumBlue},
	proto.CRough:   {DarkGreen, Green},
	proto.CFairway: {Green, Green},
	proto.CGreen:   {Green, Yellow},
	proto.CSand:    {Yellow, White},
	proto.CWater:   {DarkBlue, DarkBlue},
	proto.CLeaf:    {DarkGreen, DarkGreen},
	proto.CDark:    {DarkGreen, Black},
	proto.CTrunk:   {Brown, Brown},
	proto.CCup:     {Black, Black},
}

// DHGRColour is the colour of class c at x, y.
func DHGRColour(c uint8, x, y int) uint8 {
	if (x+y)&1 != 0 {
		return DHGR[c].B
	}
	return DHGR[c].A
}

// DHGRPage is the double hi-res page for a picture of classes, w pixels
// wide (a multiple of 7): the auxiliary and the main memory's h rows of
// w/7*2 bytes each. A pixel is four dots, and the dots go seven to a byte,
// auxiliary byte first.
func DHGRPage(pix []uint8, w, h int) (aux, main []byte) {
	cols := w / 7 * 2
	aux, main = make([]byte, cols*h), make([]byte, cols*h)
	for y := 0; y < h; y++ {
		for x := 0; x < w; x++ {
			DHGRPlot(aux, main, cols, x, y, DHGRColour(pix[y*w+x], x, y))
		}
	}
	return aux, main
}

// DHGRPlot sets pixel x, y of a page of cols bytes a row to colour v.
func DHGRPlot(aux, main []byte, cols, x, y int, v uint8) {
	if x < 0 || y < 0 || x*4+3 >= cols*14 || (y+1)*cols > len(aux) {
		return
	}
	for k := 0; k < 4; k++ {
		d := 4*x + k
		m := main
		if d/7&1 == 0 {
			m = aux
		}
		at, bit := y*cols+d/14, byte(1)<<(d%7)
		if v>>(3-k)&1 != 0 {
			m[at] |= bit
		} else {
			m[at] &^= bit
		}
	}
}

// HGRDots sets (or clears) n dots of a hi-res page from x, y: how the
// client draws what moves, in white and black, which every byte can show.
func HGRDots(page []byte, cols, x, y, n int, on bool) {
	for ; n > 0; n, x = n-1, x+1 {
		if x < 0 || y < 0 || x >= cols*7 || (y+1)*cols > len(page) {
			continue
		}
		if on {
			page[y*cols+x/7] |= 1 << (x % 7)
		} else {
			page[y*cols+x/7] &^= 1 << (x % 7)
		}
	}
}

// Signal is a picture as the video signal's dots: 560 a row, each on or
// off. A colour screen makes a dot's colour of the four dots around it,
// each counted by where it falls in the colour clock (Phase is the first
// dot's place in it).
type Signal struct {
	W, H  int
	Phase int
	On    []bool
}

// HGRSignal is the signal a hi-res page makes: a dot is two of the signal's,
// half a dot later in a byte with its palette bit set.
func HGRSignal(page []byte, cols, h int) *Signal {
	s := &Signal{W: cols * 14, H: h, Phase: 3, On: make([]bool, cols*14*h)}
	for y := 0; y < h; y++ {
		for col := 0; col < cols; col++ {
			b := page[y*cols+col]
			for i := 0; i < 7; i++ {
				if b>>i&1 == 0 {
					continue
				}
				at := 2*(7*col+i) + int(b>>7)
				s.On[y*s.W+at] = true
				if at+1 < s.W {
					s.On[y*s.W+at+1] = true
				}
			}
		}
	}
	return s
}

// DHGRSignal is the signal a double hi-res page makes: its bits, the
// auxiliary byte's seven then the main byte's.
func DHGRSignal(aux, main []byte, cols, h int) *Signal {
	s := &Signal{W: cols * 14, H: h, On: make([]bool, cols*14*h)}
	for y := 0; y < h; y++ {
		for col := 0; col < cols; col++ {
			for i := 0; i < 7; i++ {
				s.On[y*s.W+14*col+i] = aux[y*cols+col]>>i&1 != 0
				s.On[y*s.W+14*col+7+i] = main[y*cols+col]>>i&1 != 0
			}
		}
	}
	return s
}

// Palette is the sixteen colours on a screen (AppleWin's values).
var Palette = [16]color.RGBA{
	{0x00, 0x00, 0x00, 255}, {0x9D, 0x09, 0x66, 255}, {0x55, 0x55, 0x00, 255}, {0xF2, 0x5E, 0x00, 255},
	{0x00, 0x80, 0x00, 255}, {0x80, 0x80, 0x80, 255}, {0x38, 0xCB, 0x00, 255}, {0xD5, 0xD5, 0x1A, 255},
	{0x2A, 0x2A, 0xE5, 255}, {0xC7, 0x34, 0xFF, 255}, {0xC0, 0xC0, 0xC0, 255}, {0xFF, 0x89, 0xE5, 255},
	{0x0D, 0xA1, 0xFF, 255}, {0xAA, 0xAA, 0xFF, 255}, {0x62, 0xF6, 0x99, 255}, {0xFF, 0xFF, 0xFF, 255},
}

// The screens a picture can be looked at on.
const (
	Composite = "" // a colour monitor or a television on the composite signal
	RGB       = "rgb"
	Mono      = "mono"
)

// window is the colour number of the four dots from x: each dot's bit is
// its place in the colour clock.
func (s *Signal) window(x, y int) uint8 {
	var v uint8
	for k := x; k < x+4; k++ {
		if k >= 0 && k < s.W && s.On[y*s.W+k] {
			v |= 8 >> uint((k+s.Phase)&3)
		}
	}
	return v
}

// Picture paints the signal as a screen shows it, every dot `scale` pixels
// wide and a row twice that tall. A composite screen slides the four-dot
// window along, so colours bleed at their edges; an RGB one takes each
// pixel's four dots alone; a one-colour screen shows the dots.
func (s *Signal) Picture(screen string, scale int) *image.RGBA {
	scale = max(1, scale)
	img := image.NewRGBA(image.Rect(0, 0, s.W*scale, s.H*2*scale))
	for y := 0; y < s.H; y++ {
		for x := 0; x < s.W; x++ {
			var c color.RGBA
			switch screen {
			case Mono:
				if s.On[y*s.W+x] {
					c = color.RGBA{0x40, 0xFF, 0x70, 255}
				} else {
					c = color.RGBA{0x00, 0x18, 0x08, 255}
				}
			case RGB:
				c = Palette[s.window(x&^3, y)]
			default:
				c = Palette[s.window(x-1, y)]
			}
			for j := 0; j < 2*scale; j++ {
				for i := 0; i < scale; i++ {
					img.SetRGBA(x*scale+i, y*2*scale+j, c)
				}
			}
		}
	}
	return img
}
