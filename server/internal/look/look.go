// Package look draws a decoded scene the way a client of some kind would:
// each class in that machine's colours or dither patterns. It stands in for
// the real clients in refview's pictures and the editor's previews; the
// Atari's entry is kept the same as the Atari client's tables.
package look

import (
	"image"
	"image/color"

	"fujigolf/internal/project"
	"fujigolf/internal/proto"
	"fujigolf/internal/view"
)

// Fill is how a class is painted: colour A, or A and B in a 4x4 pattern
// (Pat[y&3]'s bit 3-(x&3) set: B).
type Fill struct {
	A, B color.RGBA
	Pat  [4]uint8
}

// Look is one machine's fills and the colours of the things it draws
// itself. Map: the classes it paints another way on the map (a machine
// whose trees are the rough's colour, which the shade tells apart in a
// view and nothing does from above).
type Look struct {
	Fills            [proto.NClasses]Fill
	Ball, Pole, Flag color.RGBA
	Map              map[uint8]Fill
}

func rgb(v uint32) color.RGBA { return color.RGBA{uint8(v >> 16), uint8(v >> 8), uint8(v), 255} }

func flat(v uint32) Fill { return Fill{A: rgb(v)} }

func mix(a, b uint32, p0, p1, p2, p3 uint8) Fill {
	return Fill{A: rgb(a), B: rgb(b), Pat: [4]uint8{p0, p1, p2, p3}}
}

const (
	white = 0xFFFFFF
	black = 0x000000
	// the TMS9918A's colours used here (MAME's values)
	tms2  = 0x21C842
	tms3  = 0x5EDC78
	tms4  = 0x5455ED
	tms6  = 0xD4524D
	tms7  = 0x42EBF5
	tms8  = 0xFC5554
	tms11 = 0xE6CE80
	tms12 = 0x21B03B
)

// one-bit fills: ink (black) on paper (white)
func bit(p0, p1, p2, p3 uint8) Fill { return mix(white, black, p0, p1, p2, p3) }

// Looks by preset name (project.Presets).
var Looks = map[string]Look{
	"atari": {Fills: [proto.NClasses]Fill{
		proto.CSky: flat(0x6CA0E8), proto.CRough: flat(0x2E7A28), proto.CFairway: flat(0x58B040),
		proto.CGreen: flat(0x98D860), proto.CSand: flat(0xE8D08C), proto.CWater: flat(0x2850C0),
		proto.CLeaf: flat(0x1C5C30), proto.CDark: flat(0x0C3820), proto.CTrunk: flat(0x6C4418), proto.CCup: flat(black),
	}, Ball: rgb(white), Pole: rgb(0xF0F0F0), Flag: rgb(0xE03020)},
	"vga": {Fills: [proto.NClasses]Fill{
		proto.CSky: flat(0x55AAFF), proto.CRough: flat(0x208020), proto.CFairway: flat(0x40B840),
		proto.CGreen: flat(0x80E060), proto.CSand: flat(0xE8D890), proto.CWater: flat(0x2040C8),
		proto.CLeaf: flat(0x106030), proto.CDark: flat(0x083818), proto.CTrunk: flat(0x704010), proto.CCup: flat(black),
	}, Ball: rgb(white), Pole: rgb(white), Flag: rgb(0xFF3030)},
	"mono": {Fills: [proto.NClasses]Fill{
		proto.CSky: bit(0, 0, 0, 0), proto.CRough: bit(0xA, 0x5, 0xA, 0x5), proto.CFairway: bit(0x8, 0x0, 0x2, 0x0),
		proto.CGreen: bit(0x8, 0x0, 0x0, 0x0), proto.CSand: bit(0x9, 0x6, 0x9, 0x6), proto.CWater: bit(0xF, 0x0, 0xF, 0x0),
		proto.CLeaf: bit(0xE, 0xB, 0xE, 0xB), proto.CDark: bit(0xF, 0xF, 0xF, 0xF), proto.CTrunk: bit(0xF, 0xF, 0xF, 0xF), proto.CCup: bit(0xF, 0xF, 0xF, 0xF),
	}, Ball: rgb(black), Pole: rgb(black), Flag: rgb(black)},
	"blocks": {Fills: [proto.NClasses]Fill{
		proto.CSky: flat(black), proto.CRough: mix(black, 0xE0E0E0, 0xA, 0x5, 0xA, 0x5), proto.CFairway: flat(0xE0E0E0),
		proto.CGreen: mix(0xE0E0E0, black, 0x8, 0x0, 0x8, 0x0), proto.CSand: mix(0xE0E0E0, black, 0x5, 0x0, 0x5, 0x0), proto.CWater: mix(black, 0xE0E0E0, 0xF, 0x0, 0x0, 0x0),
		proto.CLeaf: mix(black, 0xE0E0E0, 0x4, 0x0, 0x1, 0x0), proto.CDark: flat(black), proto.CTrunk: flat(black), proto.CCup: flat(black),
	}, Ball: rgb(white), Pole: rgb(white), Flag: rgb(white)},
	// TMS9918A (Coleco Adam, ColecoVision), its fixed colours by number:
	// 7 cyan, 12 dark green, 2 medium green, 3 light green, 11 light yellow,
	// 4 dark blue, 1 black, 6 dark red; kept the same as src/tms9918's table
	"tms": {Fills: [proto.NClasses]Fill{
		proto.CSky: flat(tms7), proto.CRough: flat(tms12), proto.CFairway: flat(tms2),
		proto.CGreen: flat(tms3), proto.CSand: flat(tms11), proto.CWater: flat(tms4),
		proto.CLeaf: flat(tms12), proto.CDark: flat(black), proto.CTrunk: flat(tms6), proto.CCup: flat(black),
	}, Ball: rgb(white), Pole: rgb(white), Flag: rgb(tms8), Map: map[uint8]Fill{proto.CLeaf: flat(black)}},
	"zx": {Fills: [proto.NClasses]Fill{
		proto.CSky: flat(0x00D7D7), proto.CRough: flat(0x00C000), proto.CFairway: flat(0x00FF00),
		proto.CGreen: flat(0xFFFF00), proto.CSand: flat(0xFFFFFF), proto.CWater: flat(0x0000D7),
		proto.CLeaf: flat(black), proto.CDark: flat(black), proto.CTrunk: flat(0xD70000), proto.CCup: flat(black),
	}, Ball: rgb(white), Pole: rgb(white), Flag: rgb(0xD70000)},
	"intv": {Fills: [proto.NClasses]Fill{
		proto.CSky: flat(0x24B8FF), proto.CRough: flat(0x546E00), proto.CFairway: flat(0x00A756),
		proto.CGreen: flat(0x75CC80), proto.CSand: flat(0xC9CFAB), proto.CWater: flat(0x002DFF),
		proto.CLeaf: flat(0x386B3F), proto.CDark: flat(0x386B3F), proto.CTrunk: flat(black), proto.CCup: flat(black),
	}, Ball: rgb(white), Pole: rgb(white), Flag: rgb(0xFF3D10)},
	"vcs": {Fills: [proto.NClasses]Fill{
		proto.CSky: flat(0x6CA0E8), proto.CRough: flat(0x2E7A28), proto.CFairway: flat(0x58B040),
		proto.CGreen: flat(0x98D860), proto.CSand: flat(0xE8D08C), proto.CWater: flat(0x2850C0),
		proto.CLeaf: flat(0x1C5C30), proto.CDark: flat(0x0C3820), proto.CTrunk: flat(0x6C4418), proto.CCup: flat(black),
	}, Ball: rgb(white), Pole: rgb(white), Flag: rgb(0xE03020)},
	"lowres": {Fills: [proto.NClasses]Fill{
		proto.CSky: flat(0x4BCBFF), proto.CRough: flat(0x02CC5D), proto.CFairway: flat(0x7FF2A0),
		proto.CGreen: flat(0xE0FFE0), proto.CSand: flat(0xE0E0E0), proto.CWater: flat(0x4B3FF3),
		proto.CLeaf: flat(0x02CC5D), proto.CDark: flat(0x101010), proto.CTrunk: flat(0x101010), proto.CCup: flat(0x101010),
	}, Ball: rgb(white), Pole: rgb(0xFF3153), Flag: rgb(0xFF3153)},
}

// Draw paints scene s as look lk shows it, each pixel `tall` screen pixels
// high and as wide as the client's pixel aspect makes it, with the ball,
// the pin and the aim mark on top.
func Draw(s *view.Scene, cp project.Caps, lk Look, tall int) *image.RGBA {
	wide := max(1, (tall*cp.Par+32)/64)
	img := image.NewRGBA(image.Rect(0, 0, s.W*wide, s.H*tall))
	dot := func(x, y int, c color.RGBA) {
		if x < 0 || y < 0 || x >= s.W || y >= s.H {
			return
		}
		for j := 0; j < tall; j++ {
			for i := 0; i < wide; i++ {
				img.SetRGBA(x*wide+i, y*tall+j, c)
			}
		}
	}
	for y := 0; y < s.H; y++ {
		for x := 0; x < s.W; x++ {
			f := lk.Fills[s.Pix[y*s.W+x]]
			if m, ok := lk.Map[s.Pix[y*s.W+x]]; ok && s.Kind == proto.SkMap {
				f = m
			}
			c := f.A
			if f.Pat[y&3]>>(3-x&3)&1 != 0 {
				c = f.B
			}
			dot(x, y, c)
		}
	}
	if s.PinH > 0 {
		for i := 0; i < s.PinH; i++ {
			dot(s.PinX, s.PinY-i, lk.Pole)
		}
		fw := max(2, s.PinH/3)
		for j := 0; j < max(2, s.PinH/3); j++ {
			for i := 1; i <= fw-j*fw/max(2, s.PinH/3); i++ {
				dot(s.PinX+i, s.PinY-s.PinH+1+j, lk.Flag)
			}
		}
	}
	if s.BallX >= 0 {
		dot(s.BallX, s.BallY, lk.Ball)
		if cp.W >= 128 {
			dot(s.BallX+1, s.BallY, lk.Ball)
		}
	}
	return img
}
