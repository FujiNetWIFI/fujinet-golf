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

// pens is what one screen draws its moving things with: the inks' colours
// (coco.Inks2, coco.Inks3) and how many of its pixels make one of the
// Atari's. The shapes are the clients' own (src/coco/view.c).
type pens struct {
	put  func(x, y int, v uint8)
	ink  *[coco.NInks]uint8
	wide int
}

func (p *pens) dot(x, y int, ink uint8) {
	if v := p.ink[ink]; v != coco.NoInk {
		p.put(x, y, v)
	}
}

// moving draws the pin and the ball of scene s, its rows starting at y0.
func (p *pens) moving(s *view.Scene, y0 int) {
	if s.PinH > 0 {
		top := y0 + s.PinY - s.PinH + 1
		for i := 0; i < s.PinH; i++ {
			for k := 0; k < p.wide; k++ {
				p.dot(s.PinX+k, top+i, coco.InkPole)
			}
		}
		fh := min(10, max(2, s.PinH/3))
		for j := 0; j < fh; j++ {
			ink := uint8(coco.InkFlag)
			if j == 0 {
				ink = coco.InkTrim
			}
			for i := 0; i < (fh-j)*p.wide; i++ {
				p.dot(s.PinX+p.wide+i, top+j, ink)
			}
		}
	}
	if s.BallX >= 0 {
		w := 2 * p.wide
		for j := -1; j <= 0; j++ {
			p.dot(s.BallX-1, y0+s.BallY+j, coco.InkEdge)
			p.dot(s.BallX+w, y0+s.BallY+j, coco.InkEdge)
			for k := 0; k < w; k++ {
				p.dot(s.BallX+k, y0+s.BallY+j, coco.InkBall)
			}
		}
	}
}

// gauge draws the swing gauge at the picture's left edge, filled `level`
// rows above the line.
func (p *pens) gauge(y0, level int) {
	for h := -coco.BarLow; h <= coco.BarMax; h++ {
		row := coco.GaugeRow(coco.GaugeAt(h, level))
		for x := 0; x < coco.GaugeW*p.wide; x++ {
			p.dot(x, y0+coco.BarZero-h, row[x/p.wide])
		}
	}
}

// golfer draws him at address, left of the ball at bx, by: `rows` rows of
// the screen for the art's 40.
func (p *pens) golfer(bx, by, y0, rows int) {
	if Golfer == nil {
		return
	}
	g := coco.Golfer(Golfer, 0)
	left := bx - 15*p.wide
	if p.wide == 2 {
		left &^= 1 // (a pixel of the art is a byte of the CoCo 3's screen)
	}
	top := y0 + by + 3 - rows
	for y := 0; y < rows; y++ {
		for x := 0; x < coco.GolferW*p.wide; x++ {
			p.dot(left+x, top+y, g[y*coco.GolferH/rows][x/p.wide])
		}
	}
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
		p := &pens{put: func(x, y int, v uint8) { coco.Put3(scr, coco.Cols3, x, y, v) }, ink: &coco.Inks3, wide: 2}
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
	p := &pens{ink: &coco.Inks2, wide: 1}
	ink, ground, dim, hink, hground := uint8(coco.Yellow), uint8(coco.Blue), uint8(coco.Green), uint8(coco.Yellow), uint8(coco.Red)
	if screen == CocoArtifact {
		fills, pal = &coco.PMode4, &coco.Artifact
		p = &pens{ink: &artifactInks, wide: 1}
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

// artifactInks is each ink in PMODE 4's artifact colours (the comparison).
var artifactInks = [coco.NInks]uint8{
	coco.InkNone: coco.NoInk, coco.InkHat: coco.AWhite, coco.InkSkin: coco.AWhite, coco.InkShirt: coco.ABlue,
	coco.InkLegs: coco.ABlack, coco.InkClub: coco.AWhite, coco.InkRail: coco.AWhite, coco.InkEmpty: coco.ABlack,
	coco.InkOver: coco.AOrange, coco.InkSwing: coco.AWhite, coco.InkUnder: coco.ABlue, coco.InkBall: coco.AWhite,
	coco.InkEdge: coco.ABlack, coco.InkPole: coco.AWhite, coco.InkFlag: coco.AOrange, coco.InkTrim: coco.AOrange,
	coco.InkAim: coco.AWhite, coco.InkAimEdge: coco.NoInk, coco.InkShadow: coco.ABlack,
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
