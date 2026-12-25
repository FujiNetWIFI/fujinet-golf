package project

import (
	"fujigolf/internal/proto"
	"fujigolf/internal/vcs"
)

// The Atari 2600's shape: its client's own (src/atari2600). The picture is
// the playfield: forty pixels a row, a pixel four colour clocks by two
// scanlines, in two colours, the background's and the playfield's, which
// the kernel loads for every row: so the inks may change on any row, and
// as often as there are rows. No ornament: a third colour on a row is one
// too many already. The PAL console's is the same picture at fifty frames.
func init() {
	Presets["vcs"] = Caps{W: vcs.PicW, H: vcs.PicH, Par: 218, Hz: 60, Family: proto.FamLine,
		P1: 2, P2: 1, P3: vcs.PicH, Buf: vcs.ScriptLen, Flags: proto.CapExact | proto.CapPlain, Plat: proto.PlatAtari2600}
	pal := Presets["vcs"]
	pal.Hz = 50
	Presets["vcspal"] = pal
}

// TwoInk says whether the client shows two colours a row and no more: its
// map is drawn so that a row seldom wants a third.
func (c Caps) TwoInk() bool { return c.Family == proto.FamLine && c.Inks() == 2 }
