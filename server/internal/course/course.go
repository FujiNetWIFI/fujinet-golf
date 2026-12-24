// Package course is a golf course as the editor writes it and the server
// plays it: holes made of flat vector shapes in yards, a tee, a pin and
// trees. Everything that asks "what is the ground here?" (the ball, the
// bots, the pictures) asks Hole.At, so every screen agrees with the rules.
package course

import (
	"encoding/json"
	"errors"
	"fmt"
	"math"
	"strings"
)

// Kind is what the ground is at a point.
type Kind uint8

const (
	Rough Kind = iota // the ground wherever no shape is drawn
	Fairway
	Green
	Sand
	Water
	Out // beyond the hole's bounds
)

var kindNames = [...]string{"rough", "fairway", "green", "sand", "water", "out"}

func (k Kind) String() string {
	if int(k) < len(kindNames) {
		return kindNames[k]
	}
	return "?"
}

// Limits a hole must keep (the editor and the server both check them).
const (
	MinW, MaxW     = 60, 500 // a hole's width, yards
	MinL, MaxL     = 60, 800 // and its length
	MaxShapes      = 64
	MinPts, MaxPts = 3, 200 // a shape's points
	MaxHolePts     = 3000
	MaxTrees       = 250
	MinTreeH       = 3 // yards
	MaxTreeH       = 25
	MaxSlope       = 4.0 // a green's tilt, per cent
	MaxHoles       = 18
	NameLen        = 16
	AuthorLen      = 8
	TreeKinds      = 3
)

// Tree kinds.
const (
	TreeRound = iota // a broadleaf: a trunk under a round crown
	TreePine         // a conifer: a cone to the ground
	TreeBush         // a low dome
)

// Pt is a point on a hole, yards: X across, Y along.
type Pt struct{ X, Y float64 }

func (p Pt) Sub(q Pt) Pt          { return Pt{p.X - q.X, p.Y - q.Y} }
func (p Pt) Add(q Pt) Pt          { return Pt{p.X + q.X, p.Y + q.Y} }
func (p Pt) Mul(k float64) Pt     { return Pt{p.X * k, p.Y * k} }
func (p Pt) Len() float64         { return math.Hypot(p.X, p.Y) }
func (p Pt) Dist(q Pt) float64    { return math.Hypot(p.X-q.X, p.Y-q.Y) }
func (p Pt) Heading(q Pt) float64 { return math.Atan2(q.X-p.X, q.Y-p.Y) } // toward q; 0 is +Y, clockwise
func Dir(heading float64) Pt      { return Pt{math.Sin(heading), math.Cos(heading)} }
func (p Pt) MarshalJSON() ([]byte, error) {
	return []byte(fmt.Sprintf("[%s,%s]", num(p.X), num(p.Y))), nil
}

func (p *Pt) UnmarshalJSON(b []byte) error {
	var a []float64
	if err := json.Unmarshal(b, &a); err != nil {
		return err
	}
	if len(a) != 2 {
		return errors.New("a point is [x,y]")
	}
	p.X, p.Y = a[0], a[1]
	return nil
}

// num writes a coordinate with one decimal at most.
func num(v float64) string {
	s := fmt.Sprintf("%.1f", v)
	return strings.TrimSuffix(s, ".0")
}

// Shape is one closed outline of a kind of ground. Later shapes lie over
// earlier ones. Smooth rounds the outline through its points.
type Shape struct {
	Kind   Kind
	Smooth bool
	Pts    []Pt

	poly                   []Pt // the outline as tested (flattened)
	minX, minY, maxX, maxY float64
}

type shapeJSON struct {
	K string `json:"k"`
	S int    `json:"s,omitempty"`
	P []Pt   `json:"p"`
}

func (s Shape) MarshalJSON() ([]byte, error) {
	j := shapeJSON{K: s.Kind.String(), P: s.Pts}
	if s.Smooth {
		j.S = 1
	}
	return json.Marshal(j)
}

func (s *Shape) UnmarshalJSON(b []byte) error {
	var j shapeJSON
	if err := json.Unmarshal(b, &j); err != nil {
		return err
	}
	k := -1
	for i, n := range kindNames[:Out] {
		if n == j.K {
			k = i
		}
	}
	if k < 0 {
		return fmt.Errorf("no ground called %q", j.K)
	}
	*s = Shape{Kind: Kind(k), Smooth: j.S != 0, Pts: j.P}
	return nil
}

// Tree stands at X,Y and is H yards tall.
type Tree struct {
	X, Y float64
	Kind int
	H    float64
}

func (t Tree) MarshalJSON() ([]byte, error) {
	return []byte(fmt.Sprintf("[%s,%s,%d,%s]", num(t.X), num(t.Y), t.Kind, num(t.H))), nil
}

func (t *Tree) UnmarshalJSON(b []byte) error {
	var a []float64
	if err := json.Unmarshal(b, &a); err != nil {
		return err
	}
	if len(a) != 4 {
		return errors.New("a tree is [x,y,kind,height]")
	}
	t.X, t.Y, t.Kind, t.H = a[0], a[1], int(a[2]), a[3]
	return nil
}

// Crown is the tree's solid part: from Base to H above the ground, R wide
// at its widest. A ball below Base meets only the trunk.
func (t Tree) Crown() (base, r float64) {
	switch t.Kind {
	case TreePine:
		return 0.12 * t.H, 0.24 * t.H
	case TreeBush:
		return 0, 0.7 * t.H
	}
	return 0.32 * t.H, 0.34 * t.H
}

// TrunkR is every trunk's radius, yards.
const TrunkR = 0.3

// RadiusAt is the crown's radius z yards up (0 outside it).
func (t Tree) RadiusAt(z float64) float64 {
	base, r := t.Crown()
	if z < base || z > t.H {
		return 0
	}
	u := (z - base) / (t.H - base) // 0 at the crown's foot, 1 at the tip
	switch t.Kind {
	case TreePine:
		return r * (1 - u)
	case TreeBush:
		return r * math.Sqrt(1-u*u)
	}
	// a round crown: an ellipsoid
	v := 2*u - 1
	return r * math.Sqrt(1-v*v)
}

// Hole is one hole. Slope tilts its greens: Dir is the downhill heading in
// degrees (0 is +Y, clockwise), Pct the fall in per cent.
type Hole struct {
	Par    int     `json:"par"`
	W      float64 `json:"w"`
	L      float64 `json:"l"`
	Tee    Pt      `json:"tee"`
	Pin    Pt      `json:"pin"`
	Slope  *Slope  `json:"slope,omitempty"`
	Shapes []Shape `json:"shapes"`
	Trees  []Tree  `json:"trees"`

	ready bool
	grid  [][]int32 // trees by cell
	gw    int
	gh    int
}

type Slope struct {
	Dir float64 `json:"dir"`
	Pct float64 `json:"pct"`
}

// Course is a named set of holes.
type Course struct {
	Name   string `json:"name"`
	Author string `json:"author"`
	Holes  []Hole `json:"holes"`
}

// Parse reads a course and readies its holes. The course is checked.
func Parse(b []byte) (*Course, error) {
	var c Course
	if err := json.Unmarshal(b, &c); err != nil {
		return nil, err
	}
	if err := c.Check(); err != nil {
		return nil, err
	}
	c.Prepare()
	return &c, nil
}

// Prepare readies every hole for At and TreesNear.
func (c *Course) Prepare() {
	for i := range c.Holes {
		c.Holes[i].Prepare()
	}
}

// Par is the course's par.
func (c *Course) Par() int {
	n := 0
	for i := range c.Holes {
		n += c.Holes[i].Par
	}
	return n
}

const treeCell = 16.0 // yards: the tree grid's cell

// Prepare flattens the shapes and sorts the trees into a grid. A hole must
// be prepared again after it is changed.
func (h *Hole) Prepare() {
	for i := range h.Shapes {
		s := &h.Shapes[i]
		s.poly = s.Pts
		if s.Smooth && len(s.Pts) >= 3 {
			s.poly = roundOff(s.Pts)
		}
		s.minX, s.minY = math.Inf(1), math.Inf(1)
		s.maxX, s.maxY = math.Inf(-1), math.Inf(-1)
		for _, p := range s.poly {
			s.minX, s.maxX = math.Min(s.minX, p.X), math.Max(s.maxX, p.X)
			s.minY, s.maxY = math.Min(s.minY, p.Y), math.Max(s.maxY, p.Y)
		}
	}
	h.gw = int(h.W/treeCell) + 1
	h.gh = int(h.L/treeCell) + 1
	h.grid = make([][]int32, h.gw*h.gh)
	for i, t := range h.Trees {
		_, r := t.Crown()
		x0, x1 := h.cell(t.X-r, h.gw), h.cell(t.X+r, h.gw)
		y0, y1 := h.cell(t.Y-r, h.gh), h.cell(t.Y+r, h.gh)
		for y := y0; y <= y1; y++ {
			for x := x0; x <= x1; x++ {
				h.grid[y*h.gw+x] = append(h.grid[y*h.gw+x], int32(i))
			}
		}
	}
	h.ready = true
}

func (h *Hole) cell(v float64, n int) int {
	c := int(math.Floor(v / treeCell))
	return max(0, min(n-1, c))
}

// TreesNear lists the trees whose crowns may reach x,y (indices into Trees).
func (h *Hole) TreesNear(x, y float64) []int32 {
	if !h.ready || x < 0 || y < 0 || x > h.W || y > h.L {
		return nil
	}
	return h.grid[h.cell(y, h.gh)*h.gw+h.cell(x, h.gw)]
}

// roundOff is the closed Catmull-Rom curve through pts, in steps of about
// two yards.
func roundOff(pts []Pt) []Pt {
	n := len(pts)
	out := make([]Pt, 0, n*6)
	for i := 0; i < n; i++ {
		p0, p1, p2, p3 := pts[(i+n-1)%n], pts[i], pts[(i+1)%n], pts[(i+2)%n]
		steps := int(p1.Dist(p2)/2) + 1
		steps = max(2, min(16, steps))
		for k := 0; k < steps; k++ {
			t := float64(k) / float64(steps)
			t2, t3 := t*t, t*t*t
			out = append(out, Pt{
				0.5 * (2*p1.X + (p2.X-p0.X)*t + (2*p0.X-5*p1.X+4*p2.X-p3.X)*t2 + (3*p1.X-p0.X-3*p2.X+p3.X)*t3),
				0.5 * (2*p1.Y + (p2.Y-p0.Y)*t + (2*p0.Y-5*p1.Y+4*p2.Y-p3.Y)*t2 + (3*p1.Y-p0.Y-3*p2.Y+p3.Y)*t3),
			})
		}
	}
	return out
}

// Outline is the shape's outline as the server tests it (after Prepare).
func (s *Shape) Outline() []Pt { return s.poly }

func (s *Shape) holds(x, y float64) bool {
	if x < s.minX || x > s.maxX || y < s.minY || y > s.maxY {
		return false
	}
	in := false
	p := s.poly
	for i, j := 0, len(p)-1; i < len(p); j, i = i, i+1 {
		if (p[i].Y > y) != (p[j].Y > y) && x < (p[j].X-p[i].X)*(y-p[i].Y)/(p[j].Y-p[i].Y)+p[i].X {
			in = !in
		}
	}
	return in
}

// At is the ground at x,y: the last shape drawn there, rough where there is
// none, Out beyond the hole's bounds.
func (h *Hole) At(x, y float64) Kind {
	if x < 0 || y < 0 || x > h.W || y > h.L {
		return Out
	}
	for i := len(h.Shapes) - 1; i >= 0; i-- {
		if h.Shapes[i].holds(x, y) {
			return h.Shapes[i].Kind
		}
	}
	return Rough
}

// Yards is the hole's length, tee to pin in a straight line.
func (h *Hole) Yards() int { return int(math.Round(h.Tee.Dist(h.Pin))) }

// Downhill is the greens' tilt as a vector: its length is the fall (0.02
// for 2 per cent).
func (h *Hole) Downhill() Pt {
	if h.Slope == nil || h.Slope.Pct == 0 {
		return Pt{}
	}
	return Dir(h.Slope.Dir * math.Pi / 180).Mul(h.Slope.Pct / 100)
}

func okName(s string, n int) bool {
	if s == "" || len(s) > n || s != strings.TrimSpace(s) {
		return false
	}
	for _, c := range s {
		if !(c >= 'A' && c <= 'Z' || c >= '0' && c <= '9' || c == ' ' || c == '-' || c == '\'' || c == '.') {
			return false
		}
	}
	return true
}

// Check says what is wrong with the course, or nil.
func (c *Course) Check() error {
	if !okName(c.Name, NameLen) {
		return fmt.Errorf("the course's name is 1 to %d of A-Z 0-9 space - ' .", NameLen)
	}
	if !okName(c.Author, AuthorLen) {
		return fmt.Errorf("the author's name is 1 to %d of A-Z 0-9 space - ' .", AuthorLen)
	}
	if len(c.Holes) < 1 || len(c.Holes) > MaxHoles {
		return fmt.Errorf("a course has 1 to %d holes", MaxHoles)
	}
	for i := range c.Holes {
		if err := c.Holes[i].Check(); err != nil {
			return fmt.Errorf("hole %d: %w", i+1, err)
		}
	}
	return nil
}

func finite(v ...float64) bool {
	for _, f := range v {
		if math.IsNaN(f) || math.IsInf(f, 0) {
			return false
		}
	}
	return true
}

// Check says what is wrong with the hole, or nil. It readies the hole.
func (h *Hole) Check() error {
	if err := h.Sane(); err != nil {
		return err
	}
	return h.playable()
}

// Sane says whether the hole can be drawn at all: its numbers are numbers
// and within the limits. A hole still being made is sane before it is
// playable. It readies the hole.
func (h *Hole) Sane() error {
	if !finite(h.W, h.L, h.Tee.X, h.Tee.Y, h.Pin.X, h.Pin.Y) {
		return errors.New("a number is not a number")
	}
	if h.W < MinW || h.W > MaxW || h.L < MinL || h.L > MaxL {
		return fmt.Errorf("a hole is %d-%d yards wide and %d-%d long", MinW, MaxW, MinL, MaxL)
	}
	if h.Par < 3 || h.Par > 5 {
		return errors.New("par is 3, 4 or 5")
	}
	if len(h.Shapes) > MaxShapes {
		return fmt.Errorf("more than %d shapes", MaxShapes)
	}
	if len(h.Trees) > MaxTrees {
		return fmt.Errorf("more than %d trees", MaxTrees)
	}
	total := 0
	for i, s := range h.Shapes {
		if len(s.Pts) < MinPts || len(s.Pts) > MaxPts {
			return fmt.Errorf("shape %d has %d points (%d-%d)", i+1, len(s.Pts), MinPts, MaxPts)
		}
		total += len(s.Pts)
		for _, p := range s.Pts {
			if !finite(p.X, p.Y) || p.X < -50 || p.Y < -50 || p.X > h.W+50 || p.Y > h.L+50 {
				return fmt.Errorf("shape %d has a point far outside the hole", i+1)
			}
		}
	}
	if total > MaxHolePts {
		return fmt.Errorf("more than %d points", MaxHolePts)
	}
	for i, t := range h.Trees {
		if !finite(t.X, t.Y, t.H) || t.X < 0 || t.Y < 0 || t.X > h.W || t.Y > h.L {
			return fmt.Errorf("tree %d is outside the hole", i+1)
		}
		if t.Kind < 0 || t.Kind >= TreeKinds {
			return fmt.Errorf("tree %d: no such kind", i+1)
		}
		if t.H < MinTreeH || t.H > MaxTreeH {
			return fmt.Errorf("tree %d is %s yards tall (%d-%d)", i+1, num(t.H), MinTreeH, MaxTreeH)
		}
	}
	if h.Slope != nil && (!finite(h.Slope.Dir, h.Slope.Pct) || h.Slope.Pct < 0 || h.Slope.Pct > MaxSlope) {
		return fmt.Errorf("a green tilts 0 to %g per cent", MaxSlope)
	}
	if h.Tee.X < 0 || h.Tee.Y < 0 || h.Tee.X > h.W || h.Tee.Y > h.L || h.Pin.X < 0 || h.Pin.Y < 0 || h.Pin.X > h.W || h.Pin.Y > h.L {
		return errors.New("the tee or the pin is outside the hole")
	}
	h.Prepare()
	return nil
}

// playable says what keeps a sane hole from being played, or nil.
func (h *Hole) playable() error {
	if k := h.At(h.Pin.X, h.Pin.Y); k != Green {
		return fmt.Errorf("the pin stands on %s, not on a green", k)
	}
	switch k := h.At(h.Tee.X, h.Tee.Y); k {
	case Water, Out, Sand, Green:
		return fmt.Errorf("the tee is on %s", k)
	}
	if d := h.Tee.Dist(h.Pin); d < 50 {
		return errors.New("the pin is under 50 yards from the tee")
	}
	// the green around the pin: room for the cup
	for a := 0.0; a < 2*math.Pi; a += math.Pi / 4 {
		p := h.Pin.Add(Dir(a).Mul(2))
		if h.At(p.X, p.Y) != Green {
			return errors.New("the pin is under 2 yards from the green's edge")
		}
	}
	for i, t := range h.Trees {
		if at := (Pt{t.X, t.Y}); at.Dist(h.Tee) < 3 || at.Dist(h.Pin) < 3 {
			return fmt.Errorf("tree %d stands on the tee or the pin", i+1)
		}
	}
	return nil
}
