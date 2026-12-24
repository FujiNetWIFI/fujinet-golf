package project

import (
	"fujigolf/internal/intv"
	"fujigolf/internal/proto"
)

// The Intellivision's shape: its client's own (src/intv). The STIC in
// foreground/background mode: twenty cards by twelve, of which ten rows
// are the picture; a card is two colours, and only a primary can be the
// one in front, so the classes whose colours are pastels (the sky, the
// rough, the greens) are never a pattern's set bits. GRAM's 64 cards are
// shared with what moves: the picture has intv.PoolCards of them. A pixel
// is one colour clock by two scanlines. No ornament: shade on a crown is
// the crown's own colour here, and would only spend cards.
func init() {
	Presets["intv"] = Caps{W: intv.PicW, H: intv.PicH, Par: 54, Hz: 60, Family: proto.FamCard,
		P1: 8, P2: 8, P3: intv.PoolCards, Fg: intv.FgMask(),
		Buf: 512, Flags: proto.CapExact | proto.CapPlain, Plat: proto.PlatIntv}
}
