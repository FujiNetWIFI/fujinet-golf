package project

import (
	"fujigolf/internal/apple2"
	"fujigolf/internal/proto"
)

// The Apple II's shapes: the Apple client's own (src/apple2). The
// picture is the top 160 lines of the screen; four rows of words are under
// it.
func init() {
	a, b := apple2.HGRMasks(&apple2.HGR)
	// hi-res: 280 dots a row, seven to a byte, and a byte's dots share a
	// palette bit; the fills are dot patterns (colour on a colour screen)
	Presets["a2hgr"] = Caps{W: 280, H: 160, Par: 58, Hz: 60, Family: proto.FamPal, P1: 7, P2: 1, Fg: a, Fg2: b,
		Buf: 512, Flags: proto.CapExact, Plat: proto.PlatApple2}
	// hi-res for a screen of one colour: the same dots as light and dark
	// only, so no class is kept from another's byte
	a, b = apple2.HGRMasks(&apple2.HGRMono)
	Presets["a2mono"] = Caps{W: 280, H: 160, Par: 58, Hz: 60, Family: proto.FamPal, P1: 7, P2: 1, Fg: a, Fg2: b,
		Buf: 512, Flags: proto.CapExact, Plat: proto.PlatApple2}
	// double hi-res: 140 pixels a row, any of sixteen colours each
	Presets["a2dhgr"] = Caps{W: 140, H: 160, Par: 117, Hz: 60, Family: proto.FamFree,
		Buf: 512, Flags: proto.CapExact, Plat: proto.PlatApple2}
}
