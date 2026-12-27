package project

import "fujigolf/internal/proto"

// The Apple IIgs's shape: its client's own (src/apple2gs). Super Hi-Res is
// 320 by 200, and the picture its top 168 lines: any pixel any class, as
// the IBM PC's, so one fitting does for both.
func init() {
	Presets["a2gs"] = Caps{W: 320, H: 168, Par: 53, Hz: 60, Family: proto.FamFree, Buf: 1024,
		Flags: proto.CapExact, Plat: proto.PlatApple2gs}
}
