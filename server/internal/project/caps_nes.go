package project

import "fujigolf/internal/proto"

// The NES's shape: its client's own (src/nes). The picture is 32 by 18
// tiles, every one its own, so it is a bitmap; the picture chip gives each
// block of two by two tiles one of four palettes.
func init() {
	Presets["nes"] = Caps{W: 256, H: 144, Par: 73, Hz: 60, Family: proto.FamTile, P1: 16, P2: 16, P3: 4,
		Fg: 1 << proto.CDark, Buf: 512, Flags: proto.CapExact, Plat: proto.PlatNes}
}
