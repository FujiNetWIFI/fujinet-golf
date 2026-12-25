package project

import (
	"fujigolf/internal/proto"
	"fujigolf/internal/zx"
)

// The ZX Spectrum's shape: its client's own (src/zxspectrum). The ULA's
// screen as it is, two colours in each cell of eight by eight; 17 of its
// 24 rows of cells are the picture. (NIRVANA's cells of eight by two were
// measured: 0.2% of the pixels wrong where these are 0.6%, for most of the
// processor's time.)
func init() {
	Presets["zx"] = Caps{W: zx.PicW, H: zx.PicH, Par: zx.Par, Hz: 50, Family: proto.FamCell, P1: zx.Cell, P2: zx.Cell,
		Buf: 512, Flags: proto.CapExact, Plat: proto.PlatZXSpectrum}
}
