package pmd85

import "math"

// The golfer, seen from behind the ball: he stands left of it and faces it.
// His head, his shirt and his shoes are lit, the rest of him is black, and so
// is the line round him. Original art, from a few shapes
// (the NES client's, a quarter larger).
const (
	GolferW     = 30
	GolferH     = 50
	GolferDX    = 29 // the ball's x, from his left
	GolferDY    = 46 // the ball's row, from his top
	GolferPoses = 5  // address, half way back, the top, through the ball, the finish
)

// His parts.
const (
	clear = iota
	edge
	light
)

type figure [GolferH][GolferW]uint8

func (fig *figure) fill(part uint8, in func(col, row float64) bool) {
	for row := range fig {
		for col := range fig[row] {
			if in((float64(col)+0.5)/1.25, (float64(row)+0.5)/1.25) {
				fig[row][col] = part
			}
		}
	}
}

// away is how far a place is from the line a-b, and how far along it.
func away(col, row float64, from, to [2]float64) (dist, along float64) {
	const aspect = Par / 64.0
	dx, dy := (to[0]-from[0])*aspect, to[1]-from[1]
	px, py := (col-from[0])*aspect, row-from[1]
	if long := dx*dx + dy*dy; long > 0 {
		along = math.Max(0, math.Min(1, (px*dx+py*dy)/long))
	}
	return math.Hypot(px-along*dx, py-along*dy), along
}

func (fig *figure) limb(ax, ay, bx, by, thick float64, part uint8) {
	fig.fill(part, func(col, row float64) bool {
		dist, _ := away(col, row, [2]float64{ax, ay}, [2]float64{bx, by})
		return dist <= thick
	})
}

// Each pose's hands and the club's head, and where the arms hang from.
var (
	shoulder = [2]float64{11.8, 12.6}
	swings   = [GolferPoses][2][2]float64{
		{{15.2, 22}, {20.5, 36.6}},
		{{10.5, 19.5}, {3.2, 10.5}},
		{{8.6, 9.6}, {18.6, 1.2}},
		{{16.4, 21}, {22.6, 29}},
		{{9, 9}, {2.2, 14.6}},
	}
)

func pose(num int) *figure {
	fig := &figure{}
	fig.limb(7.4, 37, 12, 37, 1.05, light)
	fig.limb(8.8, 35, 10.8, 29.4, 1.75, edge)
	fig.limb(10.8, 29.4, 7.8, 24.6, 2.1, edge)
	fig.limb(8.2, 21.8, 11.6, 12.4, 3.1, light)
	fig.limb(12.2, 10.4, 12.8, 8.8, 1.2, light)
	fig.fill(light, func(col, row float64) bool {
		across, down := (col-13.8)/2.9, (row-5.6)/3.4
		return across*across+down*down <= 1
	})
	fig.limb(11.4, 4.9, 18, 4.9, 0.5, edge) // the cap's band and peak
	hands, head := swings[num][0], swings[num][1]
	fig.fill(edge, func(col, row float64) bool { dist, _ := away(col, row, shoulder, hands); return dist <= 2.1 })
	fig.fill(light, func(col, row float64) bool { dist, _ := away(col, row, shoulder, hands); return dist <= 1.3 })
	was := *fig
	for row := range fig {
		for col := range fig[row] {
			for _, step := range [][2]int{{1, 0}, {-1, 0}, {0, 1}, {0, -1}} {
				over, down := col+step[0], row+step[1]
				if was[row][col] == clear && over >= 0 && over < GolferW && down >= 0 && down < GolferH && was[down][over] > edge {
					fig[row][col] = edge
				}
			}
		}
	}
	for idx := 0; idx <= 100; idx++ {
		far := float64(idx) / 100
		col, row := int(1.25*(hands[0]+(head[0]-hands[0])*far)), int(1.25*(hands[1]+(head[1]-hands[1])*far))
		if fig[row][col] <= edge {
			fig[row][col] = edge
		}
		if idx == 100 {
			for _, step := range [][2]int{{1, 0}, {0, -1}, {1, -1}} {
				if over, down := col+step[0], row+step[1]; over < GolferW && down >= 0 {
					fig[down][over] = edge
				}
			}
		}
	}
	return fig
}

// GolferArt is a pose, lit and black: everybody's is the same, in whatever
// hues his cells have.
func GolferArt(num int) (art Art) {
	for _, parts := range pose(num) {
		row := make([]byte, GolferW)
		for col, part := range parts {
			row[col] = [...]byte{clear: '.', edge: 'o', light: '#'}[part]
		}
		art = append(art, string(row))
	}
	return
}

func (scr *Screen) golfer(num, ballX, ballY int) {
	scr.Stamp(ballX-GolferDX, ballY-GolferDY, GolferArt(num), Keep, false)
}
