package project

import (
	"fujigolf/internal/astro"
	"fujigolf/internal/proto"
)

// The Bally Astrocade's shape: its client's own (src/astrocade). 160 by 56
// of its screen is the picture, a pixel one colour clock by two scanlines.
// Four colour registers each side of the colour boundary, written by a
// line interrupt: a band every two rows at the nearest, six writes at the
// most in one (and fifty-six in all the bands after the first: the table
// of them is in the 4K the screen is in), and a register left alone until
// what it showed has been off the screen for two rows.
func init() {
	Presets["astro"] = Caps{W: astro.PicW, H: astro.PicH, Par: 54, Hz: 60, Family: proto.FamSplit,
		P1: 4, P2: AstroGap, P3: AstroBands, Fg: AstroWrites | AstroRest<<8, Fg2: AstroAllWrites,
		Buf: 128, Flags: proto.CapExact, Plat: proto.PlatAstrocade}
	SplitShapes[proto.PlatAstrocade] = &SplitShape{Golfer: astro.GolferBox, Aim: astro.AimBox,
		Flag: astro.FlagShape, Level: astro.Client.Level,
		MidFrom: astro.GaugeMidFrom, MidTo: astro.GaugeMidTo}
}

// The Astrocade's numbers (its HELLO's).
const (
	AstroGap    = 2
	AstroBands  = 24
	AstroWrites = 6
	AstroRest   = 2
	// what the client's table of bands holds: the first band's nine
	// registers, then each band's line, its count and two bytes a write
	AstroAllWrites = 56
	AstroTable     = 9 + 2*(AstroBands-1) + 2*AstroAllWrites + 2
)
