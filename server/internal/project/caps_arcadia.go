package project

import (
	"fujigolf/internal/arcadia"
	"fujigolf/internal/proto"
)

// The Emerson Arcadia 2001's shape: its client's own (src/arcadia). Any
// class on any block: the client makes its cells, three blocks by two, out
// of two grounds and two inks (internal/arcadia). No ornament at this size.
func init() {
	Presets["arcadia"] = Caps{W: arcadia.PicW, H: arcadia.PicH, Par: arcadia.Par, Hz: 60, Family: proto.FamFree,
		Buf: 128, Flags: proto.CapExact | proto.CapPlain, Plat: proto.PlatArcadia}
}
