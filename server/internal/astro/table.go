package astro

import "fujigolf/internal/proto"

// The frame's interrupts, by the scanline each is asked for (a line of the
// screen is two; INLIN's units). Each makes its writes in rows where what
// it writes is not shown, beginning about a scanline after it is asked
// for, so that it may come a scanline early or late and nothing differ:
//
//	TopScan    in the blank lines over the picture: the first band's
//	           registers, all nine
//	a band's   in the two rows before its first: its writes
//	UnderScan  in the blank lines under the picture: the words' registers
//	FrameScan  under the screen: the header's, and the frame's work
const (
	TopScan   = 2 * (PicLine - Blank)
	UnderScan = 2 * UnderLine
	FrameScan = 2 * Lines
	// the ports
	PortColour = 0x00 // 0-3 right of the boundary, 4-7 left of it
	PortSplit  = 0x09 // the boundary's byte, and the margins' value in its top two bits
)

// BandScan is the scanline the interrupt of a band at a row of the picture
// is asked for.
func BandScan(row int) int { return 2 * (PicLine + row - 2) }

// SplitByte is the boundary register's value for a split and the margins'
// pixel value.
func SplitByte(split int, margin uint8) uint8 { return uint8(split) | margin<<6 }

// Table is a picture's bands as the client keeps them, in a look for
// seat's shot. top is the first band's registers: the eight colours in the
// order one block write sends them (the left's slot 3 first, the right's
// slot 0 last), then the boundary. rest is every later band, the end
// among them: first the scanline of the first one's interrupt, then for
// each band a count, that many writes of a port and a value (the right's
// colours, the left's, the boundary), and the scanline of the next
// interrupt (UnderScan after the last).
//
// One band has a write the scene does not: the first that begins in the
// gauge's rows GaugeMidFrom to GaugeMidTo, if it writes none of the
// left's colours, writes the left's slot 3 what it holds already. Nothing
// changes by it; it is the write that becomes the gauge's blue while the
// gauge is up (GaugeTable), so that the band's interrupt is the same one
// then, and as quick.
func Table(bands []Band, lk *Look, seat int) (top [9]uint8, rest []uint8) {
	first := bands[0]
	for slot := 0; slot < 4; slot++ {
		top[3-slot] = lk.Colour(first.Left[slot], seat)
		top[7-slot] = lk.Colour(first.Right[slot], seat)
	}
	top[8] = SplitByte(first.Split, first.Margin)
	was, mid := first, false
	for _, band := range bands[1:] {
		var writes []uint8
		for slot := 0; slot < 4; slot++ {
			if band.Right[slot] != was.Right[slot] {
				writes = append(writes, PortColour+uint8(slot), lk.Colour(band.Right[slot], seat))
			}
		}
		lefts := false
		for slot := 0; slot < 4; slot++ {
			if band.Left[slot] != was.Left[slot] {
				writes = append(writes, PortColour+4+uint8(slot), lk.Colour(band.Left[slot], seat))
				lefts = true
			}
		}
		if band.Split != was.Split || band.Margin != was.Margin {
			writes = append(writes, PortSplit, SplitByte(band.Split, band.Margin))
		}
		if !mid && band.Row >= GaugeMidFrom && band.Row <= GaugeMidTo {
			mid = true
			if !lefts {
				writes = append(writes, PortColour+7, lk.Colour(band.Left[3], seat))
			}
		}
		rest = append(rest, uint8(BandScan(band.Row)), uint8(len(writes)/2))
		rest = append(rest, writes...)
		was = band
	}
	rest = append(rest, UnderScan)
	return top, rest
}

// TextBlock is a row of words' registers as one block write sends them and
// the boundary after: the header's, or (words true) the row's under the
// picture, whose accents are left's and right's.
func TextBlock(words bool, left, right uint8) [9]uint8 {
	if !words {
		return [9]uint8{White, Yellow, Cyan, Black, White, Yellow, Cyan, Black, 0}
	}
	return [9]uint8{White, Yellow, left, Black, White, Yellow, right, Black, WordsSplit}
}

// Golfers says whether a band's ink is the golfer's: its colour is the
// seat's whose shot it is, which the client puts in.
func Golfers(ink uint8) bool { return ink&proto.InkMask == proto.InkGolfer }
