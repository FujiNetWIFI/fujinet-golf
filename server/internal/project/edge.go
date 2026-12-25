package project

import "fujigolf/internal/proto"

// edge draws a dark line around the green, the sand and the water, on the
// rough and the fairway beside them (never on the thing itself: a far one
// is a row or two), for a client that asks for it (CapEdge). Trees and
// what else stands on the ground stay in front of it.
func (p *Picture) edge() {
	marked := func(col, row int) bool {
		if col < 0 || row < 0 || col >= p.W || row >= p.H {
			return false
		}
		class := p.At(col, row)
		return class == proto.CGreen || class == proto.CSand || class == proto.CWater
	}
	var line []int
	for row := 0; row < p.H; row++ {
		for col := 0; col < p.W; col++ {
			if class := p.At(col, row); class != proto.CRough && class != proto.CFairway {
				continue
			}
			if marked(col-1, row) || marked(col+1, row) || marked(col, row-1) || marked(col, row+1) {
				line = append(line, row*p.W+col)
			}
		}
	}
	for _, at := range line {
		p.Pix[at] = proto.CDark
	}
}
