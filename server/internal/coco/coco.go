// Package coco is the Color Computer client's screens, kept where the
// server's tools can use them: each class's fill on the CoCo 1/2 (PMODE 3)
// and its colour on the CoCo 3 (the GIME's sixteen), the screen bytes a
// decoded scene becomes, the letters, and what a monitor shows of them.
// The client's own tables are written from these (cmd/cocogen), so
// refview's pictures and the machine's memory are the same bytes.
package coco

import (
	_ "embed"
	"image"
	"image/color"

	"fujigolf/internal/proto"
)

// ---------------------------------------------------------------------
// The CoCo 1/2: PMODE 3, colour set 0. A byte is four pixels, two bits
// each, the leftmost in the high bits; a pixel is one of four colours and
// there is no black and no white among them. A row is 32 bytes.

// A pixel's value.
const (
	Green = iota
	Yellow
	Blue
	Red
)

// VDG is what the MC6847 shows for a pixel's value (MAME's measured
// palette, src/devices/video/mc6847.cpp).
var VDG = [4]color.RGBA{
	{0x30, 0xD2, 0x00, 255},
	{0xC1, 0xE5, 0x00, 255},
	{0x4C, 0x3A, 0xB4, 255},
	{0x9A, 0x32, 0x36, 255},
}

// VDGCodes is the four colours as the GIME's codes: the CoCo 1/2's program
// on a CoCo 3, whose own palette at power-on is a composite monitor's
// whatever is plugged in. Green is the code the GIME's border is in that
// mode ($12, not the palette's to change), so that the fairway and the
// border are one green, as the VDG's are.
func VDGCodes(cmp bool) [4]uint8 {
	var out [4]uint8
	for i, c := range VDG {
		out[i] = Code(uint32(c.R)<<16|uint32(c.G)<<8|uint32(c.B), cmp)
	}
	out[Green] = 0x12
	return out
}

// Cols2 and Rows2 are the screen in bytes and rows; W2 its pixels a row.
const (
	Cols2 = 32
	Rows2 = 192
	W2    = Cols2 * 4
)

// Fill2 is a class on the CoCo 1/2: a byte for each of four rows, so a
// fill is a pattern four pixels wide and four rows high, of any of the
// four colours. Row y of the screen shows Fill2[y&3].
type Fill2 [4]byte

// row2 is four pixels' values as a byte.
func row2(a, b, c, d uint8) byte { return a<<6 | b<<4 | c<<2 | d }

// solid2 is one colour.
func solid2(c uint8) Fill2 {
	b := row2(c, c, c, c)
	return Fill2{b, b, b, b}
}

// mix2 is colour a with colour b where a row's pattern has a bit set (bit 3
// the leftmost pixel).
func mix2(a, b uint8, pat ...uint8) Fill2 {
	var f Fill2
	for y := range f {
		var px [4]uint8
		for x := range px {
			px[x] = a
			if pat[y]>>(3-x)&1 != 0 {
				px[x] = b
			}
		}
		f[y] = row2(px[0], px[1], px[2], px[3])
	}
	return f
}

// PMode3 is each class's fill. The fairway is the mode's green; the rough
// is green with a blue pixel in four, and the putting surface green
// checked with yellow: darker and lighter than it. Sand is yellow flecked
// with red, the sky blue, and water blue flecked with yellow so that it is
// not the sky's. A crown is green checked with blue; the pines and the
// shade are the two dark colours checked, and a trunk is red. The ground's
// classes differ on every row: a strip one row high must not land on a row
// that hides it.
var PMode3 = [proto.NClasses]Fill2{
	proto.CSky:     solid2(Blue),
	proto.CRough:   mix2(Green, Blue, 0x8, 0x2, 0x8, 0x2),
	proto.CFairway: solid2(Green),
	proto.CGreen:   mix2(Green, Yellow, 0xA, 0x5, 0xA, 0x5),
	proto.CSand:    mix2(Yellow, Red, 0x8, 0x0, 0x2, 0x0),
	proto.CWater:   mix2(Blue, Yellow, 0x8, 0x0, 0x2, 0x0),
	proto.CLeaf:    mix2(Green, Blue, 0xA, 0x5, 0xA, 0x5),
	proto.CDark:    mix2(Blue, Red, 0xA, 0x5, 0xA, 0x5),
	proto.CTrunk:   solid2(Red),
	proto.CCup:     solid2(Blue),
}

// MapClass2 is the class the CoCo 1/2 paints c as on the map: a tree's
// crown is the rough's two colours, which the shade tells apart in a view
// and nothing does from above, so there every tree is dark.
func MapClass2(c uint8) uint8 {
	if c == proto.CLeaf {
		return proto.CDark
	}
	return c
}

// Artifact is the other screen the CoCo 1/2 could have used, kept for the
// comparison sheets only: PMODE 4, where a pair of dots shows as black,
// blue, orange or white on an NTSC television (and as two dots on any
// other screen). MAME's values for the mode's black and buff, and its
// artifact blue and orange between them.
var Artifact = [4]color.RGBA{
	{0x26, 0x30, 0x16, 255},
	{0x26, 0x7C, 0xAD, 255},
	{0xBF, 0x7C, 0x16, 255},
	{0xBF, 0xC8, 0xAD, 255},
}

// A pair's value in that mode.
const (
	ABlack = iota
	ABlue
	AOrange
	AWhite
)

// PMode4 is each class's fill in artifact colours: there is no green to
// be had, so the grass is the orange and the black.
var PMode4 = [proto.NClasses]Fill2{
	proto.CSky:     solid2(ABlue),
	proto.CRough:   mix2(AOrange, ABlack, 0xA, 0x5, 0xA, 0x5),
	proto.CFairway: solid2(AOrange),
	proto.CGreen:   mix2(AOrange, AWhite, 0xA, 0x5, 0xA, 0x5),
	proto.CSand:    solid2(AWhite),
	proto.CWater:   mix2(ABlue, ABlack, 0xA, 0x5, 0xA, 0x5),
	proto.CLeaf:    mix2(ABlack, AOrange, 0x8, 0x2, 0x8, 0x2),
	proto.CDark:    solid2(ABlack),
	proto.CTrunk:   solid2(ABlack),
	proto.CCup:     solid2(ABlack),
}

// Page2 is the bytes a picture of classes becomes with fills f: h rows of
// w/4 bytes.
func Page2(f *[proto.NClasses]Fill2, pix []uint8, w, h int, onMap bool) []byte {
	cols := w / 4
	page := make([]byte, cols*h)
	for y := 0; y < h; y++ {
		for x := 0; x < w; x++ {
			c := pix[y*w+x]
			if onMap {
				c = MapClass2(c)
			}
			sh := uint(6 - 2*(x&3))
			page[y*cols+x/4] |= f[c][y&3] & (3 << sh)
		}
	}
	return page
}

// Put2 sets one pixel of a screen (or a page) of cols bytes a row.
func Put2(scr []byte, cols, x, y int, v uint8) {
	if x < 0 || y < 0 || x >= cols*4 || (y+1)*cols > len(scr) {
		return
	}
	sh := uint(6 - 2*(x&3))
	scr[y*cols+x/4] = scr[y*cols+x/4]&^(3<<sh) | v<<sh
}

// Get2 is a pixel's value.
func Get2(scr []byte, cols, x, y int) uint8 {
	return scr[y*cols+x/4] >> uint(6-2*(x&3)) & 3
}

//go:embed font3.bin
var font3 []byte // ASCII 32-95, eight rows each, a nibble a row: three pixels and a gap, bit 3 the left (^ and \\ are arrows up and down)

// Glyph2 is the four pixels of character ch's row r as a mask (bit 3 the
// leftmost): the CoCo 1/2's letters are three pixels wide in a cell of
// four, so a row of the screen holds 32.
func Glyph2(ch byte, r int) uint8 {
	if ch >= 0x1C && ch < 0x20 { // the stick's and the wind's arrows: up, down, left, right
		ch = "^\\<>"[ch-0x1C]
	}
	if ch >= 'a' && ch <= 'z' {
		ch -= 0x20
	}
	if ch < 0x20 || ch > 0x5F || r < 0 || r > 7 {
		return 0
	}
	return font3[int(ch-0x20)*8+r]
}

// Text2 writes s on text row `row` from column col, in ink on ground: a
// letter is one byte of each of eight rows.
func Text2(scr []byte, row, col int, s string, ink, ground uint8) {
	for i := 0; i < len(s) && col+i < Cols2; i++ {
		for r := 0; r < 8; r++ {
			m := Glyph2(s[i], r)
			var px [4]uint8
			for x := range px {
				px[x] = ground
				if m>>(3-x)&1 != 0 {
					px[x] = ink
				}
			}
			scr[(row*8+r)*Cols2+col+i] = row2(px[0], px[1], px[2], px[3])
		}
	}
}

// Row2 fills text row `row` with the ground colour.
func Row2(scr []byte, row int, ground uint8) {
	b := row2(ground, ground, ground, ground)
	for i := row * 8 * Cols2; i < (row+1)*8*Cols2; i++ {
		scr[i] = b
	}
}

// Picture2 is what a screen shows of h rows of cols bytes, in palette pal
// (VDG, or Artifact), each pixel 5k screen pixels wide and 3k high (the
// mode's pixel is 1.7 wide), with a border of the mode's border colour.
func Picture2(scr []byte, cols, h int, pal *[4]color.RGBA, border int, k int) *image.RGBA {
	edge := pal[Green] // PMODE 3's border is green; PMODE 4's, with buff, is buff
	if pal == &Artifact {
		edge = pal[AWhite]
	}
	return paint(cols*4, h, 5*k, 3*k, 1, border*k, edge, func(x, y int) color.RGBA {
		return pal[Get2(scr, cols, x, y)]
	})
}

// ---------------------------------------------------------------------
// The CoCo 3: the GIME's 320 pixels a row of any of sixteen colours, a
// byte two pixels, the left one in the high bits. A row is 160 bytes.

const (
	Cols3 = 160
	Rows3 = 200
	W3    = Cols3 * 2
)

// The CoCo 3's palette slots. The classes have one each (a class is its
// slot's colour, all of it), and what moves and the words have the rest.
const (
	P3Black = iota
	P3Sky
	P3Rough
	P3Fairway
	P3Green
	P3Sand
	P3Water
	P3Leaf
	P3Dark
	P3Trunk
	P3White
	P3Red
	P3Skin
	P3Navy
	P3Grey
	P3Gold
)

// Palette3 is each slot's colour as wanted; the GIME's nearest for an RGB
// monitor and for a composite one are RGB3 and Cmp3.
var Palette3 = [16]uint32{
	P3Black:   0x000000,
	P3Sky:     0x55AAFF,
	P3Rough:   0x00AA00,
	P3Fairway: 0x55FF55,
	P3Green:   0xAAFF55,
	P3Sand:    0xFFFFAA,
	P3Water:   0x0055FF,
	P3Leaf:    0x005500,
	P3Dark:    0x000000,
	P3Trunk:   0xAA5500,
	P3White:   0xFFFFFF,
	P3Red:     0xFF0000,
	P3Skin:    0xFFAA55,
	P3Navy:    0x0000AA,
	P3Grey:    0xAAAAAA,
	P3Gold:    0xFFFF55,
}

// Class3 is each class's slot.
var Class3 = [proto.NClasses]uint8{
	proto.CSky: P3Sky, proto.CRough: P3Rough, proto.CFairway: P3Fairway, proto.CGreen: P3Green,
	proto.CSand: P3Sand, proto.CWater: P3Water, proto.CLeaf: P3Leaf, proto.CDark: P3Dark,
	proto.CTrunk: P3Trunk, proto.CCup: P3Black,
}

// composite is what a composite monitor shows for each of the GIME's 64
// codes (MAME's measured table, src/mame/trs/gime.cpp, the normal phase).
var composite = [64]uint32{
	0x000000, 0x004c00, 0x004300, 0x0a3100, 0x2f1b00, 0x550100, 0x6c0000, 0x770006,
	0x71004b, 0x5c008b, 0x3b00b8, 0x1100ca, 0x001499, 0x002c62, 0x004011, 0x004b00,
	0x2d2d2d, 0x069800, 0x288f00, 0x537d00, 0x786700, 0xa04c00, 0xb63402, 0xc3224c,
	0xbd1693, 0xa814d5, 0x881cfe, 0x5e2cff, 0x105ee9, 0x0076b2, 0x008b60, 0x009618,
	0x747474, 0x41d714, 0x62cf00, 0x8ebd00, 0xb4a700, 0xdd8c01, 0xf5733a, 0xfe6085,
	0xfd53ce, 0xe950ff, 0xc958ff, 0x9e67ff, 0x4e9aff, 0x36b3f7, 0x26c9a3, 0x2bd558,
	0xfdfdfe, 0x88e85a, 0xa1e03f, 0xbed238, 0xd8c342, 0xf1b161, 0xfea08d, 0xfe95bf,
	0xfd8ef1, 0xef8eff, 0xd895ff, 0xb9a1ff, 0x86c4ff, 0x78d4f2, 0x71e2b6, 0xffffff,
}

func rgbOf(v uint32) color.RGBA { return color.RGBA{uint8(v >> 16), uint8(v >> 8), uint8(v), 255} }

// Shown is what a monitor shows for one of the GIME's codes: an RGB
// monitor has two bits a gun (the code's bits are R1 G1 B1 R0 G0 B0).
func Shown(code uint8, cmp bool) color.RGBA {
	if cmp {
		return rgbOf(composite[code&63])
	}
	lv := [4]uint8{0, 85, 170, 255}
	return color.RGBA{lv[code>>4&2|code>>2&1], lv[code>>3&2|code>>1&1], lv[code>>2&2|code&1], 255}
}

// dist is a cheap perceptual distance (redmean).
func dist(a, b color.RGBA) float64 {
	rm := (float64(a.R) + float64(b.R)) / 2
	dr, dg, db := float64(a.R)-float64(b.R), float64(a.G)-float64(b.G), float64(a.B)-float64(b.B)
	return (2+rm/256)*dr*dr + 4*dg*dg + (2+(255-rm)/256)*db*db
}

// Code is the GIME's code nearest to colour v on an RGB monitor, or on a
// composite one.
func Code(v uint32, cmp bool) uint8 {
	best, at := -1.0, uint8(0)
	for c := 0; c < 64; c++ {
		if d := dist(Shown(uint8(c), cmp), rgbOf(v)); best < 0 || d < best {
			best, at = d, uint8(c)
		}
	}
	return at
}

// Codes3 is the palette as the GIME's sixteen codes for one kind of
// monitor.
func Codes3(cmp bool) [16]uint8 {
	var out [16]uint8
	for i, v := range Palette3 {
		out[i] = Code(v, cmp)
	}
	if cmp { // (its nearest to that grey is a lavender: the plain grey under it)
		out[P3Grey] = 32
	}
	return out
}

// MapClass3 is the class the CoCo 3 paints c as on the map.
func MapClass3(c uint8) uint8 { return c }

// Page3 is the bytes a picture of classes becomes: h rows of w/2 bytes.
func Page3(pix []uint8, w, h int, onMap bool) []byte {
	cols := w / 2
	page := make([]byte, cols*h)
	for i, c := range pix {
		if onMap {
			c = MapClass3(c)
		}
		Put3(page, cols, i%w, i/w, Class3[c])
	}
	return page
}

// Put3 sets one pixel of a screen (or a page) of cols bytes a row.
func Put3(scr []byte, cols, x, y int, v uint8) {
	if x < 0 || y < 0 || x >= cols*2 || (y+1)*cols > len(scr) {
		return
	}
	if x&1 == 0 {
		scr[y*cols+x/2] = scr[y*cols+x/2]&0x0F | v<<4
	} else {
		scr[y*cols+x/2] = scr[y*cols+x/2]&0xF0 | v
	}
}

// Get3 is a pixel's slot.
func Get3(scr []byte, cols, x, y int) uint8 {
	b := scr[y*cols+x/2]
	if x&1 == 0 {
		return b >> 4
	}
	return b & 15
}

//go:embed font8.bin
var font8 []byte // ASCII 32-127, eight rows of eight pixels, bit 7 the left

// Glyph3 is the eight pixels of character ch's row r, bit 7 the leftmost:
// 40 letters a row.
func Glyph3(ch byte, r int) uint8 {
	if ch >= 0x1C && ch < 0x20 { // the arrows: drawn where the braces, the bar and the tilde were
		ch += 0x7B - 0x1C
	}
	if ch < 0x20 || ch > 0x7F || r < 0 || r > 7 {
		return 0
	}
	return font8[int(ch-0x20)*8+r]
}

// Text3 writes s on text row `row` from column col, in ink on ground.
func Text3(scr []byte, row, col int, s string, ink, ground uint8) {
	for i := 0; i < len(s) && col+i < W3/8; i++ {
		for r := 0; r < 8; r++ {
			m := Glyph3(s[i], r)
			for x := 0; x < 8; x++ {
				v := ground
				if m>>(7-x)&1 != 0 {
					v = ink
				}
				Put3(scr, Cols3, (col+i)*8+x, row*8+r, v)
			}
		}
	}
}

// Picture3 is what a monitor shows of h rows of cols bytes: an RGB one, or
// a composite one. A pixel is 5k screen pixels wide and 6k high, the whole
// then halved (the mode's pixel is 0.86 wide), in a black border.
func Picture3(scr []byte, cols, h int, cmp bool, border int, k int) *image.RGBA {
	codes := Codes3(cmp)
	var pal [16]color.RGBA
	for i, c := range codes {
		pal[i] = Shown(c, cmp)
	}
	return paint(cols*2, h, 5*k, 6*k, 2, border*k, pal[P3Black], func(x, y int) color.RGBA {
		return pal[Get3(scr, cols, x, y)]
	})
}

// paint draws w by h pixels, each pw by ph screen pixels, inside a border
// `border` screen pixels wide, and then shrinks the whole by `down` (each
// screen pixel the mean of down by down).
func paint(w, h, pw, ph, down, border int, edge color.RGBA, at func(x, y int) color.RGBA) *image.RGBA {
	border *= down
	big := image.NewRGBA(image.Rect(0, 0, w*pw+2*border, h*ph+2*border))
	for i := 0; i < len(big.Pix); i += 4 {
		big.Pix[i], big.Pix[i+1], big.Pix[i+2], big.Pix[i+3] = edge.R, edge.G, edge.B, 255
	}
	for y := 0; y < h; y++ {
		for x := 0; x < w; x++ {
			c := at(x, y)
			for j := 0; j < ph; j++ {
				o := big.PixOffset(border+x*pw, border+y*ph+j)
				for i := 0; i < pw; i++ {
					big.Pix[o], big.Pix[o+1], big.Pix[o+2], big.Pix[o+3] = c.R, c.G, c.B, 255
					o += 4
				}
			}
		}
	}
	if down <= 1 {
		return big
	}
	b := big.Bounds()
	out := image.NewRGBA(image.Rect(0, 0, b.Dx()/down, b.Dy()/down))
	for y := 0; y < out.Bounds().Dy(); y++ {
		for x := 0; x < out.Bounds().Dx(); x++ {
			var r, g, bl int
			for j := 0; j < down; j++ {
				for i := 0; i < down; i++ {
					o := big.PixOffset(x*down+i, y*down+j)
					r, g, bl = r+int(big.Pix[o]), g+int(big.Pix[o+1]), bl+int(big.Pix[o+2])
				}
			}
			n := down * down
			out.SetRGBA(x, y, color.RGBA{uint8(r / n), uint8(g / n), uint8(bl / n), 255})
		}
	}
	return out
}
