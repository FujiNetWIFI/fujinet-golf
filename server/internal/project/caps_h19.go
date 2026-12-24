package project

import (
	"fujigolf/internal/h19"
	"fujigolf/internal/proto"
)

// The Heathkit H89's shape: its client's own (src/h89). The H19 terminal
// has no bitmap, and no characters of ours: the picture is its ROM's, 64
// by 22 of them, each a class, or two classes in its four quarters where
// they are the terminal's white and its black. So a card is two pixels by
// two, there are all fourteen of them, and HELLO names the classes that
// are white (the ink) and black (the paper). A pixel is a quarter of a
// character, 2.4 times as tall as it is wide. No ornament: the far
// treeline and a crown's shade would be more cells to send down a line of
// 960 bytes a second, and that line is what this port is measured by.
func init() {
	Presets["h19"] = H19Caps(&h19.Looks[0])
}

// H19Caps is the H89's shape with look l's classes as its ink and paper.
func H19Caps(l *h19.Look) Caps {
	return Caps{W: h19.PicW, H: h19.PicH, Par: h19.Par, Hz: 60, Family: proto.FamCard,
		P1: 2, P2: 2, P3: 14, Fg: l.Ink(), Fg2: l.Paper(),
		Buf: 512, Flags: proto.CapExact | proto.CapPlain, Plat: proto.PlatH89}
}
