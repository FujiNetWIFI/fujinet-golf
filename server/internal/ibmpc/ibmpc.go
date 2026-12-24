// Package ibmpc is the IBM PC client's picture (src/msdos), kept where the
// server's tools can use it: each class's fill on each of the three
// screens, the pixel values a decoded scene becomes, the things that move
// over it, and the screens that show them. The client's own tables are
// written from these (cmd/pcgen), so refview's pictures and the machine's
// screen memory are the same bytes.
//
// Three programs, one picture of 320 by 168 classes:
//
//	CGA  mode 4: two bits a pixel, four colours; a class is a dither of them
//	JR   the PCjr's and the Tandy 1000's mode 9: four bits a pixel, the
//	     sixteen RGBI colours; a class is one of them or two, checked
//	VGA  mode 13h (VGA and MCGA): a byte a pixel; a class is a ramp of the
//	     DAC's colours down the rows, with a grain
package ibmpc

import (
	"image"
	"image/color"

	"fujigolf/internal/proto"
)

const (
	W       = 320 // the picture, and the screen, across
	H       = 168 // the picture's rows
	Top     = 8   // the picture's first screen line: a row of words is above it
	ScreenH = 200
	Cols    = 40 // letters across
	Rows    = 25 // ...and down: row 0 above the picture, rows 22-24 under it
	Under   = 22 // the first row of words under the picture
)

// Ver is one of the three programs.
type Ver int

const (
	CGA Ver = iota
	JR
	VGA
)

func (v Ver) String() string { return [...]string{"cga", "jr", "vga"}[v] }

// RGBI is the sixteen colours of a CGA, a PCjr or a Tandy 1000 (and a VGA's
// first sixteen): intensity, red, green, blue, with the dark yellow made
// brown as an RGB monitor makes it.
var RGBI = [16]uint32{
	0x000000, 0x0000AA, 0x00AA00, 0x00AAAA, 0xAA0000, 0xAA00AA, 0xAA5500, 0xAAAAAA,
	0x555555, 0x5555FF, 0x55FF55, 0x55FFFF, 0xFF5555, 0xFF55FF, 0xFFFF55, 0xFFFFFF,
}

func rgb(v uint32) color.RGBA { return color.RGBA{uint8(v >> 16), uint8(v >> 8), uint8(v), 255} }

// Grid is a fill four pixels square: Grid[y&3][x&3] is the pixel's value
// (a CGA colour 0-3, or one of the sixteen).
type Grid [4][4]uint8

// Solid is all a.
func Solid(a uint8) Grid {
	return Grid{{a, a, a, a}, {a, a, a, a}, {a, a, a, a}, {a, a, a, a}}
}

// Check is a and b, checked.
func Check(a, b uint8) Grid {
	return Grid{{a, b, a, b}, {b, a, b, a}, {a, b, a, b}, {b, a, b, a}}
}

// Dots is a with a quarter of its pixels b.
func Dots(a, b uint8) Grid {
	return Grid{{b, a, b, a}, {a, a, a, a}, {a, b, a, b}, {a, a, a, a}}
}

// Few is a with one pixel in eight b.
func Few(a, b uint8) Grid {
	return Grid{{b, a, a, a}, {a, a, a, a}, {a, a, b, a}, {a, a, a, a}}
}

// Lines is a, every fourth row dashed with b.
func Lines(a, b uint8) Grid {
	return Grid{{a, a, a, a}, {b, b, a, a}, {a, a, a, a}, {a, a, b, b}}
}

// Mode is a program and, for CGA, the palette and fills it draws with.
type Mode struct {
	Ver   Ver
	Set   *CGASet               // CGA only
	Fills *[proto.NClasses]Grid // the sixteen's fills, if not JRFills (a look to compare)
}

func (m Mode) jrFills() *[proto.NClasses]Grid {
	if m.Fills != nil {
		return m.Fills
	}
	return &JRFills
}

// Things is the pixel values of what moves over the picture, and of the
// words: each screen's own.
type Things struct {
	Ball, Edge  uint8 // the ball, and the dark beside it
	Pole, Flag  uint8
	Aim         uint8
	Ink, Paper  uint8 // the words under the picture
	Head, HeadP uint8 // the row of words above it: ink, paper
	Rail, Tick  uint8 // the gauge's rails; its ticks and lines
	Hollow      uint8 // ...and the inside of it, not filled
	Zone        [GaugeZones]uint8
}

// Things says this mode's.
func (m Mode) Things() Things {
	switch m.Ver {
	case CGA:
		return m.Set.Things
	case JR:
		return JRThings
	}
	return VGAThings
}

// Palette is the colour of each pixel value on this mode's screen.
func (m Mode) Palette() []color.RGBA {
	switch m.Ver {
	case CGA:
		p := make([]color.RGBA, 4)
		for i, c := range m.Set.Colours() {
			p[i] = rgb(RGBI[c])
		}
		return p
	case JR:
		p := make([]color.RGBA, 16)
		for i := range p {
			p[i] = rgb(RGBI[i])
		}
		return p
	}
	p := make([]color.RGBA, 256)
	for i, c := range DAC {
		p[i] = color.RGBA{c[0]<<2 | c[0]>>4, c[1]<<2 | c[1]>>4, c[2]<<2 | c[2]>>4, 255}
	}
	return p
}

// Picture is the pixel values of a picture of classes (W*H of them): what
// the client's decoder leaves on the screen. horizon is the scene's (-1:
// above the picture) and kind its kind (proto.Sk*): VGA shades by them.
func (m Mode) Picture(pix []uint8, horizon, kind int) []uint8 {
	out := make([]uint8, W*H)
	var rows *VGARows
	if m.Ver == VGA {
		rows = NewVGARows(horizon, kind)
	}
	for y := 0; y < H; y++ {
		for x := 0; x < W; x++ {
			c := pix[y*W+x]
			if c >= proto.NClasses {
				c = 0
			}
			switch m.Ver {
			case CGA:
				out[y*W+x] = m.Set.Fills[c][y&3][x&3]
			case JR:
				out[y*W+x] = m.jrFills()[c][y&3][x&3]
			default:
				out[y*W+x] = rows.Colour(c, x, y)
			}
		}
	}
	return out
}

// RowBytes is how many bytes a row of the screen is.
func (v Ver) RowBytes() int { return [...]int{W / 4, W / 2, W}[v] }

// Pack is rows of pixel values as the screen's bytes, a row after the
// other (the screen itself keeps CGA's rows in two banks and mode 9's in
// four: LineOffset): CGA four pixels a byte, the leftmost in the high two
// bits; mode 9 two, the left one in the high nibble; mode 13h one.
func (v Ver) Pack(vals []uint8) []byte {
	switch v {
	case CGA:
		out := make([]byte, len(vals)/4)
		for i, p := range vals {
			out[i/4] |= (p & 3) << (6 - 2*uint(i&3))
		}
		return out
	case JR:
		out := make([]byte, len(vals)/2)
		for i, p := range vals {
			out[i/2] |= (p & 15) << (4 - 4*uint(i&1))
		}
		return out
	}
	return append([]byte(nil), vals...)
}

// LineOffset is where screen line y begins in the screen's memory: CGA's
// two banks of 8K (B800:0), mode 9's four (the PCjr's own page, B800:0 on
// a Tandy), mode 13h's lines in a row (A000:0).
func (v Ver) LineOffset(y int) int {
	switch v {
	case CGA:
		return (y&1)<<13 + (y>>1)*80
	case JR:
		return (y&3)<<13 + (y>>2)*160
	}
	return y * W
}

// Screen is a whole screen of pixel values, the picture and the words.
type Screen struct {
	Mode
	Val []uint8 // W * ScreenH
}

// NewScreen is the mode's screen, blank: the words' paper.
func (m Mode) NewScreen() *Screen {
	s := &Screen{Mode: m, Val: make([]uint8, W*ScreenH)}
	t := m.Things()
	for i := range s.Val {
		s.Val[i] = t.Paper
	}
	for i := 0; i < W*Top; i++ {
		s.Val[i] = t.HeadP
	}
	return s
}

// Put puts a picture's pixel values (Picture) on the screen.
func (s *Screen) Put(vals []uint8) { copy(s.Val[Top*W:], vals) }

// Dot sets the picture's pixel x, y (not the screen's).
func (s *Screen) Dot(x, y int, v uint8) {
	if x >= 0 && x < W && y >= 0 && y < H {
		s.Val[(y+Top)*W+x] = v
	}
}

func (s *Screen) box(x, y, w, h int, v uint8) {
	for j := 0; j < h; j++ {
		for i := 0; i < w; i++ {
			s.Dot(x+i, y+j, v)
		}
	}
}

// Image is the screen as a picture, each pixel sx by sy (5 by 6 is its
// true shape on a 4:3 screen).
func (s *Screen) Image(sx, sy int) *image.RGBA {
	return paint(s.Val, ScreenH, s.Palette(), sx, sy)
}

// PictureImage is the picture alone (the screen less its words).
func (s *Screen) PictureImage(sx, sy int) *image.RGBA {
	return paint(s.Val[Top*W:(Top+H)*W], H, s.Palette(), sx, sy)
}

func paint(vals []uint8, h int, pal []color.RGBA, sx, sy int) *image.RGBA {
	img := image.NewRGBA(image.Rect(0, 0, W*sx, h*sy))
	for y := 0; y < h; y++ {
		for x := 0; x < W; x++ {
			c := pal[int(vals[y*W+x])%len(pal)]
			for j := 0; j < sy; j++ {
				o := img.PixOffset(x*sx, y*sy+j)
				for i := 0; i < sx; i++ {
					img.Pix[o], img.Pix[o+1], img.Pix[o+2], img.Pix[o+3] = c.R, c.G, c.B, 255
					o += 4
				}
			}
		}
	}
	return img
}
