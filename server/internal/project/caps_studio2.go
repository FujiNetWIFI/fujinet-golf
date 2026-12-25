package project

import (
	"fujigolf/internal/proto"
	"fujigolf/internal/studio2"
)

// The RCA Studio II's shape: its client's own (src/studio2). The FujiNet
// cartridge gives the 1861 a picture of 64 dots by 128 lines, one bit a
// dot; the first 96 lines are the hole's. A dot is 3.28 lines wide. No
// ornament, and an edge around the green, the sand and the water: at this
// size the patterns alone do not tell them apart.
func init() {
	Presets["studio2"] = Caps{W: studio2.PicW, H: studio2.PicH, Par: studio2.Par, Hz: 60, Family: proto.FamFree,
		Buf: 512, Flags: proto.CapExact | proto.CapPlain | proto.CapEdge, Plat: proto.PlatStudio2}
}
