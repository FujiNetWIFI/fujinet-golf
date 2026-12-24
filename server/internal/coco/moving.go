package coco

import (
	"math"
	"strings"
)

// What moves over the picture, and the swing gauge: their shapes in inks,
// and each ink's colour on the two machines. The clients' tables are
// written from these (cmd/cocogen) and refview's whole screens drawn with
// them, so the two agree.

// An ink: what a pixel of a moving thing is.
const (
	InkNone  = iota // the picture shows through
	InkHat          // the golfer
	InkSkin         //
	InkShirt        //
	InkLegs         //
	InkClub         //
	InkRail         // the gauge: its frame, its lines and ticks
	InkEmpty        // ...its inside
	InkOver         // ...past 100%
	InkSwing        // ...the power taken
	InkUnder        // ...under the line
	InkBall         //
	InkEdge         // the ball's rim
	InkPole         //
	InkFlag         //
	InkTrim         // the flag's top row
	InkAim          // the aim mark
	InkAimEdge      // ...its rim (InkNone: it has none)
	InkShadow       // the ball's shadow
	NInks
)

// InkNames are the inks' names in the clients' header.
var InkNames = [NInks]string{"NONE", "HAT", "SKIN", "SHIRT", "LEGS", "CLUB", "RAIL", "EMPTY", "OVER", "SWING", "UNDER",
	"BALL", "EDGE", "POLE", "FLAG", "TRIM", "AIM", "AIM_EDGE", "SHADOW"}

// NoInk is the colour of InkNone in the tables: no pixel has it.
const NoInk = 0xFF

// Inks2 is each ink on the CoCo 1/2: the mode has no black and no white,
// so the ball, the pin and the aim mark are red, rimmed with yellow.
var Inks2 = [NInks]uint8{
	InkNone: NoInk, InkHat: Red, InkSkin: Yellow, InkShirt: Red, InkLegs: Blue, InkClub: Yellow,
	InkRail: Yellow, InkEmpty: Blue, InkOver: Red, InkSwing: Green, InkUnder: Yellow,
	InkBall: Red, InkEdge: Yellow, InkPole: Red, InkFlag: Red, InkTrim: Yellow,
	InkAim: Red, InkAimEdge: Yellow, InkShadow: Blue,
}

// Inks3 is each ink on the CoCo 3, as a palette slot.
var Inks3 = [NInks]uint8{
	InkNone: NoInk, InkHat: P3White, InkSkin: P3Skin, InkShirt: P3Red, InkLegs: P3Navy, InkClub: P3Grey,
	InkRail: P3White, InkEmpty: P3Black, InkOver: P3Red, InkSwing: P3Fairway, InkUnder: P3Water,
	InkBall: P3White, InkEdge: P3Black, InkPole: P3White, InkFlag: P3Red, InkTrim: P3Red,
	InkAim: P3White, InkAimEdge: NoInk, InkShadow: P3Black,
}

// ---- the swing gauge ----

// The gauge's rows (src/platform-specific/view.h).
const (
	BarG    = 90  // rows from the line to 100%
	BarMax  = 99  // ...to the top
	BarLow  = 30  // rows under the line
	BarZero = 102 // the line's row
)

// A row of the gauge is one of these kinds, in one of three zones.
const (
	GaugeEmpty  = iota // the two rails
	GaugeFill          // the rails, the zone's colour between
	GaugeTick          // the rails and a dash: a tenth of the power
	GaugeLine          // the rail's colour across: the line, 50%, 100%, the falling mark
	GaugeHatchA        // the zones over and under: their colour, hatched
	GaugeHatchB
	GaugeKinds
)

const (
	ZoneOver  = iota // past 100%
	ZoneSwing        //
	ZoneUnder        // under the line, where the mark is caught late
	GaugeZones
)

// GaugeW is the gauge's width in units: a unit is one of the Atari's
// pixels (the CoCo 3's are two to it, the CoCo 1/2's one).
const GaugeW = 8

// GaugeRow is a row of the gauge: the ink of each of its units.
func GaugeRow(zone, kind int) [GaugeW]uint8 {
	ink := [GaugeZones]uint8{InkOver, InkSwing, InkUnder}[zone]
	var r [GaugeW]uint8
	for x := range r {
		in := x > 0 && x < GaugeW-1
		v := uint8(InkEmpty)
		switch {
		case !in || kind == GaugeLine:
			v = InkRail
		case kind == GaugeFill:
			v = ink
		case kind == GaugeTick && x >= 2 && x < GaugeW-2:
			v = InkRail
		case kind == GaugeHatchA && x&1 == 1, kind == GaugeHatchB && x&1 == 0:
			v = ink
		}
		r[x] = v
	}
	return r
}

var gaugeTicks = map[int]bool{28: true, 40: true, 49: true, 57: true, 64: true, 70: true, 75: true, 80: true, 85: true}

// GaugeAt is the zone and kind of the gauge's row h rows above the line
// when it is filled `level` rows (src/coco/view.c's bar_row and bar_full).
func GaugeAt(h, level int) (zone, kind int) {
	zone = ZoneSwing
	switch {
	case h < 0:
		zone = ZoneUnder
	case h > BarG:
		zone = ZoneOver
	}
	switch {
	case h == 0 || h == BarG || h == BarG+1 || h == 64 || h == 63:
		kind = GaugeLine
	case h < 0 || h > BarG:
		kind = GaugeHatchB
		if h&1 != 0 {
			kind = GaugeHatchA
		}
	case gaugeTicks[h]:
		kind = GaugeTick
	}
	if h > 0 && h <= level { // filled: solid, a tick or a line in it a gap
		if kind == GaugeEmpty || kind >= GaugeHatchA {
			kind = GaugeFill
		} else {
			kind = GaugeEmpty
		}
	}
	return zone, kind
}

// ---- the golfer ----

// GolferW and GolferH are the golfer's art (gfx/golfer.txt): the Atari's
// pixels.
const (
	GolferW = 16
	GolferH = 40
)

// A pose: where the hands are and where the club's head is; the arms run
// from the shoulder (tools/atari/mkgolfer.py has the same five).
var golferPoses = [][2][2]int{
	{{11, 17}, {14, 26}}, // 0 address: the club behind the ball
	{{9, 13}, {2, 9}},    // 1 half way back
	{{8, 5}, {14, 1}},    // 2 the top of the swing
	{{11, 17}, {15, 24}}, // 3 through the ball
	{{10, 3}, {3, 8}},    // 4 the finish
}

// GolferPoses is how many poses he has.
const GolferPoses = 5

// GolferBody is the body's rows out of gfx/golfer.txt's text.
func GolferBody(text string) []string {
	var rows []string
	for _, l := range strings.Split(text, "\n") {
		l = strings.TrimRight(l, "\r")
		if strings.TrimSpace(l) == "" || strings.HasPrefix(l, "# ") || strings.TrimSpace(l) == "#" {
			continue
		}
		rows = append(rows, l)
	}
	if len(rows) != GolferH {
		return nil
	}
	return rows
}

// Golfer is pose n of the golfer, an ink a pixel: the body by its height
// (a cap, a face, a shirt, trousers), the arms and the club over it.
func Golfer(body []string, n int) [GolferH][GolferW]uint8 {
	var g [GolferH][GolferW]uint8
	for y := 0; y < GolferH && y < len(body); y++ {
		for x := 0; x < GolferW && x < len(body[y]); x++ {
			if body[y][x] != '#' {
				continue
			}
			switch {
			case y < 4:
				g[y][x] = InkHat
			case y < 8:
				g[y][x] = InkSkin
			case y < 22:
				g[y][x] = InkShirt
			default:
				g[y][x] = InkLegs
			}
		}
	}
	line := func(a, b [2]int, thick int, v uint8) {
		n := max(abs(b[0]-a[0]), abs(b[1]-a[1]), 1)
		for i := 0; i <= n; i++ {
			x := int(math.RoundToEven(float64(a[0]) + float64(b[0]-a[0])*float64(i)/float64(n)))
			y := int(math.RoundToEven(float64(a[1]) + float64(b[1]-a[1])*float64(i)/float64(n)))
			for d := 0; d < thick; d++ {
				if x+d >= 0 && x+d < GolferW && y >= 0 && y < GolferH {
					g[y][x+d] = v
				}
			}
		}
	}
	p := golferPoses[n%GolferPoses]
	line([2]int{8, 10}, p[0], 2, InkSkin)
	line(p[0], p[1], 1, InkClub)
	if p[1][1] > 20 { // the club's head, on the ground
		for d := 0; d < 2; d++ {
			if p[1][0]+d < GolferW {
				g[p[1][1]][p[1][0]+d] = InkClub
			}
		}
	}
	return g
}

func abs(v int) int {
	if v < 0 {
		return -v
	}
	return v
}
