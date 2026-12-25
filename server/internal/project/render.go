package project

import (
	"math"
	"sort"

	"fujigolf/internal/course"
	"fujigolf/internal/proto"
)

// Picture is a view as classes, before it is fitted to a client.
type Picture struct {
	W, H int
	Pix  []uint8   // a class a pixel
	Near []float32 // the depth of the tree in front at a pixel (0: none)

	Cam          *Camera
	BallX, BallY int // the ball at rest (BallX < 0: not in the picture)
	PinX, PinY   int // the pin's foot
	PinH         int // its height, rows (0: not in sight)
	AimRow       int
	AimX         int // the aim mark at rest, quarter pixels
	AimLo, AimHi int
}

func (p *Picture) At(x, y int) uint8 { return p.Pix[y*p.W+x] }

var groundClass = [...]uint8{
	course.Rough:   proto.CRough,
	course.Fairway: proto.CFairway,
	course.Green:   proto.CGreen,
	course.Sand:    proto.CSand,
	course.Water:   proto.CWater,
	course.Out:     proto.CRough,
}

// what the cup is drawn as: wider than it is, to be seen
const cupShown = 0.16

// Render draws hole h through cam for a client of shape cp. aim is the
// heading the aim mark rests on (the caddie's line).
func Render(h *course.Hole, cam *Camera, cp Caps, aim float64) *Picture {
	p := &Picture{W: cp.W, H: cp.H, Cam: cam, BallX: -1}
	p.Pix = make([]uint8, cp.W*cp.H)
	p.Near = make([]float32, cp.W*cp.H)
	if cam.Kind == proto.SkMap {
		p.renderMap(h, cp)
	} else {
		p.renderGround(h, cp)
		if !cp.Plain() && cam.Horizon > 0 {
			p.treeline()
		}
		p.renderTrees(h, cp)
	}

	// the things the client draws itself
	if sx, sy, _, ok := cam.Project(cam.Ball.X, cam.Ball.Y, 0); ok && cam.Kind != proto.SkMap {
		p.BallX, p.BallY = int(sx), int(sy)
	}
	if sx, sy, d, ok := cam.Project(h.Pin.X, h.Pin.Y, 0); ok && sx >= 0 && sx < float64(cp.W) && sy >= 0 && sy < float64(cp.H) {
		p.PinX, p.PinY = int(sx), int(sy)
		tall := 2.4 * cam.FY / d
		if cam.Kind == proto.SkMap {
			tall = 0
		}
		p.PinH = int(math.Max(tall, math.Max(5, float64(cp.H)/16)))
		p.PinH = min(p.PinH, p.PinY+1, 255)
	}
	p.AimRow = cam.AimRow(h.Pin)
	q := float64(proto.AimQuarter)
	clampQ := func(x float64) int { return max(0, min(cp.W*proto.AimQuarter-1, int(math.Round(x*q)))) }
	p.AimX = clampQ(cam.AimX(aim, h.Pin))
	p.AimLo, p.AimHi = 0, cp.W*proto.AimQuarter-1
	return p
}

// renderGround fills the picture with sky and ground. A row far away spans
// many yards: there each pixel is the commonest of three samples up and
// down it, so a thin thing does not flicker in and out as the view moves.
func (p *Picture) renderGround(h *course.Hole, cp Caps) {
	cam := p.Cam
	for y := 0; y < p.H; y++ {
		var offs []float64
		g0, ok0 := cam.Ground(cam.CX, float64(y))
		g1, ok1 := cam.Ground(cam.CX, float64(y)+1)
		switch {
		case !ok1:
			for x := 0; x < p.W; x++ {
				p.Pix[y*p.W+x] = proto.CSky
			}
			continue
		case !ok0 || g0.Dist(g1) > 1.5:
			offs = []float64{0.5, 0.2, 0.8}
		default:
			offs = []float64{0.5}
		}
		for x := 0; x < p.W; x++ {
			var got [3]uint8
			n := 0
			for _, o := range offs {
				g, ok := cam.Ground(float64(x)+0.5, float64(y)+o)
				if !ok {
					continue
				}
				c := groundClass[h.At(g.X, g.Y)]
				if cam.Kind == proto.SkPutt && c == proto.CGreen && g.Dist(h.Pin) < cupShown {
					c = proto.CCup
				}
				got[n] = c
				n++
			}
			c := uint8(proto.CSky)
			switch {
			case n == 3 && got[1] == got[2]:
				c = got[1]
			case n > 0:
				c = got[0]
			}
			p.Pix[y*p.W+x] = c
		}
	}
	if cam.Kind == proto.SkPutt {
		// the cup is never smaller than a dot
		if sx, sy, _, ok := cam.Project(h.Pin.X, h.Pin.Y, 0); ok {
			x, y := int(sx), int(sy)
			for dx := -1; dx <= 0; dx++ {
				if xx := x + dx; xx >= 0 && xx < p.W && y >= 0 && y < p.H {
					p.Pix[y*p.W+xx] = proto.CCup
				}
			}
		}
	}
}

// wave is a smooth bumpy number in 0..1 for an angle: the far treeline's
// and the crowns' outlines.
func wave(a, seed float64) float64 {
	return 0.5 + 0.25*math.Sin(a*7.3+seed) + 0.15*math.Sin(a*17.1+seed*2.7) + 0.10*math.Sin(a*41+seed*5.1)
}

// treeline draws far woods standing on the horizon, the same woods from
// wherever the view turns.
func (p *Picture) treeline() {
	cam := p.Cam
	tall := math.Max(2, 0.05*float64(p.H))
	for x := 0; x < p.W; x++ {
		bear := cam.Heading + math.Atan((float64(x)+0.5-cam.CX)/cam.FX*math.Cos(cam.Pitch))
		n := int(math.Round(tall * (0.45 + 0.55*wave(bear*6, 1.3))))
		for y := cam.Horizon - n; y < cam.Horizon; y++ {
			if y >= 0 && y < p.H {
				p.Pix[y*p.W+x] = proto.CLeaf
			}
		}
	}
}

// crownEdge is a crown's half-width at u (0 at its foot, 1 at its tip) as a
// share of the tree's crown radius: the tree's silhouette, a little
// different on each side (side -1 or 1) and for each tree (seed).
func crownEdge(kind int, u, side, seed float64) float64 {
	switch kind {
	case course.TreePine:
		// three tiers, each widening downward
		tier := math.Mod((1-u)*3, 1)
		return (1 - u) * (0.55 + 0.45*tier) * 1.15
	case course.TreeBush:
		return math.Sqrt(math.Max(0, 1-u*u)) * (0.85 + 0.3*wave(u*2+side, seed))
	}
	v := 2*u - 1
	return math.Sqrt(math.Max(0, 1-v*v)) * (0.78 + 0.44*wave(u*1.6+side*0.7, seed+side))
}

// renderTrees draws the trees over the ground, far ones first, and notes
// each tree pixel's depth so a ball beyond it can hide.
func (p *Picture) renderTrees(h *course.Hole, cp Caps) {
	cam := p.Cam
	type seen struct {
		i     int
		depth float64
	}
	var list []seen
	for i, t := range h.Trees {
		if _, _, d, ok := cam.Project(t.X, t.Y, 0); ok && d > 1.5 {
			list = append(list, seen{i, d})
		}
	}
	sort.Slice(list, func(a, b int) bool { return list[a].depth > list[b].depth })
	put := func(x, y int, c uint8, d float64) {
		if x >= 0 && x < p.W && y >= 0 && y < p.H {
			p.Pix[y*p.W+x] = c
			p.Near[y*p.W+x] = float32(d)
		}
	}
	for _, s := range list {
		t := h.Trees[s.i]
		sx, foot, d, _ := cam.Project(t.X, t.Y, 0)
		_, top, _, ok := cam.Project(t.X, t.Y, t.H)
		if !ok {
			continue
		}
		base, r := t.Crown()
		rows := foot - top
		if rows < 2 { // never smaller than a speck
			top, rows = foot-2, 2
		}
		rpx := math.Max(0.5, r*cam.FX/d)
		tpx := math.Max(0.5, course.TrunkR*1.6*cam.FX/d)
		if sx+rpx*1.4 < 0 || sx-rpx*1.4 >= float64(p.W) {
			continue
		}
		seed := float64(s.i)*1.7 + t.X*0.13
		share := base / t.H // the trunk's share of the height
		y0, y1 := int(math.Floor(top)), int(math.Ceil(foot))
		for y := max(y0, 0); y < min(y1, p.H); y++ {
			z := (foot - (float64(y) + 0.5)) / rows // 0 at the ground, 1 at the tip
			if z < 0 || z > 1 {
				continue
			}
			if z < share {
				if t.Kind == course.TreeBush {
					continue
				}
				for x := int(math.Round(sx - tpx)); x < int(math.Round(sx+tpx)) || x == int(math.Round(sx-tpx)); x++ {
					put(x, y, proto.CTrunk, d)
				}
				continue
			}
			u := (z - share) / (1 - share)
			l := math.Max(0.5, rpx*crownEdge(t.Kind, u, -1, seed))
			rr := math.Max(0.5, rpx*crownEdge(t.Kind, u, 1, seed))
			xa, xb := int(math.Round(sx-l)), int(math.Round(sx+rr))
			if xb <= xa {
				xb = xa + 1
			}
			for x := xa; x < xb; x++ {
				c := uint8(proto.CLeaf)
				switch {
				case t.Kind == course.TreePine:
					c = proto.CDark
				case !cp.Plain() && rpx >= 3:
					// the crown's lower right is in shade
					if xr := (float64(x) + 0.5 - sx) / rpx; xr-1.1*(u-0.5) > 0.42 {
						c = proto.CDark
					}
				}
				put(x, y, c, d)
			}
		}
	}
}

// renderMap draws the hole from above: each pixel the commonest ground
// under it, the land beyond the bounds dark, trees as dots.
func (p *Picture) renderMap(h *course.Hole, cp Caps) {
	cam := p.Cam
	offs := [...]float64{0.5, 0.17, 0.83}
	// what is not the hole is the dark; for a client whose cards are an ink
	// on a paper (the H19), where the dark is the pines' white, the sky; for
	// a client of two inks a row (the Atari 2600) the rough's colour: dark
	// down both sides would be an ink of every row; and for an 8244 (the
	// Odyssey 2), whose grid has better things to show
	outside := uint8(proto.CDark)
	if cp.Paper() != 0 {
		outside = proto.CSky
	}
	if cp.TwoInk() || cp.Family == proto.FamVdc {
		outside = proto.CRough
	}
	for y := 0; y < p.H; y++ {
		for x := 0; x < p.W; x++ {
			var count [proto.NClasses]int
			best := outside
			for i, oy := range offs {
				for j, ox := range offs {
					g, _ := cam.Ground(float64(x)+ox, float64(y)+oy)
					class := outside
					if k := h.At(g.X, g.Y); k != course.Out {
						class = groundClass[k]
					}
					count[class]++
					if i == 0 && j == 0 {
						best = class
					}
				}
			}
			for c, n := range count {
				if n > count[best] {
					best = uint8(c)
				}
			}
			p.Pix[y*p.W+x] = best
		}
	}
	for _, t := range h.Trees {
		sx, sy, _, _ := cam.Project(t.X, t.Y, 0)
		_, r := t.Crown()
		rx, ry := math.Max(0.5, r*cam.ScaleX), math.Max(0.5, r*cam.Scale)
		c := uint8(proto.CLeaf)
		if t.Kind == course.TreePine {
			c = proto.CDark
		}
		for y := int(math.Round(sy - ry)); y < max(int(math.Round(sy+ry)), int(math.Round(sy-ry))+1); y++ {
			for x := int(math.Round(sx - rx)); x < max(int(math.Round(sx+rx)), int(math.Round(sx-rx))+1); x++ {
				if x >= 0 && x < p.W && y >= 0 && y < p.H {
					dx, dy := (float64(x)+0.5-sx)/rx, (float64(y)+0.5-sy)/ry
					if dx*dx+dy*dy <= 1.2 || (rx <= 0.5 && ry <= 0.5) {
						p.Pix[y*p.W+x] = c
					}
				}
			}
		}
	}
}
