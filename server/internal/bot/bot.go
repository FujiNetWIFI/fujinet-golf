// Package bot plays golf: it chooses a swing by trying swings on the
// simulation and weighing where each leaves the ball, then makes the
// mistakes its tier makes. The caddie is the same search with no mistakes:
// it gives people their club and their line.
package bot

import (
	"math"
	"math/rand/v2"

	"fujigolf/internal/course"
	"fujigolf/internal/sim"
)

// Tier is how good a bot is: the spread of its mistakes.
type Tier struct {
	Name     string
	Aim      float64 // degrees
	Power    float64 // share of the swing
	Snap     float64 // of the bar's timing
	PuttAim  float64 // degrees
	PuttPace float64 // share of the putt
}

// Tiers, worst first. The names are ours.
var Tiers = []Tier{
	{"DUFFER", 7.0, 0.13, 0.36, 4.5, 0.19},
	{"WEEKENDER", 5.0, 0.09, 0.24, 3.2, 0.14},
	{"CLUB HAND", 3.6, 0.06, 0.15, 2.3, 0.10},
	{"SCRATCH", 2.4, 0.04, 0.09, 1.6, 0.07},
	{"TOUR PRO", 1.6, 0.025, 0.05, 1.1, 0.05},
}

// PuttScales are the putting bar's full lengths, feet: the shortest that
// leaves room past the hole is used.
var PuttScales = []int{10, 20, 40, 80, 160}

// PuttScale is the bar's full length in feet for a putt of d yards.
func PuttScale(d float64) int {
	for _, s := range PuttScales {
		if float64(s) >= d*3*1.3 {
			return s
		}
	}
	return PuttScales[len(PuttScales)-1]
}

// putts is about how many putts a ball d yards from the hole takes.
func putts(d float64) float64 {
	return math.Min(1+0.42*math.Log(1+d/1.5), 2.7)
}

// Rest is about how many strokes it takes to hole out from p: the bots'
// idea of how good a place is.
func Rest(h *course.Hole, p course.Pt, k course.Kind) float64 {
	d := p.Dist(h.Pin)
	switch k {
	case course.Green:
		return putts(d)
	case course.Sand:
		return 2.7 + d/220
	case course.Fairway:
		return 2.2 + d/220
	}
	return 2.42 + d/220
}

// after is the worth of a shot's result: strokes still to play, counting
// the penalty it brought.
func after(h *course.Hole, from course.Pt, lie sim.Lie, r *sim.Result) float64 {
	switch {
	case r.Holed:
		return 0
	case r.Out:
		return 1 + Rest(h, from, kindOf(lie))
	case r.Water:
		return 1 + Rest(h, r.Drop, h.At(r.Drop.X, r.Drop.Y))
	}
	return Rest(h, r.End, r.Kind)
}

func kindOf(l sim.Lie) course.Kind {
	switch l {
	case sim.LieGreen:
		return course.Green
	case sim.LieSand:
		return course.Sand
	case sim.LieRough:
		return course.Rough
	}
	return course.Fairway
}

// direct is the plain shot at the pin from p: the club that reaches, swung
// as hard as the distance asks.
func direct(h *course.Hole, p course.Pt) sim.Swing {
	d := p.Dist(h.Pin)
	club := 0
	for c := range sim.Clubs[:sim.Putter] {
		if sim.Clubs[c].Carry >= d {
			club = c
		}
	}
	return sim.Swing{Club: club, Heading: p.Heading(h.Pin), Power: math.Min(1, d/sim.Clubs[club].Carry)}
}

// Plan is the swing a faultless golfer would make from ball: the one that
// leaves the fewest strokes, weighing each landing place by what the plain
// next shot from it would do (so a place behind trees or over water is
// worth what it is). tier widens the test to the bot's own spread, so a
// wild bot keeps away from trouble a steady one can skirt.
func Plan(h *course.Hole, ball course.Pt, lie sim.Lie, wind course.Pt, tier int) sim.Swing {
	if lie == sim.LieGreen {
		return planPutt(h, ball)
	}
	d := ball.Dist(h.Pin)
	toPin := ball.Heading(h.Pin)
	type cand struct {
		sw    sim.Swing
		first float64
		res   *sim.Result
	}
	var cands []cand
	try := func(c int, p float64) {
		for a := -24.0; a <= 24; a += 3 {
			sw := sim.Swing{Club: c, Heading: toPin + a*math.Pi/180, Power: p}
			r := sim.Trace(h, ball, lie, sw, sim.Cond{Wind: wind, Seed: 11})
			cands = append(cands, cand{sw, after(h, ball, lie, r), r})
		}
	}
	if d > sim.Clubs[0].Carry+15 {
		// out of reach: a long club, full or nearly
		for c := 0; c <= 4; c++ {
			try(c, 1)
			try(c, 0.88)
		}
	} else {
		// in reach: the three shortest clubs that get there, at the pin
		// and a little short and long of it
		n := 0
		for c := sim.Putter - 1; c >= 0 && n < 3; c-- {
			cl := sim.Clubs[c]
			if cl.Carry < d-30 {
				continue
			}
			n++
			for _, off := range [...]float64{6, -2, -10, -20, -32} {
				if p := (d + off) / cl.Carry; p >= 0.12 && p <= 1 {
					try(c, p)
				}
			}
		}
	}
	if len(cands) == 0 {
		return direct(h, ball)
	}
	// the best few by where they land, weighed again by the shot after
	// them and by the bot's own spread
	const keep = 24
	for i := 0; i < len(cands) && i < keep; i++ {
		for j := i + 1; j < len(cands); j++ {
			if cands[j].first < cands[i].first {
				cands[i], cands[j] = cands[j], cands[i]
			}
		}
	}
	if len(cands) > keep {
		cands = cands[:keep]
	}
	t := Tiers[tier]
	spread := [...][3]float64{{0, 0, 0}, {-1, 0, 0}, {1, 0, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}}
	best, bv := cands[0].sw, math.Inf(1)
	for _, c := range cands {
		sum := 0.0
		for i, s := range spread {
			sw := c.sw
			sw.Heading += s[0] * t.Aim * math.Pi / 180
			sw.Power *= 1 + s[1]*t.Power
			sw.Snap = s[2] * t.Snap
			r := c.res
			if i > 0 {
				r = sim.Trace(h, ball, lie, sw, sim.Cond{Wind: wind, Seed: 11 + uint64(i)})
			}
			v := after(h, ball, lie, r)
			if !r.Holed && !r.Out && !r.Water && r.Kind != course.Green {
				// what the plain next shot from there would leave
				nx := sim.Trace(h, r.End, sim.LieOf(r.Kind), direct(h, r.End), sim.Cond{Wind: wind, Seed: 23})
				v = math.Max(v, 1+after(h, r.End, sim.LieOf(r.Kind), nx)-0.25)
			}
			sum += v
		}
		if v := sum / float64(len(spread)); v < bv {
			best, bv = c.sw, v
		}
	}
	return best
}

// planPutt finds the line and the pace that hole the putt, or failing that
// leave it closest.
func planPutt(h *course.Hole, ball course.Pt) sim.Swing {
	d := ball.Dist(h.Pin)
	scale := float64(PuttScale(d)) / 3
	toPin := ball.Heading(h.Pin)
	best := sim.Swing{Club: sim.Putter, Heading: toPin, Power: math.Min(1, (d+0.4)/scale), PuttMax: scale}
	bv := math.Inf(1)
	for pace := 0.25; pace <= 1.5; pace += 0.25 { // yards past the hole
		p := (d + pace) / scale
		if p > 1.2 {
			break
		}
		for a := -14.0; a <= 14; a += 0.25 {
			sw := sim.Swing{Club: sim.Putter, Heading: toPin + a*math.Pi/180, Power: p, PuttMax: scale}
			r := sim.Trace(h, ball, sim.LieGreen, sw, sim.Cond{})
			v := r.End.Dist(h.Pin) + math.Abs(a)*0.002
			if r.Holed {
				v = -1 + math.Abs(pace-0.5)*0.1 + math.Abs(a)*0.002
			}
			if v < bv {
				best, bv = sw, v
			}
		}
	}
	return best
}

// Swing is plan as a bot of tier makes it: with its mistakes.
func Swing(plan sim.Swing, tier int, r *rand.Rand) sim.Swing {
	t := Tiers[tier]
	sw := plan
	if plan.Club == sim.Putter {
		sw.Heading += r.NormFloat64() * t.PuttAim * math.Pi / 180
		sw.Power *= 1 + r.NormFloat64()*t.PuttPace
	} else {
		sw.Heading += r.NormFloat64() * t.Aim * math.Pi / 180
		sw.Power *= 1 + r.NormFloat64()*t.Power
		sw.Snap = math.Max(-1, math.Min(1, r.NormFloat64()*t.Snap))
	}
	sw.Power = math.Max(0.05, math.Min(sw.Power, 1.2))
	return sw
}

// Caddie is the club and the line a person is offered from ball.
func Caddie(h *course.Hole, ball course.Pt, lie sim.Lie, wind course.Pt) (club int, heading float64) {
	sw := Plan(h, ball, lie, wind, len(Tiers)-2)
	return sw.Club, sw.Heading
}

// PlayHole plays hole h alone as a bot of tier and returns its strokes
// (penalties counted). It gives up at most strokes: ok is false then.
func PlayHole(h *course.Hole, tier int, wind course.Pt, r *rand.Rand, most int) (strokes int, ok bool) {
	ball, lie := h.Tee, sim.LieTee
	for strokes < most {
		sw := Swing(Plan(h, ball, lie, wind, tier), tier, r)
		res := sim.Trace(h, ball, lie, sw, sim.Cond{Wind: wind, Seed: r.Uint64()})
		strokes++
		if res.Holed {
			return strokes, true
		}
		var pen int
		ball, lie, pen = sim.Settle(h, ball, lie, res)
		strokes += pen
	}
	return strokes, false
}
