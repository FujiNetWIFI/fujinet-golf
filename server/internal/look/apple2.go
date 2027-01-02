package look

import (
	"fujigolf/internal/studio2"
	"image"

	"fujigolf/internal/apple2"
	"fujigolf/internal/project"
	"fujigolf/internal/proto"
	"fujigolf/internal/view"
)

// Apple says whether `as` is one of the Apple II's presets.
func Apple(as string) bool { return as == "a2hgr" || as == "a2mono" || as == "a2dhgr" }

// Paint draws scene s as the machine called `as` shows it: Draw with its
// look, or for the Apple II the page bytes its client would hold
// (internal/apple2) on a screen: apple2.Composite, apple2.RGB or
// apple2.Mono; for the Color Computer its own (internal/coco), the CoCo 3
// on an RGB monitor or a composite one (CocoComposite); for an IBM PC the
// screen bytes of its client (internal/ibmpc), in the look called screen,
// at half of five by six a pixel: its shape on a 4:3 tube.
func Paint(as, screen string, s *view.Scene, cp project.Caps, tall int) *image.RGBA {
	if Apple(as) {
		return AppleScreen(as, screen, s, nil, max(1, tall/3))
	}
	if Coco(as) {
		return CocoScreen(as, screen, s, nil, max(1, tall/3))
	}
	if PC(as) {
		return Half(PCScene(PCMode(as, screen), s).PictureImage(5, 6))
	}
	if Intv(as) {
		// the STIC's own picture: its cards, its colours, the pin and the ball as MOBs
		if img := intvPicture(s, tall); img != nil {
			return img
		}
	}
	if Astro(as) {
		// the Astrocade's own picture: its bands' colours, the pin and the ball
		return astroPicture(s, tall)
	}
	if Chf(as) {
		// the Channel F's own picture: its rows' palettes, the pin and the ball
		return chfPicture(s, tall)
	}
	if Arcadia(as) {
		// the Arcadia's own cells and sprites
		return arcadiaPicture(s, tall)
	}
	if Apple2gs(as) {
		return gsPicture(s, tall)
	}
	if Sms(as) {
		return smsPicture(s, tall)
	}
	if A78(as) {
		return a78Picture(s, tall)
	}
	if Nes(as) {
		return nesPicture(s, tall)
	}
	if mode := Pmd85(as); mode != nil {
		// the PMD 85's own bytes in that colour mode, the pin and the ball
		return pmd85Picture(mode, s, tall)
	}
	if ZX(as) {
		// the Spectrum's own cells, the pin and the ball
		return zxPicture(s, tall)
	}
	if O2(as) {
		// the 8244's own picture: its grid, its characters, the pin and the ball
		return o2Picture(s, tall)
	}
	if Studio2(as) {
		return Studio2Scene(s).Image(max(1, (tall*cp.Par+32)/64), tall, studio2.PicH)
	}
	if H19(as) {
		// the terminal's own characters, in the look called screen
		if img := h19Paint(screen, s, tall); img != nil {
			return img
		}
	}
	if shape := osiShape(as); shape != nil {
		// the Challenger 1P's own characters
		if img := osiPicture(shape, screen, s); img != nil {
			return img
		}
	}
	if tele, ok := Vcs(as); ok {
		// the TIA's own picture: the planes' rows, its colours, the pin and the ball
		if img := vcsPicture(s, tele, tall); img != nil {
			return img
		}
	}
	lk, ok := Looks[as]
	if !ok {
		lk = Looks["vga"]
	}
	return Draw(s, cp, lk, tall)
}

// AppleScreen is an Apple II's screen with scene s on it. With words, it
// is the whole screen: the picture, and under it the four rows of words
// (the machine's text in hi-res, the client's letters in double hi-res).
func AppleScreen(as, screen string, s *view.Scene, words []string, scale int) *image.RGBA {
	h := s.H
	if words != nil {
		h += 8 * len(words)
	}
	var sig *apple2.Signal
	switch as {
	case "a2dhgr":
		cols := s.W / 7 * 2
		aux, main := dhgr(s, h)
		for i, line := range words {
			apple2.DHGRText(aux, main, cols, s.H/8+i, line)
		}
		sig = apple2.DHGRSignal(aux, main, cols, h)
	default:
		fills := &apple2.HGR
		if as == "a2mono" {
			fills, screen = &apple2.HGRMono, apple2.Mono
		}
		sig = apple2.HGRSignal(hgr(s, fills, h), s.W/7, h)
		for i, line := range words {
			sig.Text(s.H/8+i, line)
		}
	}
	return sig.Picture(screen, scale)
}

// hgr is the hi-res page of h rows: the picture, and over it the pin and
// the ball in white edged with black, which any byte can show.
func hgr(s *view.Scene, fills *[proto.NClasses]apple2.HGRFill, h int) []byte {
	cols := s.W / 7
	page := make([]byte, cols*h)
	copy(page, apple2.HGRPage(fills, s.Pix, s.W, s.H, s.Kind == proto.SkMap))
	white := func(x, y, n int) {
		apple2.HGRDots(page, cols, x-1, y, n+2, false)
		apple2.HGRDots(page, cols, x, y, n, true)
	}
	if s.PinH > 0 {
		for i := 0; i < s.PinH; i++ {
			white(s.PinX, s.PinY-i, 2)
		}
		fh := max(2, s.PinH/3)
		for j := 0; j < fh; j++ {
			white(s.PinX, s.PinY-s.PinH+1+j, 2+2*(fh-j))
		}
	}
	if s.BallX >= 0 {
		apple2.HGRDots(page, cols, s.BallX-1, s.BallY-2, 5, false)
		white(s.BallX, s.BallY-1, 3)
		white(s.BallX, s.BallY, 3)
		apple2.HGRDots(page, cols, s.BallX-1, s.BallY+1, 5, false)
	}
	return page
}

// dhgr is the double hi-res page of h rows: the picture, a white pole
// with an orange flag, a white ball.
func dhgr(s *view.Scene, h int) (aux, main []byte) {
	cols := s.W / 7 * 2
	aux, main = make([]byte, cols*h), make([]byte, cols*h)
	a, m := apple2.DHGRPage(s.Pix, s.W, s.H)
	copy(aux, a)
	copy(main, m)
	if s.PinH > 0 {
		for i := 0; i < s.PinH; i++ {
			apple2.DHGRPlot(aux, main, cols, s.PinX, s.PinY-i, apple2.White)
		}
		fh := max(2, s.PinH/3)
		for j := 0; j < fh; j++ {
			for i := 1; i <= fh-j; i++ {
				apple2.DHGRPlot(aux, main, cols, s.PinX+i, s.PinY-s.PinH+1+j, apple2.Orange)
			}
		}
	}
	if s.BallX >= 0 {
		for j := -1; j <= 0; j++ {
			apple2.DHGRPlot(aux, main, cols, s.BallX, s.BallY+j, apple2.White)
			apple2.DHGRPlot(aux, main, cols, s.BallX+1, s.BallY+j, apple2.White)
		}
	}
	return aux, main
}

// ApplePage is the page bytes an Apple II client holds for a picture of
// classes, with nothing moving on it: hi-res's rows of w/7 bytes, or
// double hi-res's auxiliary rows and then its main ones. A client's
// picture memory is held to these (tools/a2sim/refcheck.py).
func ApplePage(as string, pix []uint8, w, h int, onMap bool) []byte {
	switch as {
	case "a2dhgr":
		aux, main := apple2.DHGRPage(pix, w, h)
		return append(aux, main...)
	case "a2mono":
		return apple2.HGRPage(&apple2.HGRMono, pix, w, h, onMap)
	}
	return apple2.HGRPage(&apple2.HGR, pix, w, h, onMap)
}
