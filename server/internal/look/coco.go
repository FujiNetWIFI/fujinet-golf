package look

import (
	"image"

	"fujigolf/internal/coco"
	"fujigolf/internal/proto"
	"fujigolf/internal/view"
)

// Coco says whether `as` is one of the Color Computer's presets.
func Coco(as string) bool { return as == "coco2" || as == "coco3" }

// The Color Computer's screens (refview -screen): the CoCo 3 on a composite
// monitor; the CoCo 1/2 in PMODE 4's artifact colours, for comparison.
const (
	CocoComposite = "cmp"
	CocoArtifact  = "artifact"
)

// Golfer is the golfer's body for the whole-screen pictures: 40 rows of 16,
// '#' set (gfx/golfer.txt). Nil: none is drawn.
var Golfer []string

// The gauge's rows (src/platform-specific/view.h, src/atari/view.c).
const (
	barG    = 90
	barMax  = 99
	barLow  = 30
	barZero = 102
)

var barTicks = map[int]bool{28: true, 40: true, 49: true, 57: true, 64: true, 70: true, 75: true, 80: true, 85: true}

// pens is what one screen draws its moving things and its words with.
type pens struct {
	put                    func(x, y int, v uint8)
	ball, edge             uint8 // the ball's middle and its rim
	pole, flag, trim       uint8 // (trim: the flag's top row)
	rail, empty            uint8 // the gauge's frame and its inside
	over, swing, under     uint8 // ...its zones
	hat, skin, shirt, legs uint8 // the golfer
	club                   uint8
	wide                   int // pixels to one of the Atari's
}

// moving draws the pin and the ball of scene s, its rows starting at y0.
func (p *pens) moving(s *view.Scene, y0 int) {
	if s.PinH > 0 {
		fh := max(2, s.PinH/3)
		for j := 0; j < fh; j++ {
			for i := 0; i < (fh-j)*p.wide+p.wide; i++ {
				v := p.flag
				if j == 0 {
					v = p.trim
				}
				p.put(s.PinX+i, y0+s.PinY-s.PinH+1+j, v)
			}
		}
		for i := 0; i < s.PinH; i++ {
			for k := 0; k < p.wide; k++ {
				p.put(s.PinX+k, y0+s.PinY-i, p.pole)
			}
		}
	}
	if s.BallX >= 0 {
		w := 2 * p.wide
		for j := -1; j <= 0; j++ {
			p.put(s.BallX-1, y0+s.BallY+j, p.edge)
			p.put(s.BallX+w, y0+s.BallY+j, p.edge)
			for k := 0; k < w; k++ {
				p.put(s.BallX+k, y0+s.BallY+j, p.ball)
			}
		}
	}
}

// gauge draws the swing gauge at the picture's left edge, filled `level`
// rows above the line.
func (p *pens) gauge(y0, level int) {
	w := 8 * p.wide
	for h := -barLow; h <= barMax; h++ {
		y := y0 + barZero - h
		line := h == 0 || h == barG || h == barG+1 || h == 64 || h == 63
		zone := p.swing
		if h > barG {
			zone = p.over
		} else if h < 0 {
			zone = p.under
		}
		for x := 0; x < w; x++ {
			v := p.empty
			in := x >= p.wide && x < w-p.wide
			switch {
			case !in || line:
				v = p.rail
			case h > 0 && h <= level:
				v = zone
				if barTicks[h] {
					v = p.empty
				}
			case h > barG || h < 0: // the zones over and under: a hatch of their colour
				if (x/p.wide+h)&1 == 0 {
					v = zone
				}
			case barTicks[h] && x >= 2*p.wide && x < w-2*p.wide:
				v = p.rail
			}
			p.put(x, y, v)
		}
	}
}

// golfer draws him at address, left of the ball at bx, by.
func (p *pens) golfer(bx, by, y0, rows int) {
	if Golfer == nil {
		return
	}
	g := make([][]uint8, 40)
	for y := range g {
		g[y] = make([]uint8, 16)
		for x := 0; x < 16 && x < len(Golfer[y]); x++ {
			if Golfer[y][x] == '#' {
				switch {
				case y < 4:
					g[y][x] = p.hat
				case y < 8:
					g[y][x] = p.skin
				case y < 22:
					g[y][x] = p.shirt
				default:
					g[y][x] = p.legs
				}
			}
		}
	}
	line := func(ax, ay, bx, by, thick int, v uint8) {
		n := max(abs(bx-ax), abs(by-ay), 1)
		for i := 0; i <= n; i++ {
			x, y := ax+(bx-ax)*i/n, ay+(by-ay)*i/n
			for d := 0; d < thick; d++ {
				if x+d < 16 && y < 40 {
					g[y][x+d] = v
				}
			}
		}
	}
	line(8, 10, 11, 17, 2, p.skin) // the arms, to the hands
	line(11, 17, 14, 26, 1, p.club)
	g[26][14], g[26][15] = p.club, p.club
	top := y0 + by + 3*rows/40 - rows
	for y := 0; y < rows; y++ {
		for x := 0; x < 16*p.wide; x++ {
			if v := g[y*40/rows][x/p.wide]; v != 0xFF && g[y*40/rows][x/p.wide] != 0 {
				p.put(bx-15*p.wide+x, top+y, v)
			}
		}
	}
}

func abs(v int) int {
	if v < 0 {
		return -v
	}
	return v
}

// CocoScreen is a Color Computer's screen with scene s on it. With words
// it is the whole screen as the game shows a shot: words[0] over the
// picture and the rest under it, the golfer, and the gauge part filled
// (the map has neither).
func CocoScreen(as, screen string, s *view.Scene, words []string, scale int) *image.RGBA {
	scale = max(1, scale)
	onMap := s.Kind == proto.SkMap
	if as == "coco3" {
		scr, y0, h := make([]byte, coco.Cols3*coco.Rows3), 0, s.H
		if words != nil {
			y0, h = 8, coco.Rows3
		}
		copy(scr[y0*coco.Cols3:], coco.Page3(s.Pix, s.W, s.H, onMap))
		p := &pens{put: func(x, y int, v uint8) { coco.Put3(scr, coco.Cols3, x, y, v) },
			ball: coco.P3White, edge: coco.P3Black, pole: coco.P3White, flag: coco.P3Red, trim: coco.P3Red,
			rail: coco.P3White, empty: coco.P3Black, over: coco.P3Red, swing: coco.P3Fairway, under: coco.P3Water,
			hat: coco.P3White, skin: coco.P3Skin, shirt: coco.P3Red, legs: coco.P3Navy, club: coco.P3Grey, wide: 2}
		p.moving(s, y0)
		border := 0
		if words != nil {
			border = 12
			if s.BallX >= 0 && !onMap {
				p.golfer(s.BallX, s.BallY, y0, 48)
				p.gauge(y0, 70)
			}
			for i, line := range words {
				row, ink := i, uint8(coco.P3White)
				if i > 0 {
					row = s.H/8 + i
				}
				if i == 0 {
					ink = coco.P3Gold
				} else if i == len(words)-1 {
					ink = coco.P3Grey
				}
				coco.Text3(scr, row, 0, line, ink, coco.P3Black)
			}
		}
		return coco.Picture3(scr[:h*coco.Cols3], coco.Cols3, h, screen == CocoComposite, border, scale)
	}
	fills, pal := &coco.PMode3, &coco.VDG
	p := &pens{ball: coco.Red, edge: coco.Yellow, pole: coco.Red, flag: coco.Red, trim: coco.Yellow,
		rail: coco.Yellow, empty: coco.Blue, over: coco.Red, swing: coco.Green, under: coco.Yellow,
		hat: coco.Red, skin: coco.Yellow, shirt: coco.Red, legs: coco.Blue, club: coco.Yellow, wide: 1}
	ink, ground, dim, hink, hground := uint8(coco.Yellow), uint8(coco.Blue), uint8(coco.Green), uint8(coco.Yellow), uint8(coco.Red)
	if screen == CocoArtifact {
		fills, pal = &coco.PMode4, &coco.Artifact
		p = &pens{ball: coco.AWhite, edge: coco.ABlack, pole: coco.AWhite, flag: coco.AOrange, trim: coco.AOrange,
			rail: coco.AWhite, empty: coco.ABlack, over: coco.AOrange, swing: coco.AWhite, under: coco.ABlue,
			hat: coco.AWhite, skin: coco.AWhite, shirt: coco.ABlue, legs: coco.ABlack, club: coco.AWhite, wide: 1}
		ink, ground, dim, hink, hground = coco.AWhite, coco.ABlack, coco.ABlue, coco.ABlack, coco.AWhite
	}
	scr, y0, h := make([]byte, coco.Cols2*coco.Rows2), 0, s.H
	if words != nil {
		y0, h = 8, coco.Rows2
	}
	p.put = func(x, y int, v uint8) { coco.Put2(scr, coco.Cols2, x, y, v) }
	copy(scr[y0*coco.Cols2:], coco.Page2(fills, s.Pix, s.W, s.H, onMap))
	p.moving(s, y0)
	border := 0
	if words != nil {
		border = 16
		if s.BallX >= 0 && !onMap {
			p.golfer(s.BallX, s.BallY, y0, 40)
			p.gauge(y0, 70)
		}
		for i, line := range words {
			row, in, gr := i, ink, ground
			if i > 0 {
				row = s.H/8 + i
			}
			if i == 0 {
				in, gr = hink, hground
			} else if i == len(words)-1 {
				in = dim
			}
			coco.Row2(scr, row, gr)
			coco.Text2(scr, row, 0, line, in, gr)
		}
	}
	return coco.Picture2(scr[:h*coco.Cols2], coco.Cols2, h, pal, border, scale)
}

// CocoPage is the bytes a Color Computer client's picture memory holds for
// a picture of classes, with nothing moving on it: the CoCo 1/2's rows of
// w/4 bytes, the CoCo 3's of w/2. A client's memory is held to these
// (tools/cocosim/refcheck.py).
func CocoPage(as string, pix []uint8, w, h int, onMap bool) []byte {
	if as == "coco3" {
		return coco.Page3(pix, w, h, onMap)
	}
	return coco.Page2(&coco.PMode3, pix, w, h, onMap)
}
