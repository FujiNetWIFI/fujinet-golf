package project

import (
	"fujigolf/internal/chf"
	"fujigolf/internal/proto"
)

// The Fairchild Channel F's shape: its client's own (src/channelf). Any
// class on any pixel: a class is one of the console's three colours, the
// row's pale one, or a pattern of two. A row has one of four palettes; the
// client gives the rows over the horizon the light blue one and the rest
// the light green, and no picture has sky and ground on one row. 46 rows
// of the 58 a television shows, two rows of words under them.
func init() {
	Presets["chf"] = Caps{W: chf.PicW, H: chf.PicH, Par: chf.Par, Hz: 60, Family: proto.FamFree,
		Buf: 512, Flags: proto.CapExact, Plat: proto.PlatChannelF}
}
