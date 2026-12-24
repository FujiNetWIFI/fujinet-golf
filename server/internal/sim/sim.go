// Package sim is the ball: one swing in, one flight out. The world is flat
// and measured in yards; time in seconds. Nothing here knows about screens.
//
// A flight is gravity, a drag that pulls the ball toward the air's speed
// (so wind is just moving air), a sideways push from a mistimed swing, then
// bounces and a roll that depend on the ground. Trees are solid trunks and
// crowns that knock a ball down by chance.
package sim

import (
	"math"
	"math/rand/v2"

	"fujigolf/internal/course"
)

const (
	G     = 10.73     // gravity, yards/s²
	Dt    = 1.0 / 120 // a step, seconds
	Drag  = 0.20      // the pull toward the air's speed, 1/s
	MaxT  = 40.0      // no shot lasts longer, seconds
	CupR  = 0.085     // the cup takes a ball this close, yards (a little kind)
	CupV  = 2.6       // ...rolling no faster than this over its middle, yards/s
	Curve = 0.075     // a full mistime's sideways pull, per yard/s of speed
	Push  = 3.0       // and its starting push, degrees
	MPH   = 0.4889    // one mile an hour in yards/s
)

// Club is one of the bag.
type Club struct {
	Name  string
	Carry float64 // yards through the air at full power: good lie, no wind
	Loft  float64 // the launch angle, degrees
}

// Clubs is the bag, longest first; the putter is last.
var Clubs = []Club{
	{"1W", 250, 14}, {"3W", 225, 16}, {"5W", 205, 18},
	{"3I", 190, 19}, {"4I", 180, 21}, {"5I", 170, 23}, {"6I", 160, 26},
	{"7I", 150, 29}, {"8I", 140, 33}, {"9I", 130, 37},
	{"PW", 115, 43}, {"SW", 90, 52},
	{"PT", 0, 0},
}

// Putter is the putter's index in Clubs; Wedge the sand wedge's.
var (
	Putter = len(Clubs) - 1
	Wedge  = len(Clubs) - 2
)

// Lie is what the ball sits on.
type Lie uint8

const (
	LieTee Lie = iota
	LieFairway
	LieRough
	LieSand
	LieGreen
)

var lieNames = [...]string{"tee", "fairway", "rough", "sand", "green"}

func (l Lie) String() string { return lieNames[l] }

// LieOf is the lie a ball has on k.
func LieOf(k course.Kind) Lie {
	switch k {
	case course.Fairway:
		return LieFairway
	case course.Sand:
		return LieSand
	case course.Green:
		return LieGreen
	}
	return LieRough
}

// Swing is what the player did.
type Swing struct {
	Club    int
	Heading float64 // where the swing is aimed, radians (0 is +Y, clockwise)
	Power   float64 // 0..1.2 of the club's full power; over 1 is an overswing
	Snap    float64 // -1..1: the timing mistake. Below 0 hooks left, above slices right
	PuttMax float64 // the putter's full-power roll on a flat green, yards
}

// Cond is the day: the wind and the luck.
type Cond struct {
	Wind course.Pt // the air's speed, yards/s (the way it blows toward)
	Seed uint64
}

// Events in a flight.
const (
	EvHit    = iota // the club meets the ball
	EvBounce        // on grass
	EvSand          // into sand
	EvSplash        // into water
	EvTree          // off a branch or a trunk
	EvRoll          // the ball stops bouncing
	EvCup           // into the hole
	EvOut           // out of bounds
	EvStop
)

// Sample is the ball at one step.
type Sample struct{ X, Y, Z float32 }

// Event is something that happened at sample I.
type Event struct {
	I    int
	Kind int
}

// Result is the whole shot.
type Result struct {
	Track  []Sample // one per Dt (nil for a trace)
	Events []Event
	End    course.Pt // where the ball lies (in the water or out of bounds: where it went)
	Kind   course.Kind
	Holed  bool
	Water  bool
	Out    bool
	Drop   course.Pt // for Water: where the next ball is dropped
	Carry  float64   // yards to the first landing
	Total  float64   // yards from start to End
	Time   float64
}

// ground constants by kind: bounce is the speed kept upward, keep the speed
// kept forward by a flat landing, roll the slowing of a rolling ball
// (yards/s²).
type turf struct{ bounce, keep, roll float64 }

var turfs = [...]turf{
	course.Rough:   {0.22, 0.42, 9.0},
	course.Fairway: {0.36, 0.62, 3.2},
	course.Green:   {0.30, 0.52, GreenRoll},
	course.Sand:    {0, 0.10, 16.0},
	course.Water:   {0, 0, 0},
	course.Out:     {0.22, 0.42, 9.0},
}

// GreenRoll is how fast a rolling ball slows on a green, yards/s².
const GreenRoll = 0.70

// SlopeGain scales a green's tilt into the pull on a rolling ball.
const SlopeGain = 0.35

// lieCarry is the share of a club's carry a lie gives, and its spread; turn
// is the spread of the direction, degrees. Woods suffer more in sand.
func lieEffect(l Lie, club int, r *rand.Rand) (carry, turn float64) {
	span := func(lo, hi float64) float64 { return lo + (hi-lo)*r.Float64() }
	switch l {
	case LieRough:
		return span(0.80, 0.94), span(-2, 2)
	case LieSand:
		switch {
		case club == Wedge:
			return span(0.84, 0.94), span(-2.5, 2.5)
		case club <= 2: // a wood out of sand
			return span(0.30, 0.55), span(-6, 6)
		}
		return span(0.55, 0.78), span(-4, 4)
	}
	return 1, 0
}

// speeds[club] is the launch speed for each carry, built once: speeds[c][i]
// carries Clubs[c].Carry*1.25*i/speedSteps yards.
const speedSteps = 50

var speeds [][]float64

func init() {
	speeds = make([][]float64, len(Clubs))
	for c, cl := range Clubs {
		if cl.Carry == 0 {
			continue
		}
		speeds[c] = make([]float64, speedSteps+1)
		for i := 1; i <= speedSteps; i++ {
			want := cl.Carry * 1.25 * float64(i) / speedSteps
			lo, hi := 0.0, 200.0
			for k := 0; k < 40; k++ {
				mid := (lo + hi) / 2
				if flat(mid, cl.Loft) < want {
					lo = mid
				} else {
					hi = mid
				}
			}
			speeds[c][i] = (lo + hi) / 2
		}
	}
}

// flat is the carry of a ball launched at v and loft degrees in still air.
func flat(v, loft float64) float64 {
	a := loft * math.Pi / 180
	vh, vz := v*math.Cos(a), v*math.Sin(a)
	x, z := 0.0, 0.0
	for {
		vh -= Drag * vh * Dt
		vz -= (G + Drag*vz) * Dt
		x += vh * Dt
		z += vz * Dt
		if z <= 0 {
			return x
		}
	}
}

// Speed is the launch speed that carries club's ball carry yards.
func Speed(club int, carry float64) float64 {
	t := speeds[club]
	u := carry / (Clubs[club].Carry * 1.25) * speedSteps
	if u <= 0 {
		return 0
	}
	if u >= speedSteps {
		return t[speedSteps]
	}
	i := int(u)
	return t[i] + (t[i+1]-t[i])*(u-float64(i))
}

// PuttSpeed is the speed that rolls a ball d yards on a flat green.
func PuttSpeed(d float64) float64 { return math.Sqrt(2 * GreenRoll * max(d, 0)) }

// Shot plays one swing from `from` on hole h.
func Shot(h *course.Hole, from course.Pt, lie Lie, sw Swing, c Cond) *Result {
	return play(h, from, lie, sw, c, true)
}

// Trace is Shot without the track: for the bots, which only want the end.
func Trace(h *course.Hole, from course.Pt, lie Lie, sw Swing, c Cond) *Result {
	return play(h, from, lie, sw, c, false)
}

type ball struct {
	x, y, z    float64
	vx, vy, vz float64
}

func play(h *course.Hole, from course.Pt, lie Lie, sw Swing, c Cond, keep bool) *Result {
	r := rand.New(rand.NewPCG(c.Seed, c.Seed^0x9E3779B97F4A7C15))
	res := &Result{}
	n := 0
	mark := func(k int) { res.Events = append(res.Events, Event{n, k}) }
	b := ball{x: from.X, y: from.Y}
	note := func() {
		if keep {
			res.Track = append(res.Track, Sample{float32(b.x), float32(b.y), float32(b.z)})
		}
		n++
	}
	note()
	mark(EvHit)

	power := math.Max(0, math.Min(sw.Power, 1.2))
	snap := math.Max(-1, math.Min(sw.Snap, 1))
	if power > 1 { // an overswing: the mistake counts for more
		snap = math.Max(-1, math.Min(snap*(1+2.5*(power-1)/0.2), 1))
	}
	down := h.Downhill().Mul(G * SlopeGain)
	flying := sw.Club != Putter
	landed := false
	side := 0.0

	if flying {
		share, turn := lieEffect(lie, sw.Club, r)
		cl := Clubs[sw.Club]
		v := Speed(sw.Club, cl.Carry*power*share)
		head := sw.Heading + (turn+snap*Push)*math.Pi/180
		a := cl.Loft * math.Pi / 180
		d := course.Dir(head)
		b.vx, b.vy, b.vz = d.X*v*math.Cos(a), d.Y*v*math.Cos(a), v*math.Sin(a)
		side = snap * Curve
	} else {
		share := 1.0
		if lie == LieSand {
			share = 0.5
		}
		v := PuttSpeed(sw.PuttMax*power) * share
		d := course.Dir(sw.Heading + snap*1.5*math.Pi/180)
		b.vx, b.vy = d.X*v, d.Y*v
		mark(EvRoll)
	}

	finish := func(k int) *Result {
		mark(k)
		res.End = course.Pt{X: b.x, Y: b.y}
		res.Kind = h.At(b.x, b.y)
		res.Time = float64(n) * Dt
		res.Total = from.Dist(res.End)
		if !landed {
			res.Carry = res.Total
		}
		return res
	}
	last := course.Pt{X: b.x, Y: b.y} // the last dry ground the ball was over
	water := func() *Result {
		res.Water = true
		res.Drop = dropPoint(h, last, course.Pt{X: b.x, Y: b.y}, from)
		return finish(EvSplash)
	}

	for step := 0; step < int(MaxT/Dt); step++ {
		if flying {
			// the air
			ax := -Drag * (b.vx - c.Wind.X)
			ay := -Drag * (b.vy - c.Wind.Y)
			if side != 0 { // a hook or a slice: a push across the ball's path
				ax += side * b.vy
				ay -= side * b.vx
			}
			b.vx += ax * Dt
			b.vy += ay * Dt
			b.vz -= (G + Drag*b.vz) * Dt
			b.x += b.vx * Dt
			b.y += b.vy * Dt
			b.z += b.vz * Dt
			if hitTree(h, &b, r) {
				mark(EvTree)
				side = 0
			}
			if b.z <= 0 && b.vz < 0 {
				b.z = 0
				k := h.At(b.x, b.y)
				if !landed {
					landed = true
					res.Carry = from.Dist(course.Pt{X: b.x, Y: b.y})
				}
				side = 0
				switch k {
				case course.Out:
					note()
					res.Out = true
					return finish(EvOut)
				case course.Water:
					note()
					return water()
				}
				t := turfs[k]
				vh := math.Hypot(b.vx, b.vy)
				// a steep landing keeps less of its forward speed
				steep := vh * vh / (vh*vh + b.vz*b.vz)
				f := t.keep * steep
				b.vx, b.vy = b.vx*f, b.vy*f
				b.vz = -b.vz * t.bounce
				if k == course.Sand {
					mark(EvSand)
					b.vz = 0
				}
				if b.vz < 1.2 {
					b.vz = 0
					flying = false
					mark(EvRoll)
				} else {
					mark(EvBounce)
				}
			}
			if step%6 == 0 { // (every few yards is enough for a drop)
				if k := h.At(b.x, b.y); k != course.Water && k != course.Out {
					last = course.Pt{X: b.x, Y: b.y}
				}
			}
			note()
			continue
		}

		// rolling
		k := h.At(b.x, b.y)
		switch k {
		case course.Out:
			res.Out = true
			return finish(EvOut)
		case course.Water:
			return water()
		}
		last = course.Pt{X: b.x, Y: b.y}
		v := math.Hypot(b.vx, b.vy)
		if k == course.Green {
			// the cup
			if d := math.Hypot(b.x-h.Pin.X, b.y-h.Pin.Y); d < CupR {
				if v < CupV*(1-(d/CupR)*(d/CupR)*0.6) {
					b.x, b.y = h.Pin.X, h.Pin.Y
					note()
					res.Holed = true
					return finish(EvCup)
				}
			}
			b.vx += down.X * Dt
			b.vy += down.Y * Dt
			v = math.Hypot(b.vx, b.vy)
		}
		slow := turfs[k].roll * Dt
		if v <= slow {
			note()
			return finish(EvStop)
		}
		b.vx -= b.vx / v * slow
		b.vy -= b.vy / v * slow
		// step no farther than a third of the cup at a time near it
		sub := 1
		if k == course.Green {
			if d := math.Hypot(b.x-h.Pin.X, b.y-h.Pin.Y); d < 1 && v*Dt > CupR/3 {
				sub = int(v*Dt/(CupR/3)) + 1
			}
		}
		for i := 0; i < sub; i++ {
			b.x += b.vx * Dt / float64(sub)
			b.y += b.vy * Dt / float64(sub)
			if sub > 1 && math.Hypot(b.x-h.Pin.X, b.y-h.Pin.Y) < CupR {
				break
			}
		}
		if hitTree(h, &b, r) {
			mark(EvTree)
		}
		note()
	}
	return finish(EvStop)
}

// hitTree turns the ball if a tree is in its way.
func hitTree(h *course.Hole, b *ball, r *rand.Rand) bool {
	for _, i := range h.TreesNear(b.x, b.y) {
		t := &h.Trees[i]
		dx, dy := b.x-t.X, b.y-t.Y
		d := math.Hypot(dx, dy)
		base, _ := t.Crown()
		if b.z < base && t.Kind != course.TreeBush {
			if d >= course.TrunkR {
				continue
			}
			// the trunk: back the way it came, slower
			if dx*b.vx+dy*b.vy < 0 {
				nx, ny := dx/math.Max(d, 1e-6), dy/math.Max(d, 1e-6)
				dot := b.vx*nx + b.vy*ny
				b.vx, b.vy = (b.vx-2*dot*nx)*0.35, (b.vy-2*dot*ny)*0.35
				b.x, b.y = t.X+nx*course.TrunkR, t.Y+ny*course.TrunkR
				return true
			}
			continue
		}
		if cr := t.RadiusAt(b.z); cr > 0 && d < cr {
			// in the crown: a branch every few yards, by chance
			v := math.Sqrt(b.vx*b.vx + b.vy*b.vy + b.vz*b.vz)
			if v < 3 {
				continue // dropping out of it
			}
			if r.Float64() < 1-math.Exp(-0.22*v*Dt) {
				turn := (r.Float64() - 0.5) * 2.2
				s, c := math.Sin(turn), math.Cos(turn)
				k := 0.12 + 0.2*r.Float64()
				b.vx, b.vy = (b.vx*c-b.vy*s)*k, (b.vx*s+b.vy*c)*k
				b.vz = math.Min(b.vz, 0) * 0.3
				return true
			}
		}
	}
	return false
}

// dropPoint is where a ball that went into the water at wet is dropped: two
// yards back from the last dry ground it crossed, toward where it was
// played from, and never in a hazard.
func dropPoint(h *course.Hole, dry, wet, from course.Pt) course.Pt {
	back := from.Sub(dry)
	if l := back.Len(); l > 1e-6 {
		back = back.Mul(1 / l)
	} else {
		return from
	}
	for d := 2.0; d < from.Dist(dry); d += 1 {
		p := dry.Add(back.Mul(d))
		switch h.At(p.X, p.Y) {
		case course.Water, course.Out, course.Sand:
			continue
		}
		return p
	}
	return from
}

// Settle is where the next stroke is played from after a shot, and the
// penalty strokes the shot cost: a ball in the water is dropped (one
// stroke), a ball out of bounds is played again from where it was (one
// stroke).
func Settle(h *course.Hole, from course.Pt, lie Lie, r *Result) (ball course.Pt, next Lie, penalty int) {
	switch {
	case r.Out:
		return from, lie, 1
	case r.Water:
		return r.Drop, LieOf(h.At(r.Drop.X, r.Drop.Y)), 1
	}
	return r.End, LieOf(r.Kind), 0
}
