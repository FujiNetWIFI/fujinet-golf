package project

import (
	"fujigolf/internal/osi"
	"fujigolf/internal/proto"
)

// The Challenger 1P's shapes: its client's own (src/osic1p). No bitmap and
// no characters of its own: the picture is the ROM's, a cell a character,
// which stands for two pixels by two on the 24x24 screen and for a column
// of eight on the 48x12. No ornament at these sizes.
func init() {
	for _, shape := range osi.Shapes {
		Presets["osi"+shape.Name] = OsiCaps(shape)
	}
}

// OsiCaps is a shape's HELLO.
func OsiCaps(shape *osi.Shape) Caps {
	return Caps{W: shape.PicW(), H: shape.PicH(), Par: shape.Par, Hz: 60, Family: proto.FamCard,
		P1: shape.CellW, P2: shape.CellH, P3: 48,
		Buf: 512, Flags: proto.CapExact | proto.CapPlain, Plat: proto.PlatOsic1p}
}
