package ibmpc

import "math"

// The golfer, drawn for the PC: forty pixels by forty-eight rows, seen as
// the camera sees him, from behind the ball and down the line of the shot.
// He stands left of the ball and faces it, bent to it, so he is in profile;
// the club reaches the ground beside the ball. His body is the same in
// every pose; the arms and the club are put on for each. Original art, made
// here from a few shapes so that all three screens' are one drawing: four
// colours on CGA, the sixteen on a PCjr or a Tandy, three tones a part on
// VGA with the light from the left.
const (
	GolferW  = 40
	GolferH  = 48
	GolferDX = 36 // the ball's x, from the box's left edge
	GolferDY = 45 // the ball's row, from the box's top
	Poses    = 5  // address, half way back, the top, through the ball, the finish
)

// The parts of him.
const (
	GClear = iota
	GEdge  // the dark around him
	GCap
	GSkin
	GShirt
	GTrouser
	GShoe
	GShaft
	GClubHead
	GRegions
)

// Wear is a part's two pixel values on CGA and in the sixteen, checked
// (the same twice: one colour).
type Wear [GRegions][2]uint8

// the golfer's colours in the DAC, from GolfBase: the edge, then light,
// middle and dark of the cap, the skin, the shirt, the trousers and the
// shoes, then the shaft and the club's head
var golfColours = []uint32{
	0x14141C,
	0xFFFFFF, 0xDCDCE6, 0xA8A8BC,
	0xF6CCA4, 0xE0A87C, 0xB07850,
	0xF4604C, 0xCC3428, 0x8C1C18,
	0x6474C0, 0x3C4888, 0x242C58,
	0xF4F4F4, 0xC4C4CC, 0x8C8C9C,
	0xC4C8D0, 0xF0F0F8,
}

// VGAWear is a part's light, middle and dark in the DAC.
var VGAWear = [GRegions][3]uint8{
	GEdge: {GolfBase, GolfBase, GolfBase}, GCap: {GolfBase + 1, GolfBase + 2, GolfBase + 3},
	GSkin: {GolfBase + 4, GolfBase + 5, GolfBase + 6}, GShirt: {GolfBase + 7, GolfBase + 8, GolfBase + 9},
	GTrouser: {GolfBase + 10, GolfBase + 11, GolfBase + 12}, GShoe: {GolfBase + 13, GolfBase + 14, GolfBase + 15},
	GShaft: {GolfBase + 16, GolfBase + 16, GolfBase + 16}, GClubHead: {GolfBase + 17, GolfBase + 17, GolfBase + 17},
}

// a pixel's width where a row's height is 1
const pixelW = 53.0 / 64

type figure struct {
	reg [GolferH][GolferW]uint8
}

func (f *figure) set(x, y int, r uint8) {
	if x >= 0 && x < GolferW && y >= 0 && y < GolferH {
		f.reg[y][x] = r
	}
}

// each pixel whose middle test says is in the shape
func (f *figure) fill(r uint8, in func(x, y float64) bool) {
	for y := 0; y < GolferH; y++ {
		for x := 0; x < GolferW; x++ {
			if in(float64(x)+0.5, float64(y)+0.5) {
				f.reg[y][x] = r
			}
		}
	}
}

// how far (in rows) x, y is from the line a to b
func away(x, y, ax, ay, bx, by float64) (d, along float64) {
	dx, dy := (bx-ax)*pixelW, by-ay
	px, py := (x-ax)*pixelW, y-ay
	t := 0.0
	if l := dx*dx + dy*dy; l > 0 {
		t = math.Max(0, math.Min(1, (px*dx+py*dy)/l))
	}
	return math.Hypot(px-t*dx, py-t*dy), t
}

// a limb: everything within r rows of the line a to b
func (f *figure) limb(ax, ay, bx, by, r float64, reg uint8) {
	f.fill(reg, func(x, y float64) bool { d, _ := away(x, y, ax, ay, bx, by); return d <= r })
}

func (f *figure) oval(cx, cy, rx, ry float64, reg uint8) {
	f.fill(reg, func(x, y float64) bool {
		u, v := (x-cx)/rx, (y-cy)/ry
		return u*u+v*v <= 1
	})
}

// the dark around what is drawn: every clear pixel beside a part
func (f *figure) edge() {
	var add [][2]int
	for y := 0; y < GolferH; y++ {
		for x := 0; x < GolferW; x++ {
			if f.reg[y][x] != GClear {
				continue
			}
			for _, d := range [][2]int{{1, 0}, {-1, 0}, {0, 1}, {0, -1}} {
				u, v := x+d[0], y+d[1]
				if u >= 0 && u < GolferW && v >= 0 && v < GolferH && f.reg[v][u] > GEdge {
					add = append(add, [2]int{x, y})
					break
				}
			}
		}
	}
	for _, p := range add {
		f.reg[p[1]][p[0]] = GEdge
	}
}

// where the arms hang from, and each pose's hands and the club's head
var (
	shoulder = [2]float64{21.5, 15.5}
	poses    = [Poses][2][2]float64{
		{{27, 27}, {32.6, 44.4}},   // address: the club behind the ball
		{{20, 22.5}, {8.5, 13}},    // half way back
		{{16.5, 8.5}, {31, 1.2}},   // the top of the swing
		{{28.5, 26}, {38.4, 36.5}}, // through the ball
		{{17, 7}, {6.5, 16.5}},     // the finish
	}
)

func body() *figure {
	f := &figure{}
	f.limb(14.5, 44.7, 21.6, 44.7, 1.15, GShoe)   // the shoe, its toe to the right
	f.limb(16.2, 42.6, 19.2, 35.2, 2.0, GTrouser) // the shin, the knee bent forward
	f.limb(19.2, 35.2, 14.4, 28, 2.7, GTrouser)   // the thigh
	f.oval(13.8, 27.2, 4.6, 3.2, GTrouser)        // the seat
	f.limb(14.8, 25.2, 21.4, 14.6, 3.7, GShirt)   // the back, bent to the ball
	f.limb(22.4, 12.6, 23.6, 10.4, 1.3, GSkin)    // the neck
	f.oval(25, 7, 4.5, 4.2, GSkin)                // the head
	f.fill(GCap, func(x, y float64) bool {        // the cap: the top of it
		u, v := (x-25)/4.5, (y-7)/4.2
		return u*u+v*v <= 1 && y < 6.2-(x-25)*0.12
	})
	f.limb(27.5, 5.9, 32, 6.4, 0.75, GCap) // its peak
	return f
}

var golfers [Poses]*[GolferH][GolferW]uint8

// Golfer is pose p: each pixel's part (GClear: none of him).
func Golfer(p int) *[GolferH][GolferW]uint8 {
	if golfers[p] != nil {
		return golfers[p]
	}
	f := body()
	hands, head := poses[p][0], poses[p][1]
	// the arm, dark around it where it crosses him: a sleeve to the elbow
	f.limb(shoulder[0], shoulder[1], hands[0], hands[1], 2.35, GEdge)
	f.fill(GShirt, func(x, y float64) bool {
		d, t := away(x, y, shoulder[0], shoulder[1], hands[0], hands[1])
		return d <= 1.6 && t < 0.55
	})
	f.fill(GSkin, func(x, y float64) bool {
		d, t := away(x, y, shoulder[0], shoulder[1], hands[0], hands[1])
		return d <= 1.45 && t >= 0.55
	})
	f.oval(hands[0], hands[1], 1.9, 1.7, GSkin)
	f.edge()
	// the club: a shaft a pixel wide, dark along one side of it
	n := int(math.Max(math.Abs(head[0]-hands[0]), math.Abs(head[1]-hands[1]))) * 2
	steep := math.Abs(head[1]-hands[1]) > math.Abs(head[0]-hands[0])
	for i := 0; i <= n; i++ {
		t := float64(i) / float64(n)
		x, y := int(hands[0]+(head[0]-hands[0])*t), int(hands[1]+(head[1]-hands[1])*t)
		if x < 0 || x >= GolferW || y < 0 || y >= GolferH || f.reg[y][x] > GEdge && f.reg[y][x] != GShaft {
			continue
		}
		f.set(x, y, GShaft)
		u, v := x-1, y
		if !steep {
			u, v = x, y+1
		}
		if u >= 0 && v < GolferH && f.reg[v][u] == GClear {
			f.set(u, v, GEdge)
		}
	}
	hx, hy := int(head[0]), int(head[1])
	for _, d := range [][2]int{{0, 0}, {1, 0}, {0, 1}, {1, 1}, {2, 1}} {
		f.set(hx+d[0], hy+d[1]-1, GClubHead)
	}
	for _, d := range [][2]int{{-1, 0}, {-1, -1}, {0, -2}, {1, -2}, {2, -1}, {3, 0}, {0, 1}, {1, 1}, {2, 1}} {
		if x, y := hx+d[0], hy+d[1]; x >= 0 && x < GolferW && y >= 0 && y < GolferH && f.reg[y][x] == GClear {
			f.set(x, y, GEdge)
		}
	}
	golfers[p] = &f.reg
	return golfers[p]
}

// tone is the light on the part at x of a row: light at its left, dark
// at its right (0, 1, 2).
func tone(row *[GolferW]uint8, x int) int {
	a, b := x, x
	for a > 0 && row[a-1] == row[x] {
		a--
	}
	for b < GolferW-1 && row[b+1] == row[x] {
		b++
	}
	n := b - a + 1
	if n < 3 {
		return 1
	}
	switch p := float64(x-a) + 0.5; {
	case p < 0.3*float64(n):
		return 0
	case p > 0.68*float64(n):
		return 2
	}
	return 1
}

// GolferPix is pose p on this screen: each pixel's value, and whether it is
// one of his (a clear pixel shows the picture).
func (m Mode) GolferPix(p int) (val [GolferH][GolferW]uint8, on [GolferH][GolferW]bool) {
	reg := Golfer(p)
	for y := 0; y < GolferH; y++ {
		for x := 0; x < GolferW; x++ {
			r := reg[y][x]
			if r == GClear {
				continue
			}
			on[y][x] = true
			switch m.Ver {
			case CGA:
				val[y][x] = m.Set.Wear[r][(x+y)&1]
			case JR:
				val[y][x] = JRWear[r][(x+y)&1]
			default:
				val[y][x] = VGAWear[r][tone(&reg[y], x)]
			}
		}
	}
	return val, on
}

// Golfer draws pose p on the screen, the ball at bx, by of the picture.
func (s *Screen) Golfer(p, bx, by int) {
	val, on := s.GolferPix(p)
	for y := 0; y < GolferH; y++ {
		for x := 0; x < GolferW; x++ {
			if on[y][x] {
				s.Dot(bx-GolferDX+x, by-GolferDY+y, val[y][x])
			}
		}
	}
}

// The ball is BallW(size) pixels by size rows, its foot on its row, with
// the dark all round it but at its corners: a ball of CGA's yellow on the
// green's yellow and green is seen by that ring. Its shadow is a row of
// the dark.
func BallW(size int) int { return size + 1 }

// Ball draws the ball at rest.
func (s *Screen) Ball(x, y, size int) {
	t := s.Things()
	w := BallW(size)
	s.box(x, y-size, w, size+2, t.Edge)
	s.box(x-1, y+1-size, w+2, size, t.Edge)
	s.box(x, y+1-size, w, size, t.Ball)
}

// The pin: a pole PoleW wide, the dark at its right; the flag a block
// beside its top, a third of its height (from two rows to FlagMax), half as
// wide again as it is high.
const (
	PoleW   = 1
	FlagMax = 9
)

// FlagSize is the flag of a pin h rows tall.
func FlagSize(h int) (w, rows int) {
	rows = min(max(2, h/3), FlagMax)
	return rows * 3 / 2, rows
}

// Pin draws the pin, its foot at x, y, h rows tall.
func (s *Screen) Pin(x, y, h int) {
	if h <= 0 {
		return
	}
	t := s.Things()
	s.box(x+PoleW, y+1-h, 1, h, t.Edge)
	s.box(x, y+1-h, PoleW, h, t.Pole)
	fw, fh := FlagSize(h)
	s.box(x+PoleW, y+1-h, fw, fh, t.Flag)
}

// Aim draws the aim mark: five rows above its row, three pixels wide.
func (s *Screen) Aim(x, row int) {
	t := s.Things()
	s.box(x-2, row-5, 5, 5, t.Edge)
	s.box(x-1, row-5, 3, 5, t.Aim)
}

// The golfer as the client keeps him: small, and the same form on all
// three screens. A pixel is a code: 0 clear, else an index into the
// screen's table of pixel values (Codes), which has two for each code, for
// the even and the odd of x + y. On CGA and in the sixteen a code is a
// part of him (a part's colour may be two, checked); on VGA a part and its
// tone. A pose is GolferH rows; a row is the x of its first pixel, a count
// of runs, and that many runs: code << 3 | length - 1 (1 to 8 pixels).
// What is right of the last run is clear.

// Codes is this screen's table: for each code its two pixel values.
func (m Mode) Codes() [][2]uint8 {
	if m.Ver == VGA {
		t := make([][2]uint8, 1+(GRegions-1)*3)
		for r := GEdge; r < GRegions; r++ {
			for k := 0; k < 3; k++ {
				v := VGAWear[r][k]
				t[1+(r-1)*3+k] = [2]uint8{v, v}
			}
		}
		return t
	}
	w := &JRWear
	if m.Ver == CGA {
		w = &m.Set.Wear
	}
	t := make([][2]uint8, GRegions)
	for r := GEdge; r < GRegions; r++ {
		t[r] = w[r]
	}
	return t
}

// code is the code of pose p's pixel at x, y on this screen.
func (m Mode) code(reg *[GolferH][GolferW]uint8, x, y int) uint8 {
	r := reg[y][x]
	if r == GClear || m.Ver != VGA {
		return r
	}
	return uint8(1 + (int(r)-1)*3 + tone(&reg[y], x))
}

// GolferRuns is pose p in that form.
func (m Mode) GolferRuns(p int) []byte {
	reg := Golfer(p)
	var out []byte
	for y := 0; y < GolferH; y++ {
		first, last := -1, -1
		for x := 0; x < GolferW; x++ {
			if reg[y][x] != GClear {
				if first < 0 {
					first = x
				}
				last = x
			}
		}
		if first < 0 {
			out = append(out, 0, 0)
			continue
		}
		var runs []byte
		for x := first; x <= last; {
			c, n := m.code(reg, x, y), 1
			for x+n <= last && n < 8 && m.code(reg, x+n, y) == c {
				n++
			}
			runs = append(runs, c<<3|uint8(n-1))
			x += n
		}
		out = append(out, uint8(first), uint8(len(runs)))
		out = append(out, runs...)
	}
	return out
}

// GolferFromRuns draws a pose from that form, as the client does: each
// pixel's value, and whether it is one of his.
func (m Mode) GolferFromRuns(b []byte) (val [GolferH][GolferW]uint8, on [GolferH][GolferW]bool) {
	codes := m.Codes()
	for y := 0; y < GolferH; y++ {
		x, n := int(b[0]), int(b[1])
		b = b[2:]
		for ; n > 0; n-- {
			c, l := b[0]>>3, int(b[0]&7)+1
			b = b[1:]
			for ; l > 0; l-- {
				if c != 0 {
					val[y][x], on[y][x] = codes[c][(x+y)&1], true
				}
				x++
			}
		}
	}
	return val, on
}
