package project

import "fujigolf/internal/proto"

// outline lists the classes a palette display may draw an outline in, the
// darkest first.
var outline = []uint8{proto.CDark, proto.CCup, proto.CTrunk}

// fitPal leaves in each cell of cw x ch pixels the classes of one palette
// half only (Apple II hi-res: a byte's seven dots share one palette bit, so
// blue cannot sit in a byte with green). Where a cell holds classes of both
// halves, the half that weighs more keeps it and the other's pixels become
// an outline: the darkest class both halves can show. A class neither half
// can show becomes its nearest.
func (f *Fitted) fitPal() {
	cw, ch := f.Caps.CellW(), f.Caps.CellH()
	a, b := f.Caps.Fg, f.Caps.Fg2
	edge := -1
	for _, c := range outline {
		if a&b&(1<<c) != 0 {
			edge = int(c)
			break
		}
	}
	for cy := 0; cy < f.H; cy += ch {
		for cx := 0; cx < f.W; cx += cw {
			var count [proto.NClasses]int
			for y := cy; y < cy+ch; y++ {
				for x := cx; x < cx+cw; x++ {
					count[f.Pix[y*f.W+x]]++
				}
			}
			var wa, wb float64 // what only one half can show
			for c, n := range count {
				switch s := float64(n) * weight[c]; {
				case a&^b&(1<<c) != 0:
					wa += s
				case b&^a&(1<<c) != 0:
					wb += s
				}
			}
			kept := a | b
			switch {
			case wa > 0 && wb > 0 && wa >= wb:
				kept = a
			case wa > 0 && wb > 0:
				kept = b
			case wa > 0:
				kept = a
			case wb > 0:
				kept = b
			}
			for y := cy; y < cy+ch; y++ {
				for x := cx; x < cx+cw; x++ {
					c := f.Pix[y*f.W+x]
					switch {
					case kept&(1<<c) != 0:
					case (a|b)&(1<<c) != 0 && edge >= 0:
						f.Pix[y*f.W+x] = uint8(edge)
					default:
						f.Pix[y*f.W+x] = stand(c, kept, &count)
					}
				}
			}
		}
	}
}
