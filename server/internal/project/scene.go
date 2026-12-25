package project

import (
	"fujigolf/internal/o2"
	"fujigolf/internal/proto"
)

// Scene is a fitted picture as the bytes a client is sent (after the sv
// byte, which the sender owns: Bytes[0] is left 0).
func (f *Fitted) Scene() []byte {
	b := make([]byte, proto.SceneHdr)
	b[proto.SnKind] = byte(f.Cam.Kind)
	b[proto.SnHorizon] = proto.NoHorizon
	if f.Cam.Horizon >= 0 && f.Cam.Horizon < f.H {
		b[proto.SnHorizon] = byte(f.Cam.Horizon)
	}
	put16 := func(off, v int) { b[off], b[off+1] = byte(v), byte(v>>8) }
	put16(proto.SnBallX, proto.NoBall)
	if f.BallX >= 0 && f.BallX < f.W && f.BallY >= 0 && f.BallY < f.H {
		put16(proto.SnBallX, f.BallX)
		b[proto.SnBallY] = byte(f.BallY)
	}
	put16(proto.SnPinX, f.PinX)
	b[proto.SnPinY], b[proto.SnPinH] = byte(f.PinY), byte(f.PinH)
	b[proto.SnAimRow] = byte(f.AimRow)
	put16(proto.SnAimX, f.AimX)
	put16(proto.SnAimLo, f.AimLo)
	put16(proto.SnAimHi, f.AimHi)

	switch f.Caps.Family {
	case proto.FamLine:
		b = append(b, byte(len(f.Bands)))
		for _, band := range f.Bands {
			b = append(b, byte(band.Row))
			b = append(b, band.Inks...)
		}
		b = appendRows(b, f.Slot, f.W, f.H)
	case proto.FamSplit:
		b = append(b, byte(len(f.Split)))
		var was SplitBand
		for num, band := range f.Split {
			var right, left []byte
			for slot := 0; slot < 4; slot++ {
				if num == 0 || band.Right[slot] != was.Right[slot] {
					right = append(right, byte(slot), band.Right[slot])
				}
				if num == 0 || band.Left[slot] != was.Left[slot] {
					left = append(left, byte(4+slot), band.Left[slot])
				}
			}
			if num == 0 || band.Split != was.Split || band.Margin != was.Margin {
				left = append(left, proto.SplitTarget, byte(band.Split)|band.Margin<<proto.SplitMargin)
			}
			b = append(b, byte(band.Row), byte(len(right)/2|len(left)/2<<4))
			b = append(b, right...)
			b = append(b, left...)
			was = band
		}
		b = appendRows(b, f.Slot, f.W, f.H)
	case proto.FamVdc:
		b = append(b, byte(len(f.Vdc.Bands)|len(f.Vdc.Quads)<<proto.VdcQuads), byte(len(f.Vdc.Singles)))
		for _, band := range f.Vdc.Bands {
			row := byte(band.Row)
			if band.Load {
				row |= proto.VdcLoad
			}
			b = append(b, row, o2.ColorReg(band.Back, band.Grid))
			if band.Load {
				b = append(b, band.Cols[:]...)
			}
		}
		for _, qd := range f.Vdc.Quads {
			regs := qd.Regs()
			b = append(b, regs[:]...)
		}
		for _, ch := range f.Vdc.Singles {
			regs := ch.Regs()
			b = append(b, regs[:]...)
		}
	case proto.FamCard:
		cw, ch := f.Caps.CellW(), f.Caps.CellH()
		b = append(b, byte(len(f.Cards)))
		for _, m := range f.Cards {
			for y := 0; y < ch; y++ {
				row := byte(m >> ((ch - 1 - y) * cw) & (1<<cw - 1))
				b = append(b, row<<(8-cw))
			}
		}
		for i := 0; i < len(f.Cells); {
			j := i
			for j < len(f.Cells) && j-i < 255 && f.Cells[j] == f.Cells[i] {
				j++
			}
			c := f.Cells[i]
			b = append(b, byte(j-i), byte(c.Card), c.Fg<<4|c.Bg)
			i = j
		}
	case proto.FamTile:
		b = append(b, f.Tiles.Shared)
		for _, inks := range f.Tiles.Palettes {
			b = append(b, inks[:]...)
		}
		across := f.W / f.Caps.CellW()
		for block := 0; block < len(f.Tiles.Pick); block += across {
			line := make([]byte, (across+3)/4)
			for col, pick := range f.Tiles.Pick[block : block+across] {
				line[col/4] |= pick << (col % 4 * 2)
			}
			b = append(b, line...)
		}
		b = appendRows(b, f.Slot, f.W, f.H)
	default:
		b = appendRows(b, f.Pix, f.W, f.H)
	}
	return b
}

// appendRows writes a picture of inks as rows of runs.
func appendRows(b []byte, pix []uint8, w, h int) []byte {
	same := func(y int) bool {
		if y == 0 {
			return false
		}
		for x := 0; x < w; x++ {
			if pix[y*w+x] != pix[(y-1)*w+x] {
				return false
			}
		}
		return true
	}
	for y := 0; y < h; {
		if same(y) {
			n := 1
			for y+n < h && n < 16 && same(y+n) {
				n++
			}
			b = append(b, proto.RowRepeat|byte(n-1))
			y += n
			continue
		}
		row := pix[y*w : y*w+w]
		for x := 0; x < w; {
			n := 1
			for x+n < w && row[x+n] == row[x] && n < 271 {
				n++
			}
			if n < 16 {
				b = append(b, row[x]<<4|byte(n))
			} else {
				b = append(b, row[x]<<4, byte(n-16))
			}
			x += n
		}
		y++
	}
	return b
}

// SceneFrames cuts a scene into CS_SCENE payloads: sv, flags, off16, bytes.
func SceneFrames(sv byte, scene []byte) [][]byte {
	var out [][]byte
	const room = proto.MaxPayload - 4
	for off := 0; off < len(scene); off += room {
		n := min(room, len(scene)-off)
		var flags byte
		if off+n == len(scene) {
			flags = proto.VLast
		}
		p := append([]byte{sv, flags, byte(off), byte(off >> 8)}, scene[off:off+n]...)
		if off == 0 {
			p[4+proto.SnSV] = sv
		}
		out = append(out, p)
	}
	return out
}
