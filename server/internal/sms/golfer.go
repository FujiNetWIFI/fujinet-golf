package sms

import "math"

// The golfer, seen from behind the ball and down the line of the shot: he
// stands left of the ball and faces it. Three sprites wide and five high.
// He is lit from the left: each part has a shade on its other side.
// Original art, from a few shapes.
const (
	GolferW     = 24
	GolferH     = 40
	GolferDX    = 23 // the ball's x, from his left
	GolferDY    = 37 // the ball's row, from his top
	GolferPoses = 5  // address, half way back, the top, through the ball, the finish
)

// His parts.
const (
	clear = iota
	edge
	capp
	skin
	shirt
	trouser
	shoe
	club
)

const pixelW = 73.0 / 64

type figure [GolferH][GolferW]uint8

func away(col, row, fromX, fromY, toX, toY float64) (dist, along float64) {
	runX, runY := (toX-fromX)*pixelW, toY-fromY
	dotX, dotY := (col-fromX)*pixelW, row-fromY
	if long := runX*runX + runY*runY; long > 0 {
		along = math.Max(0, math.Min(1, (dotX*runX+dotY*runY)/long))
	}
	return math.Hypot(dotX-along*runX, dotY-along*runY), along
}

func (fig *figure) fill(part uint8, in func(col, row float64) bool) {
	for row := range fig {
		for col := range fig[row] {
			if in(float64(col)+0.5, float64(row)+0.5) {
				fig[row][col] = part
			}
		}
	}
}

func (fig *figure) limb(fromX, fromY, toX, toY, thick float64, part uint8) {
	fig.fill(part, func(col, row float64) bool {
		dist, _ := away(col, row, fromX, fromY, toX, toY)
		return dist <= thick
	})
}

func (fig *figure) oval(cx, cy, rx, ry float64, part uint8) {
	fig.fill(part, func(col, row float64) bool {
		across, down := (col-cx)/rx, (row-cy)/ry
		return across*across+down*down <= 1
	})
}

// where the arms hang from, and each pose's hands and the club's head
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

// Golfer is one pose: each pixel's part.
func Golfer(pose int) *figure {
	fig := &figure{}
	fig.limb(7.4, 37, 12, 37, 1.05, shoe)
	fig.limb(8.8, 35, 10.8, 29.4, 1.75, trouser)
	fig.limb(10.8, 29.4, 7.8, 24.6, 2.1, trouser)
	fig.limb(8.2, 21.8, 11.6, 12.4, 3.1, shirt)
	fig.limb(12.2, 10.4, 12.8, 8.8, 1.2, skin)
	fig.oval(13.8, 5.6, 2.9, 3.4, skin)
	fig.fill(capp, func(col, row float64) bool {
		across, down := (col-13.8)/2.9, (row-5.6)/3.4
		return across*across+down*down <= 1 && row < 5
	})
	fig.limb(15, 4.6, 18, 4.8, 0.6, capp)
	hands, head := swings[pose][0], swings[pose][1]
	arm := func(col, row float64) (float64, float64) {
		return away(col, row, shoulder[0], shoulder[1], hands[0], hands[1])
	}
	fig.fill(edge, func(col, row float64) bool { dist, _ := arm(col, row); return dist <= 2.1 })
	fig.fill(shirt, func(col, row float64) bool { dist, far := arm(col, row); return dist <= 1.3 && far < 0.5 })
	fig.fill(skin, func(col, row float64) bool { dist, far := arm(col, row); return dist <= 1.2 && far >= 0.5 })
	fig.oval(hands[0], hands[1], 1.4, 1.6, skin)
	// dark all round him
	was := *fig
	for row := range fig {
		for col := range fig[row] {
			if was[row][col] != clear {
				continue
			}
			for _, step := range [][2]int{{1, 0}, {-1, 0}, {0, 1}, {0, -1}} {
				over, down := col+step[0], row+step[1]
				if over >= 0 && over < GolferW && down >= 0 && down < GolferH && was[down][over] > edge {
					fig[row][col] = edge
				}
			}
		}
	}
	num := int(math.Max(math.Abs(head[0]-hands[0]), math.Abs(head[1]-hands[1]))) * 3
	for idx := 0; idx <= num; idx++ {
		far := float64(idx) / float64(num)
		col, row := int(hands[0]+(head[0]-hands[0])*far), int(hands[1]+(head[1]-hands[1])*far)
		if fig[row][col] <= edge {
			fig[row][col] = club
		}
	}
	for _, step := range [][2]int{{0, 0}, {1, 0}, {0, -1}} {
		if col, row := int(head[0])+step[0], int(head[1])+step[1]; col < GolferW && row >= 0 && row < GolferH {
			fig[row][col] = club
		}
	}
	return fig
}

// lit is each part's colour, and the one on its side away from the light.
var lit = [...][2]uint8{
	edge: {Black, Black}, capp: {White, Grey}, skin: {Skin, SkinDim}, shirt: {Shirt, ShirtDim},
	trouser: {Navy, NavyDim}, shoe: {White, Grey}, club: {White, White},
}

// Pose is the golfer's pixels in Front's colours.
func Pose(pose int) (art [GolferH][GolferW]uint8) {
	fig := Golfer(pose)
	for row := range fig {
		for col, part := range fig[row] {
			if part == clear {
				continue
			}
			shade := 0
			for step := 1; step <= 2; step++ { // two pixels from the part's right edge
				if col+step < GolferW && (fig[row][col+step] == clear || fig[row][col+step] == edge) {
					shade = 1
				}
			}
			art[row][col] = lit[part][shade]
		}
	}
	return
}

// A Part is one sprite of the golfer, from his left and his top.
type Part struct {
	DX, DY int
	Art    [Tile][Tile]uint8
}

// Parts is a pose's sprites.
func Parts(pose int) (parts []Part) {
	all := Pose(pose)
	for top := 0; top < GolferH; top += Tile {
		for left := 0; left < GolferW; left += Tile {
			part, any := Part{DX: left, DY: top}, false
			for line := range part.Art {
				copy(part.Art[line][:], all[top+line][left:left+Tile])
				for _, ink := range part.Art[line] {
					any = any || ink != Clear
				}
			}
			if any {
				parts = append(parts, part)
			}
		}
	}
	return
}

// Golfer puts him by the ball.
func (scr *Screen) Golfer(pose, ballX, ballY int) {
	for _, part := range Parts(pose) {
		scr.add(ballX-GolferDX+part.DX, ballY-GolferDY+part.DY, part.Art)
	}
}
