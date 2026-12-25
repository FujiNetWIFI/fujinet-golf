package sms

import "log"

// The chip's 448 tiles as the client shares them out: the pictures' (two of
// them, when they fit together), the letters under and over the picture,
// what moves.
const (
	Solids   = 9 // the first of the pictures': a tile of each colour, always there
	PicTiles = 310
	HudTiles = 96
	SprTiles = 42 // the ball's 3, its shadow's 3, the aim mark, the falling mark, the pin's 3, the gauge's 16, the golfer's 15
	ManParts = 15
)

// Tables is what the client is given of the things' art: every different
// tile once, and which make what.
type Tables struct {
	Tiles      [][Tile][Tile]uint8
	Pole       int
	Man        [GolferPoses][]Part
	ManArt     []byte
	PinTop     []byte // by the pin's height: its topmost tile, and the one under that
	PinNext    []byte
	GaugeFull  []byte // from the top
	GaugeEmpty []byte
	index      map[[Tile][Tile]uint8]int
}

func (tab *Tables) tile(art [Tile][Tile]uint8) byte {
	num, have := tab.index[art]
	if !have {
		num = len(tab.Tiles)
		tab.index[art] = num
		tab.Tiles = append(tab.Tiles, art)
	}
	if num > 255 {
		log.Fatal("too much art")
	}
	return byte(num)
}

// MakeTables has the balls first, then the shadows, the aim mark, the
// falling mark and the pole: the client copies those eight and the pole
// as they stand.
func MakeTables() *Tables {
	tab := &Tables{index: map[[Tile][Tile]uint8]int{}}
	things := [][Tile][Tile]uint8{ballArt(1), ballArt(2), ballArt(3), shadeArt(1), shadeArt(2), shadeArt(3), aimArt, markArt}
	for idx, art := range things {
		if tab.tile(art) != byte(idx) {
			log.Fatal("two things alike")
		}
	}
	tall := pinArt(PinMax)
	tab.Pole = int(tab.tile(tall[0]))
	for high := 0; high <= PinMax; high++ {
		parts := pinArt(high)
		top, next := byte(tab.Pole), byte(tab.Pole)
		for idx, art := range parts {
			switch num := tab.tile(art); idx {
			case len(parts) - 1:
				top = num
			case len(parts) - 2:
				next = num
			default:
				if int(num) != tab.Pole {
					log.Fatal("a flag of three tiles")
				}
			}
		}
		tab.PinTop, tab.PinNext = append(tab.PinTop, top), append(tab.PinNext, next)
	}
	for above := GaugeMax; above > -GaugeLow; above -= Tile {
		tab.GaugeFull = append(tab.GaugeFull, tab.tile(gaugeArt(above, GaugeMax)))
		tab.GaugeEmpty = append(tab.GaugeEmpty, tab.tile(gaugeArt(above, -GaugeLow-1)))
	}
	for pose := range tab.Man {
		tab.Man[pose] = Parts(pose)
		if len(tab.Man[pose]) > ManParts {
			log.Fatal("a big golfer")
		}
		for _, part := range tab.Man[pose] {
			tab.ManArt = append(tab.ManArt, tab.tile(part.Art))
		}
	}
	return tab
}

// Planes is a tile as the chip has it: four bytes a line, a bit of each
// pixel's number in each, the leftmost pixel the high bit.
func Planes(art [Tile][Tile]uint8) (data [4 * Tile]byte) {
	for line := range art {
		for col, ink := range art[line] {
			for plane := 0; plane < 4; plane++ {
				data[line*4+plane] |= ink >> plane & 1 << (7 - col)
			}
		}
	}
	return
}
