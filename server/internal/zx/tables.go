package zx

import "fujigolf/internal/proto"

// What the client's tables hold, in the shapes its code reads them
// (cmd/zxgen writes them out).

// The clean picture in the client's memory, and its attributes: a cell's
// eight bytes together, 32 cells to a page.
const (
	CleanAt     = 0xE800
	CleanAttrAt = 0xF900
	CleanLen    = PicR * Cols * Cell
)

// Classes a side of the pairs' table: a scene's class is four bits.
const pairSide = 16

// PairTables is PairOf for the decoder, by class one times 16 and class
// two: the attribute, and where MixTable has the two kinds' lines.
func PairTables() (attr, kinds []byte) {
	for one := 0; one < pairSide; one++ {
		for two := 0; two < pairSide; two++ {
			pair := PairOf(uint8(min(one, proto.NClasses-1)), uint8(min(two, proto.NClasses-1)))
			attr = append(attr, pair.Attr)
			kinds = append(kinds, byte(pair.One<<2|pair.Two)<<4)
		}
	}
	return
}

// OneTables is that for a cell of one class, as most are: its attribute,
// and its eight bytes.
func OneTables() (attr, fill []byte) {
	for one := 0; one < pairSide; one++ {
		class := uint8(min(one, proto.NClasses-1))
		pair := PairOf(class, class)
		attr = append(attr, pair.Attr)
		for line := 0; line < Cell; line++ {
			fill = append(fill, Fill(pair.One, line))
		}
	}
	return
}

// MixTable is, for each two kinds, the cell's eight lines: what the mask of
// class two's pixels is ANDed with, then what that is XORed with.
func MixTable() (out []byte) {
	for one := 0; one < 4; one++ {
		for two := 0; two < 4; two++ {
			for line := 0; line < Cell; line++ {
				out = append(out, Fill(one, line)^Fill(two, line), Fill(one, line))
			}
		}
	}
	return
}

// GolferCells is his poses a cell at a time, eight bytes each.
func GolferCells() (out []byte) {
	for pose := range Golfer {
		for row := 0; row < GolferRows; row++ {
			for col := 0; col < GolferCols; col++ {
				for line := 0; line < Cell; line++ {
					out = append(out, Golfer[pose][row*Cell+line][col])
				}
			}
		}
	}
	return
}

// GaugeRows is the empty gauge's rows, from GaugeLow under the line up.
func GaugeRows() (out []byte) {
	for rise := -GaugeLow; rise <= GaugeMax; rise++ {
		out = append(out, GaugeRow(rise, 0, NoMark))
	}
	return
}

// Clean is the picture as the client keeps it: its cells, then their
// attributes.
func (scr *Screen) Clean() (out []byte) {
	for _, square := range scr.clean {
		out = append(out, square.Bits[:]...)
	}
	for _, square := range scr.clean {
		out = append(out, square.Attr)
	}
	return
}

// SetClean is Clean's inverse, the picture shown with nothing on it. The
// client marks a cell it has yet to draw again in the attribute's top bit.
func (scr *Screen) SetClean(cells, attrs []byte) {
	for idx := range scr.clean {
		square := &scr.clean[idx]
		copy(square.Bits[:], cells[idx*Cell:])
		square.Attr = attrs[idx] &^ 0x80
		scr.put(idx%Cols, idx/Cols, *square)
	}
}

// Shown is the picture as the screen has it now, in Clean's order.
func (scr *Screen) Shown() (cells, attrs []byte) {
	for row := 0; row < PicR; row++ {
		for col := 0; col < Cols; col++ {
			for line := 0; line < Cell; line++ {
				cells = append(cells, scr.Bits[(PicY+row*Cell+line)*Cols+col])
			}
			attrs = append(attrs, scr.Attr[(PicY/Cell+row)*Cols+col])
		}
	}
	return
}

// SaidLen is the length of what the client keeps of what is on its picture
// (src/zxspectrum/zxview.c's zt_said).
const SaidLen = 19

// Said is that as Things: what the game last said, field by field.
func Said(data []byte) Things {
	get16 := func(off int) int { return int(data[off]) | int(data[off+1])<<8 }
	spot := None()
	spot.PinX, spot.PinY, spot.PinH = get16(0), int(data[2]), int(data[3])
	if data[6] != 0xFF {
		spot.Aim, spot.AimRow = get16(4), int(data[6])
	}
	if data[7] != 0xFF {
		spot.Pose, spot.Seat = int(data[7]), int(data[8])
	}
	spot.GolferX, spot.GolferY = get16(9), int(data[11])
	spot.BallX, spot.BallY, spot.Size = get16(12), int(data[14]), int(data[15])
	if data[16] != 0xFF {
		spot.Shadow = int(data[16])
	}
	if data[17] != 0xFF {
		spot.Gauge, spot.Mark = int(data[17]), int(int8(data[18]))
	}
	return spot
}
