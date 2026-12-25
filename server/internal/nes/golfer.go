package nes

import "math"

// The golfer, seen from behind the ball and down the line of the shot: he
// stands left of the ball and faces it. Three sprites wide and five high.
// His head and his legs are in one palette (white, navy, skin), his shirt
// and arms in another (his seat's colour, navy, skin): the shirt lies in
// the second and third rows of sprites and nowhere else. Original art, from
// a few shapes.
const (
	GolferW     = 24
	GolferH     = 40
	GolferDX    = 23 // the ball's x, from his left
	GolferDY    = 37 // the ball's row, from his top
	GolferPoses = 5  // address, half way back, the top, through the ball, the finish
	shirtTop    = 1  // the sprites' rows that are his shirt's
	shirtEnd    = 3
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

func away(col, row, ax, ay, bx, by float64) (dist, along float64) {
	dx, dy := (bx-ax)*pixelW, by-ay
	px, py := (col-ax)*pixelW, row-ay
	if long := dx*dx + dy*dy; long > 0 {
		along = math.Max(0, math.Min(1, (px*dx+py*dy)/long))
	}
	return math.Hypot(px-along*dx, py-along*dy), along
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

func (fig *figure) limb(ax, ay, bx, by, thick float64, part uint8) {
	fig.fill(part, func(col, row float64) bool {
		dist, _ := away(col, row, ax, ay, bx, by)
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

// A Part is one sprite of the golfer, from his left and his top.
type Part struct {
	DX, DY, Pal int
	Art         [Tile][Tile]uint8
}

// Parts is a pose's sprites: the inks of each part of him in the palette
// its row has.
func Parts(pose int) (parts []Part) {
	fig := Golfer(pose)
	for down := 0; down < GolferH/Tile; down++ {
		pal := Golf1
		inks := [...]uint8{edge: 2, capp: 1, skin: 3, shirt: 2, trouser: 2, shoe: 1, club: 1}
		if down >= shirtTop && down < shirtEnd {
			pal = Golf2
			inks = [...]uint8{edge: 2, capp: 3, skin: 3, shirt: 1, trouser: 2, shoe: 2, club: 3}
		}
		for across := 0; across < GolferW/Tile; across++ {
			part := Part{DX: across * Tile, DY: down * Tile, Pal: pal}
			any := false
			for idx := 0; idx < Tile*Tile; idx++ {
				what := fig[down*Tile+idx/Tile][across*Tile+idx%Tile]
				part.Art[idx/Tile][idx%Tile] = inks[what]
				any = any || what != clear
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
		scr.add(ballX-GolferDX+part.DX, ballY-GolferDY+part.DY, part.Pal, part.Art)
	}
}
