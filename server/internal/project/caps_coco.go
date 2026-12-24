package project

import "fujigolf/internal/proto"

// The Color Computer's shapes: the CoCo client's own (src/coco). Both are
// bitmaps where any pixel can be any class's fill (internal/coco).
func init() {
	// the CoCo 1/2: PMODE 3, 128 pixels of four colours; the picture is 17
	// of the screen's 24 rows of words, a row over it and six under
	Presets["coco2"] = Caps{W: 128, H: 136, Par: 109, Hz: 60, Family: proto.FamFree,
		Buf: 512, Flags: proto.CapExact, Plat: proto.PlatCoco}
	// the CoCo 3: the GIME's 320 pixels of sixteen colours; the picture is
	// 21 of the screen's 25 rows of words, a row over it and three under
	Presets["coco3"] = Caps{W: 320, H: 168, Par: 55, Hz: 60, Family: proto.FamFree,
		Buf: 512, Flags: proto.CapExact, Plat: proto.PlatCoco3}
}
