package look

import (
	"image"

	"fujigolf/internal/ibmpc"
	"fujigolf/internal/proto"
	"fujigolf/internal/view"
)

// PC says whether `as` is one of the IBM PC's presets.
func PC(as string) bool { return as == "cga" || as == "pcjr" || as == "vga" }

// PCSets is the looks a PC preset has to choose from (refview -set): CGA's
// palettes, the sixteen's fills; the first is the client's.
func PCSets(as string) []string {
	switch as {
	case "cga":
		var n []string
		for _, s := range ibmpc.CGASets {
			n = append(n, s.Name)
		}
		return n
	case "pcjr":
		return []string{"", "solid"}
	}
	return []string{""}
}

// PCMode is the PC program a preset is, with the look called set ("":
// the client's).
func PCMode(as, set string) ibmpc.Mode {
	switch as {
	case "cga":
		s := ibmpc.CGASetNamed(set)
		if s == nil {
			s = ibmpc.CGASets[0]
		}
		return ibmpc.Mode{Ver: ibmpc.CGA, Set: s}
	case "pcjr":
		m := ibmpc.Mode{Ver: ibmpc.JR}
		if set == "solid" {
			m.Fills = &ibmpc.JRSolid
		}
		return m
	}
	return ibmpc.Mode{Ver: ibmpc.VGA}
}

// PCScene is a PC's screen with scene s on it: the picture, the pin and
// the ball at rest.
func PCScene(m ibmpc.Mode, s *view.Scene) *ibmpc.Screen {
	sc := m.NewScreen()
	sc.Put(m.Picture(s.Pix, s.Horizon, s.Kind))
	sc.Pin(s.PinX, s.PinY, s.PinH)
	if s.BallX >= 0 {
		size := 2
		if s.Kind == proto.SkMap {
			size = 1
		}
		sc.Ball(s.BallX, s.BallY, size)
	}
	return sc
}

// PCWhole is the whole screen as the game shows a shot being made: the
// words (the row above the picture first), the golfer at pose (-1: not
// there), the aim mark, and the gauge filled to gauge rows (-1: no gauge).
// mark: the gauge's falling mark, rows above the line (-128: none).
func PCWhole(m ibmpc.Mode, s *view.Scene, words []string, pose, gauge, mark int) *ibmpc.Screen {
	sc := PCScene(m, s)
	if len(words) > 0 {
		sc.Words(words[0], words[1:])
	}
	if s.Kind != proto.SkMap {
		if pose >= 0 && s.BallX >= 0 {
			sc.Golfer(pose, s.BallX, s.BallY)
			sc.Ball(s.BallX, s.BallY, 2)
		}
		sc.Aim(s.AimX/proto.AimQuarter, s.AimRow)
		if gauge >= 0 {
			sc.Gauge(gauge, mark)
		}
	}
	return sc
}

// PCClient is a PC's screen as the client's test build shows scene s
// (src/test.c, src/play.c's place): the pin (five rows on the map), the
// golfer in that pose in a view, the aim mark if aim, the ball at rest, and
// the gauge filled to gauge rows with its mark (-1: no gauge), each over
// the ones before as the client's layers are. The client's screen memory
// is held to it (tools/dossim/refcheck.py).
func PCClient(m ibmpc.Mode, s *view.Scene, pose int, aim bool, gauge, mark int) *ibmpc.Screen {
	sc := m.NewScreen()
	sc.Put(m.Picture(s.Pix, s.Horizon, s.Kind))
	if s.Kind == proto.SkMap {
		sc.Pin(s.PinX, s.PinY, 5)
	} else {
		sc.Pin(s.PinX, s.PinY, s.PinH)
		if s.BallX >= 0 && s.Kind == proto.SkView {
			sc.Golfer(pose, s.BallX, s.BallY)
		}
		if aim {
			sc.Aim(s.AimX/proto.AimQuarter, s.AimRow)
		}
		if s.BallX >= 0 {
			sc.Ball(s.BallX, s.BallY, 2)
		}
	}
	if gauge >= 0 {
		sc.Gauge(gauge, mark)
	}
	return sc
}

// PCRows is the picture's rows of a PC's screen as its memory packs them.
func PCRows(sc *ibmpc.Screen) []byte {
	return sc.Ver.Pack(sc.Val[ibmpc.Top*ibmpc.W : (ibmpc.Top+ibmpc.H)*ibmpc.W])
}

// Half is img at half its size, each pixel the mean of four: a screen
// painted five by six, halved, is its shape on a 4:3 tube at a size that
// fits a sheet, and a dither's pixels run together as they do there.
func Half(img *image.RGBA) *image.RGBA {
	b := img.Bounds()
	out := image.NewRGBA(image.Rect(0, 0, b.Dx()/2, b.Dy()/2))
	for y := 0; y < b.Dy()/2; y++ {
		for x := 0; x < b.Dx()/2; x++ {
			var sum [3]int
			for _, d := range [][2]int{{0, 0}, {1, 0}, {0, 1}, {1, 1}} {
				o := img.PixOffset(2*x+d[0], 2*y+d[1])
				sum[0] += int(img.Pix[o])
				sum[1] += int(img.Pix[o+1])
				sum[2] += int(img.Pix[o+2])
			}
			o := out.PixOffset(x, y)
			out.Pix[o], out.Pix[o+1], out.Pix[o+2], out.Pix[o+3] = uint8(sum[0]/4), uint8(sum[1]/4), uint8(sum[2]/4), 255
		}
	}
	return out
}

// PCBytes is the screen bytes a PC client's picture memory holds for a
// picture of classes with nothing moving on it: the picture's rows one
// after the other, as the screen packs a row (ibmpc.Ver.Pack). A client's
// screen is held to these (tools/dossim/refcheck.py).
func PCBytes(m ibmpc.Mode, pix []uint8, horizon, kind int) []byte {
	return m.Ver.Pack(m.Picture(pix, horizon, kind))
}

// PCPoses is the golfer's five poses side by side on the fairway, with the
// ball, in a PC's colours: a strip of the screen as wide as it and sixty
// rows high.
func PCPoses(m ibmpc.Mode) *image.RGBA {
	pix := make([]uint8, ibmpc.W*ibmpc.H)
	for i := range pix {
		pix[i] = proto.CFairway
		if i/ibmpc.W < 14 {
			pix[i] = proto.CSky
		} else if i/ibmpc.W < 30 {
			pix[i] = proto.CRough
		}
	}
	sc := m.NewScreen()
	sc.Put(m.Picture(pix, 14, proto.SkView))
	for p := 0; p < ibmpc.Poses; p++ {
		bx, by := 50+p*62, 52
		sc.Golfer(p, bx, by)
		sc.Ball(bx, by, 2)
	}
	img := sc.PictureImage(5, 6)
	return img.SubImage(image.Rect(0, 0, ibmpc.W*5, 60*6)).(*image.RGBA)
}
