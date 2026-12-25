// Package view is the reference client: it turns the bytes a client is
// sent back into what the client shows. The tests hold every real client
// to it, and refview draws with it.
package view

import (
	"errors"

	"fujigolf/internal/o2"
	"fujigolf/internal/project"
	"fujigolf/internal/proto"
)

// Scene is a decoded SCENE.
type Scene struct {
	Kind         int
	W, H         int
	Horizon      int // -1: above the picture
	BallX, BallY int // BallX -1: none
	PinX, PinY   int
	PinH         int
	AimRow       int
	AimX         int // quarter pixels
	AimLo, AimHi int
	Pix          []uint8 // a class a pixel
	Slot         []uint8 // FamLine: the slot a pixel
	Bands        []project.Band
	Cards        int                 // FamCard: patterns sent
	Pats         []byte              // ...their rows, a cell's height in bytes each
	Cells        []project.Cell      // ...and the cells
	Split        []project.SplitBand // FamSplit: the bands, the end's last (Pix: an ink a pixel)
	Writes       []int               // ...and how many registers each writes
	Vdc          *o2.Picture         // FamVdc: the chip's registers (Pix: a colour a pixel)
	Tiles        *project.Tiles      // FamTile: the palettes and each block's (Slot: the slot a pixel)
}

var errShort = errors.New("scene: short")

// Decode reads a SCENE for a client of shape cp.
func Decode(b []byte, cp project.Caps) (*Scene, error) {
	if len(b) < proto.SceneHdr {
		return nil, errShort
	}
	get16 := func(off int) int { return int(b[off]) | int(b[off+1])<<8 }
	s := &Scene{Kind: int(b[proto.SnKind]), W: cp.W, H: cp.H, Horizon: int(b[proto.SnHorizon]),
		BallX: get16(proto.SnBallX), BallY: int(b[proto.SnBallY]),
		PinX: get16(proto.SnPinX), PinY: int(b[proto.SnPinY]), PinH: int(b[proto.SnPinH]),
		AimRow: int(b[proto.SnAimRow]), AimX: get16(proto.SnAimX), AimLo: get16(proto.SnAimLo), AimHi: get16(proto.SnAimHi)}
	if s.Horizon == proto.NoHorizon {
		s.Horizon = -1
	}
	if s.BallX == proto.NoBall {
		s.BallX = -1
	}
	b = b[proto.SceneHdr:]
	s.Pix = make([]uint8, cp.W*cp.H)
	var err error
	switch cp.Family {
	case proto.FamLine:
		if len(b) < 1 {
			return nil, errShort
		}
		n, k := int(b[0]), cp.Inks()
		b = b[1:]
		if n == 0 || len(b) < n*(1+k) {
			return nil, errShort
		}
		for i := 0; i < n; i++ {
			s.Bands = append(s.Bands, project.Band{Row: int(b[0]), Inks: append([]uint8(nil), b[1:1+k]...)})
			b = b[1+k:]
		}
		s.Slot = make([]uint8, cp.W*cp.H)
		if b, err = rows(b, s.Slot, cp.W, cp.H); err != nil {
			return nil, err
		}
		band := -1
		for y := 0; y < cp.H; y++ {
			for band+1 < len(s.Bands) && s.Bands[band+1].Row <= y {
				band++
			}
			if band < 0 {
				return nil, errors.New("scene: no band at the top")
			}
			for x := 0; x < cp.W; x++ {
				v := s.Slot[y*cp.W+x]
				if int(v) >= k {
					return nil, errors.New("scene: no such slot")
				}
				s.Pix[y*cp.W+x] = s.Bands[band].Inks[v]
			}
		}
	case proto.FamSplit:
		if len(b) < 1 {
			return nil, errShort
		}
		num := int(b[0])
		b = b[1:]
		var now project.SplitBand
		for band := 0; band < num; band++ {
			if len(b) < 2 || len(b) < 2+2*int(b[1]&15+b[1]>>4) {
				return nil, errShort
			}
			now.Row = int(b[0])
			right, writes := int(b[1]&15), int(b[1]&15+b[1]>>4)
			b = b[2:]
			for write := 0; write < writes; write++ {
				target, value := int(b[0]), b[1]
				b = b[2:]
				switch {
				case target < 4 && write < right:
					now.Right[target] = value
				case target >= 4 && target < 8 && write >= right:
					now.Left[target-4] = value
				case target == proto.SplitTarget && write == writes-1 && write >= right:
					now.Split, now.Margin = int(value&63), value>>proto.SplitMargin
				default:
					return nil, errors.New("scene: bad band write")
				}
			}
			if (band == 0) != (now.Row == 0) || (band == 0 && writes != 9) || now.Split*proto.SplitGrid > cp.W ||
				(band > 0 && now.Row <= s.Split[band-1].Row) || now.Row > cp.H || (band == num-1) != (now.Row == cp.H) {
				return nil, errors.New("scene: bad band")
			}
			s.Split = append(s.Split, now)
			s.Writes = append(s.Writes, writes)
		}
		if num < 2 {
			return nil, errors.New("scene: no bands")
		}
		s.Slot = make([]uint8, cp.W*cp.H)
		if b, err = rows(b, s.Slot, cp.W, cp.H); err != nil {
			return nil, err
		}
		band := 0
		for y := 0; y < cp.H; y++ {
			for s.Split[band+1].Row <= y {
				band++
			}
			at := s.Split[band]
			for x := 0; x < cp.W; x++ {
				v := s.Slot[y*cp.W+x]
				if int(v) >= cp.Inks() {
					return nil, errors.New("scene: no such slot")
				}
				ink := at.Right[v]
				if x < at.Split*proto.SplitGrid {
					ink = at.Left[v]
				}
				s.Pix[y*cp.W+x] = ink & proto.InkMask
			}
		}
	case proto.FamVdc:
		if b, err = s.vdc(b); err != nil {
			return nil, err
		}
	case proto.FamCard:
		cw, ch := cp.CellW(), cp.CellH()
		if len(b) < 1 || len(b) < 1+int(b[0])*ch {
			return nil, errShort
		}
		s.Cards = int(b[0])
		pats := b[1 : 1+s.Cards*ch]
		s.Pats = append([]byte(nil), pats...)
		b = b[1+s.Cards*ch:]
		cols, cells := cp.W/cw, cp.W/cw*(cp.H/ch)
		for i := 0; i < cells; {
			if len(b) < 3 || b[0] == 0 || i+int(b[0]) > cells || int(b[1]) > s.Cards {
				return nil, errors.New("scene: bad cells")
			}
			n, card, fg, bg := int(b[0]), int(b[1]), b[2]>>4, b[2]&15
			b = b[3:]
			for cell := 0; cell < n; cell++ {
				s.Cells = append(s.Cells, project.Cell{Card: card, Fg: fg, Bg: bg})
			}
			for ; n > 0; n, i = n-1, i+1 {
				cx, cy := i%cols*cw, i/cols*ch
				for y := 0; y < ch; y++ {
					var row byte
					if card > 0 {
						row = pats[(card-1)*ch+y]
					}
					for x := 0; x < cw; x++ {
						v := bg
						if row&(0x80>>x) != 0 {
							v = fg
						}
						s.Pix[(cy+y)*cp.W+cx+x] = v
					}
				}
			}
		}
	case proto.FamTile:
		across, down := cp.W/cp.CellW(), cp.H/cp.CellH()
		line := (across + 3) / 4
		if len(b) < 1+3*cp.Palettes()+line*down {
			return nil, errShort
		}
		s.Tiles = &project.Tiles{Shared: b[0]}
		b = b[1:]
		for num := 0; num < cp.Palettes(); num++ {
			s.Tiles.Palettes = append(s.Tiles.Palettes, [3]uint8(b[:3]))
			b = b[3:]
		}
		for block := 0; block < across*down; block++ {
			pick := b[block/across*line+block%across/4] >> (block % across % 4 * 2) & 3
			if int(pick) >= cp.Palettes() {
				return nil, errors.New("scene: no such palette")
			}
			s.Tiles.Pick = append(s.Tiles.Pick, pick)
		}
		b = b[line*down:]
		s.Slot = make([]uint8, cp.W*cp.H)
		if b, err = rows(b, s.Slot, cp.W, cp.H); err != nil {
			return nil, err
		}
		for idx, slot := range s.Slot {
			if slot > 3 {
				return nil, errors.New("scene: no such slot")
			}
			s.Pix[idx] = s.Tiles.Class(idx/cp.W/cp.CellH()*across+idx%cp.W/cp.CellW(), slot)
		}
	default:
		if b, err = rows(b, s.Pix, cp.W, cp.H); err != nil {
			return nil, err
		}
	}
	if len(b) != 0 {
		return nil, errors.New("scene: bytes left over")
	}
	most := uint8(proto.NClasses)
	if cp.Family == proto.FamVdc {
		most = 16
	}
	if cp.Family == proto.FamSplit {
		most = proto.InkNone // (a split picture has the pin in it: its white and its flag's ink)
	}
	for _, c := range s.Pix {
		if c >= most {
			return nil, errors.New("scene: no such class")
		}
	}
	return s, nil
}

// vdc reads the 8244's registers.
func (s *Scene) vdc(b []byte) ([]byte, error) {
	if len(b) < 2 {
		return nil, errShort
	}
	bands, quads, ones := int(b[0]&15), int(b[0]>>proto.VdcQuads), int(b[1])
	b = b[2:]
	s.Vdc = &o2.Picture{}
	for num := 0; num < bands; num++ {
		if len(b) < 2 {
			return nil, errShort
		}
		band := o2.Band{Row: int(b[0] &^ proto.VdcLoad), Load: b[0]&proto.VdcLoad != 0}
		band.Back, band.Grid = o2.ColorInks(b[1])
		b = b[2:]
		if band.Load {
			if len(b) < o2.Cols {
				return nil, errShort
			}
			copy(band.Cols[:], b)
			b = b[o2.Cols:]
		}
		if (num == 0) != (band.Row == 0) || (num == 0 && !band.Load) || band.Row >= s.H ||
			(num > 0 && band.Row <= s.Vdc.Bands[num-1].Row) {
			return nil, errors.New("scene: bad band")
		}
		s.Vdc.Bands = append(s.Vdc.Bands, band)
	}
	if bands == 0 {
		return nil, errors.New("scene: no bands")
	}
	if len(b) < 10*quads+4*ones {
		return nil, errShort
	}
	for ; quads > 0; quads-- {
		s.Vdc.Quads = append(s.Vdc.Quads, o2.QuadOf([10]uint8(b[:10])))
		b = b[10:]
	}
	for ; ones > 0; ones-- {
		s.Vdc.Singles = append(s.Vdc.Singles, o2.CharOf([4]uint8(b[:4])))
		b = b[4:]
	}
	copy(s.Pix, s.Vdc.Pixels())
	return b, nil
}

// rows reads rows of runs into pix.
func rows(b []byte, pix []uint8, w, h int) ([]byte, error) {
	for y := 0; y < h; {
		if len(b) == 0 {
			return nil, errShort
		}
		if b[0]&0xF0 == proto.RowRepeat {
			n := int(b[0]&15) + 1
			b = b[1:]
			if y == 0 || y+n > h {
				return nil, errors.New("scene: bad row repeat")
			}
			for ; n > 0; n, y = n-1, y+1 {
				copy(pix[y*w:y*w+w], pix[(y-1)*w:y*w])
			}
			continue
		}
		for x := 0; x < w; {
			if len(b) == 0 {
				return nil, errShort
			}
			ink, n := b[0]>>4, int(b[0]&15)
			b = b[1:]
			if n == 0 {
				if len(b) == 0 {
					return nil, errShort
				}
				n = int(b[0]) + 16
				b = b[1:]
			}
			if ink == 15 || x+n > w {
				return nil, errors.New("scene: bad run")
			}
			for ; n > 0; n, x = n-1, x+1 {
				pix[y*w+x] = ink
			}
		}
		y++
	}
	return b, nil
}

// Frame is the ball as the client shows it on one frame.
type Frame struct {
	X, Y, SY int // pixels
	Size     int // 0: the ball is hidden
	Shadow   bool
	Sounds   []byte
	Swing    bool // the golfer's swing starts here
}

// Play runs SCRIPT segments the way a client does and returns every frame.
func Play(segs [][]byte) ([]Frame, error) {
	var out []Frame
	var x, y, s int
	size, shadow := 0, false
	var sounds []byte
	swing := false
	show := func() {
		out = append(out, Frame{X: x >> 8, Y: y >> 8, SY: s >> 8, Size: size, Shadow: shadow, Sounds: sounds, Swing: swing})
		sounds, swing = nil, false
	}
	for _, b := range segs {
		ended := false
		for len(b) > 0 && !ended {
			op := int(b[0])
			if op >= len(project.OpLen) || len(b) < project.OpLen[op] {
				return nil, errors.New("script: bad op")
			}
			a := b[1:project.OpLen[op]]
			b = b[project.OpLen[op]:]
			switch op {
			case proto.OpEnd:
				ended = true
			case proto.OpSet:
				x = int(a[0]) | int(a[1])<<8 | int(a[2])<<16
				y = int(a[3]) | int(a[4])<<8
				s = int(a[5]) | int(a[6])<<8
			case proto.OpFly:
				vx := int(int16(uint16(a[1]) | uint16(a[2])<<8))
				vy := int(int16(uint16(a[3]) | uint16(a[4])<<8))
				vs := int(int16(uint16(a[5]) | uint16(a[6])<<8))
				for n := int(a[0]); n > 0; n-- {
					x, y, s = x+vx, y+vy, s+vs
					show()
				}
			case proto.OpSize:
				size, shadow = int(a[0]&^proto.SizeNoShadow), a[0]&proto.SizeNoShadow == 0
			case proto.OpSound:
				sounds = append(sounds, a[0])
			case proto.OpWait:
				for n := int(a[0]); n > 0; n-- {
					show()
				}
			case proto.OpSwing:
				swing = true
			}
		}
		if !ended || len(b) != 0 {
			return nil, errors.New("script: a segment must end in OpEnd")
		}
	}
	return out, nil
}
