package project

import "fujigolf/internal/proto"

// The Atari 7800's shape: its client's own (src/atari7800). The picture is
// MARIA's 160B, twelve colors and the background, so any pixel can be any
// class.
func init() {
	Presets["atari7800"] = Caps{W: 160, H: 144, Par: 109, Hz: 60, Family: proto.FamFree, Buf: 512,
		Flags: proto.CapExact, Plat: proto.PlatAtari7800}
}
