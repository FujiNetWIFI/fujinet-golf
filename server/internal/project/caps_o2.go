package project

import (
	"fujigolf/internal/o2"
	"fujigolf/internal/proto"
)

// The Magnavox Odyssey 2's shape (the Philips Videopac G7000's): its
// client's own (src/o2). The picture is the Intel 8244's registers, fitted
// here (fitvdc.go), so a scene is about 130 bytes and the client has no
// picture to unpack. The PAL console's is the same picture at fifty frames.
func init() {
	Presets["o2"] = Caps{W: o2.PicW, H: o2.PicH, Par: o2.Par, Hz: 60, Family: proto.FamVdc,
		P1: o2.MaxSingles, P2: o2.MaxQuads, P3: o2.MaxBands, Fg: o2.MapSingles,
		Buf: 64, Flags: proto.CapExact | proto.CapPlain, Plat: proto.PlatOdyssey2}
	pal := Presets["o2"]
	pal.Hz = 50
	Presets["o2pal"] = pal
}
