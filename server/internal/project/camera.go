package project

import (
	"math"

	"fujigolf/internal/course"
	"fujigolf/internal/proto"
)

// The camera's fixed numbers.
const (
	FovH     = 46.0 // the view's width, degrees
	EyeH     = 4.2  // the eye above the ground behind the ball, yards
	HorizonY = 0.34 // the horizon, as a share of the picture's height
	BallY    = 0.89 // the ball at rest
	CupY     = 0.30 // putting: the cup
	TurnStep = 0.25 // one turn of the view, as a share of its width
)

// Camera is a pinhole over a flat world. Map marks the view from above,
// which has no perspective: there Scale is pixels a yard down the picture
// and Turned says the hole lies on its side (tee at the left).
type Camera struct {
	Kind    int
	W, H    int
	X, Y, Z float64 // the eye
	Heading float64
	Pitch   float64 // downward
	FX, FY  float64 // focal lengths, pixels
	CX, CY  float64
	Ball    course.Pt // what it follows
	Horizon int       // the horizon's row; -1 above the picture

	// the map
	Scale, ScaleX float64
	Turned        bool
	OffX, OffY    float64
	HoleW, HoleL  float64

	rx, ry     float64 // right
	ax, ay, az float64 // the axis
	vx, vy, vz float64 // the picture's up
}

func (c *Camera) set() {
	s, k := math.Sin(c.Heading), math.Cos(c.Heading)
	sp, cp := math.Sin(c.Pitch), math.Cos(c.Pitch)
	c.rx, c.ry = k, -s
	c.ax, c.ay, c.az = s*cp, k*cp, -sp
	c.vx, c.vy, c.vz = s*sp, k*sp, cp
}

func focal(cp Caps) (fx, fy float64) {
	fx = float64(cp.W) / 2 / math.Tan(FovH/2*math.Pi/180)
	return fx, fx * float64(cp.Par) / 64
}

// rowOn snaps a row to the client's cells, so a card machine spends no
// cards on the horizon.
func rowOn(cp Caps, row float64) int {
	r := int(math.Round(row))
	if cp.Family == proto.FamCard || cp.Family == proto.FamCell {
		ch := cp.CellH()
		r = (r + ch/2) / ch * ch
	}
	return r
}

// View is the camera behind a ball at `ball`, looking along heading.
func View(cp Caps, ball course.Pt, heading float64) *Camera {
	c := &Camera{Kind: proto.SkView, W: cp.W, H: cp.H, Heading: heading, Ball: ball}
	c.FX, c.FY = focal(cp)
	c.CX, c.CY = float64(cp.W)/2, float64(cp.H)/2
	c.Horizon = rowOn(cp, HorizonY*float64(cp.H))
	c.Pitch = math.Atan((c.CY - float64(c.Horizon)) / c.FY)
	// the ball's row fixes how far back the eye is
	down := math.Atan((BallY*float64(cp.H)-c.CY)/c.FY) + c.Pitch
	back := EyeH / math.Tan(down)
	d := course.Dir(heading)
	c.X, c.Y, c.Z = ball.X-d.X*back, ball.Y-d.Y*back, EyeH
	c.set()
	return c
}

// Putt is the camera for a putt: behind the ball on the line to the cup,
// the ball low in the picture and the cup high, however long the putt.
func Putt(cp Caps, ball, pin course.Pt) *Camera {
	c := &Camera{Kind: proto.SkPutt, W: cp.W, H: cp.H, Heading: ball.Heading(pin), Ball: ball, Horizon: -1}
	c.FX, c.FY = focal(cp)
	c.CX, c.CY = float64(cp.W)/2, float64(cp.H)/2
	dist := math.Max(ball.Dist(pin), 0.5)
	eye := math.Max(1.2, math.Min(0.45*dist+1.0, 9))
	t1 := math.Atan((BallY*float64(cp.H) - c.CY) / c.FY)
	t2 := math.Atan((CupY*float64(cp.H) - c.CY) / c.FY)
	span := t1 - t2
	lo, hi := 0.01, 400.0
	for i := 0; i < 60; i++ {
		b := (lo + hi) / 2
		if math.Atan(eye/b)-math.Atan(eye/(b+dist)) > span {
			lo = b
		} else {
			hi = b
		}
	}
	back := (lo + hi) / 2
	c.Pitch = math.Atan(eye/back) - t1
	d := course.Dir(c.Heading)
	c.X, c.Y, c.Z = ball.X-d.X*back, ball.Y-d.Y*back, eye
	c.set()
	if hz := c.CY - c.FY*math.Tan(c.Pitch); hz >= 0 {
		c.Horizon = int(math.Round(hz))
	}
	return c
}

// MapWiden is how many times its true shape a two-ink client's map may be
// widened.
const MapWiden = 3

// Map is the whole hole from above, on its side if that shows it bigger.
//
// A client of two inks a row gets it upright: on its side the fairway, the
// green and the hazards beside them share their rows, and two of the three
// are lost. Upright they follow one another down the picture. Its pixels
// are wide, so the hole in its true shape would be a sliver: it is widened
// (ScaleX) to as much as MapWiden times its shape, and no wider than the
// picture.
func Map(cp Caps, h *course.Hole) *Camera {
	c := &Camera{Kind: proto.SkMap, W: cp.W, H: cp.H, Horizon: -1, HoleW: h.W, HoleL: h.L}
	par := float64(cp.Par) / 64
	wide, tall := float64(cp.W)*par, float64(cp.H) // the picture in row-sized units
	if cp.TwoInk() {
		c.Scale = tall / h.L
		c.ScaleX = math.Min(c.Scale/par*MapWiden, float64(cp.W)/h.W)
		if c.ScaleX < c.Scale/par { // a hole wider than the picture holds at that height
			c.ScaleX = float64(cp.W) / h.W
			c.Scale = c.ScaleX * par
		}
		c.OffX = (float64(cp.W) - h.W*c.ScaleX) / 2
		c.OffY = (float64(cp.H) - h.L*c.Scale) / 2
		return c
	}
	up := math.Min(wide/h.W, tall/h.L)
	side := math.Min(wide/h.L, tall/h.W)
	c.Scale = up
	if side > up {
		c.Scale, c.Turned = side, true
	}
	c.ScaleX = c.Scale / par
	if c.Turned {
		c.OffX = (float64(cp.W) - h.L*c.ScaleX) / 2
		c.OffY = (float64(cp.H) - h.W*c.Scale) / 2
	} else {
		c.OffX = (float64(cp.W) - h.W*c.ScaleX) / 2
		c.OffY = (float64(cp.H) - h.L*c.Scale) / 2
	}
	return c
}

// Project is where a world point shows: its pixel and its depth along the
// axis (the map has no depth: 1). ok is false behind the eye.
func (c *Camera) Project(x, y, z float64) (sx, sy, depth float64, ok bool) {
	if c.Kind == proto.SkMap {
		if c.Turned { // the tee at the left, the hole's left at the top
			return c.OffX + y*c.ScaleX, c.OffY + x*c.Scale, 1, true
		}
		return c.OffX + x*c.ScaleX, c.OffY + (c.HoleL-y)*c.Scale, 1, true
	}
	dx, dy, dz := x-c.X, y-c.Y, z-c.Z
	depth = dx*c.ax + dy*c.ay + dz*c.az
	if depth < 0.25 {
		return 0, 0, depth, false
	}
	sx = c.CX + c.FX*(dx*c.rx+dy*c.ry)/depth
	sy = c.CY - c.FY*(dx*c.vx+dy*c.vy+dz*c.vz)/depth
	return sx, sy, depth, true
}

// Ground is the world point under picture point sx,sy (pixel centres are
// at .5). ok is false for the sky.
func (c *Camera) Ground(sx, sy float64) (p course.Pt, ok bool) {
	if c.Kind == proto.SkMap {
		if c.Turned {
			return course.Pt{X: (sy - c.OffY) / c.Scale, Y: (sx - c.OffX) / c.ScaleX}, true
		}
		return course.Pt{X: (sx - c.OffX) / c.ScaleX, Y: c.HoleL - (sy-c.OffY)/c.Scale}, true
	}
	u, v := (sx-c.CX)/c.FX, (c.CY-sy)/c.FY
	dz := c.az + v*c.vz
	if dz > -1e-9 {
		return p, false
	}
	t := -c.Z / dz
	if t > 5000 {
		return p, false
	}
	return course.Pt{X: c.X + t*(c.ax+u*c.rx+v*c.vx), Y: c.Y + t*(c.ay+u*c.ry+v*c.vy)}, true
}

// AimRow is the row the aim mark slides along: the horizon, or the cup's
// row on the green.
func (c *Camera) AimRow(pin course.Pt) int {
	if c.Kind == proto.SkPutt {
		_, sy, _, _ := c.Project(pin.X, pin.Y, 0)
		return max(0, min(c.H-1, int(sy)))
	}
	return max(0, min(c.H-1, c.Horizon))
}

// AimHeading is the heading a ball at c.Ball is sent on when the aim mark
// is at x pixels (a fraction is allowed) on the aim row.
func (c *Camera) AimHeading(x float64, pin course.Pt) float64 {
	switch c.Kind {
	case proto.SkPutt:
		row := c.AimRow(pin)
		if g, ok := c.Ground(x, float64(row)+0.5); ok {
			return c.Ball.Heading(g)
		}
	case proto.SkMap:
		return c.Ball.Heading(pin)
	}
	return c.Heading + math.Atan((x-c.CX)/c.FX*math.Cos(c.Pitch))
}

// AimX is the aim mark's place for a heading: AimHeading's inverse.
func (c *Camera) AimX(heading float64, pin course.Pt) float64 {
	if c.Kind == proto.SkPutt {
		row := float64(c.AimRow(pin)) + 0.5
		lo, hi := -4*float64(c.W), 5*float64(c.W)
		for i := 0; i < 50; i++ {
			mid := (lo + hi) / 2
			if angle(c.AimHeading(mid, pin)-heading) < 0 {
				lo = mid
			} else {
				hi = mid
			}
		}
		_ = row
		return (lo + hi) / 2
	}
	return c.CX + math.Tan(angle(heading-c.Heading))*c.FX/math.Cos(c.Pitch)
}

// angle folds a to -pi..pi.
func angle(a float64) float64 {
	for a > math.Pi {
		a -= 2 * math.Pi
	}
	for a < -math.Pi {
		a += 2 * math.Pi
	}
	return a
}

// Turn is the heading one step of the view to the left (-1) or right (+1).
func Turn(heading float64, dir int) float64 {
	return angle(heading + float64(dir)*TurnStep*FovH*math.Pi/180)
}
