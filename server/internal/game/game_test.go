package game

import (
	"fmt"
	"math"
	"math/rand/v2"
	"testing"

	"fujigolf/courses"
	"fujigolf/internal/bot"
	"fujigolf/internal/course"
	"fujigolf/internal/project"
	"fujigolf/internal/proto"
	"fujigolf/internal/sim"
)

type memLib []*Entry

func (l memLib) Course(num int) *Entry {
	for _, e := range l {
		if e.Num == num {
			return e
		}
	}
	return nil
}
func (l memLib) First() *Entry { return l[0] }

func lib(t testing.TB) memLib {
	var l memLib
	for i, name := range []string{"cartridge-creek", "sio-springs"} {
		b, err := courses.FS.ReadFile(name + ".json")
		if err != nil {
			t.Fatal(err)
		}
		c, err := course.Parse(b)
		if err != nil {
			t.Fatal(err)
		}
		l = append(l, &Entry{Num: i + 1, Name: c.Name, Author: c.Author, C: c})
	}
	return l
}

// pondLib: one straight hole with a pond on the right (the sim's test
// hole), three times over.
func pondLib() memLib {
	rect := func(k course.Kind, x0, y0, x1, y1 float64) course.Shape {
		return course.Shape{Kind: k, Pts: []course.Pt{{X: x0, Y: y0}, {X: x1, Y: y0}, {X: x1, Y: y1}, {X: x0, Y: y1}}}
	}
	h := course.Hole{Par: 4, W: 200, L: 500, Tee: course.Pt{X: 100, Y: 20}, Pin: course.Pt{X: 100, Y: 450}}
	h.Shapes = []course.Shape{
		rect(course.Fairway, 60, 30, 140, 430),
		rect(course.Water, 150, 150, 190, 300),
		rect(course.Green, 84, 434, 116, 466),
	}
	c := &course.Course{Name: "POND", Author: "TEST", Holes: []course.Hole{h, h, h}}
	if err := c.Check(); err != nil {
		panic(err)
	}
	return memLib{{Num: 7, Name: "POND", Author: "TEST", C: c}}
}

// run advances the game until stop says so, playing the part of every
// person's client: it watches each shot at once and looks at the scorecard.
func run(t testing.TB, g *Game, most int, stop func() bool) {
	t.Helper()
	for i := 0; i < most; i++ {
		if stop() {
			return
		}
		g.Advance(1)
		for s := range g.Seats {
			if sh := g.Seats[s].Shot; sh != nil {
				for w := range sh.Wait {
					g.Played(w, sh.SID)
					break
				}
			}
		}
		if g.Phase == proto.PhCard || g.Phase == proto.PhOver {
			for s := range g.Seats {
				if g.Seats[s].Human && g.Seats[s].Conn {
					g.Done(s)
				}
			}
		}
	}
	t.Fatalf("still going after %d ticks: phase %d hole %d turn %d", most, g.Phase, g.At, g.Turn)
}

func checkCards(t *testing.T, g *Game) {
	t.Helper()
	for i := range g.Seats {
		s := &g.Seats[i]
		if !s.Used {
			continue
		}
		for k, hi := range g.Holes {
			par := g.Entry.C.Holes[hi].Par
			if s.Card[k] < 1 || s.Card[k] > 2*par+2 {
				t.Errorf("seat %d (%s) hole %d: %d strokes", i, s.Name, k+1, s.Card[k])
			}
		}
	}
}

// TestRound: a person who never swings and three bots play a round both
// ways; every hole of every card is filled, then the room waits again.
func TestRound(t *testing.T) {
	for _, play := range []int{proto.PlayTurns, proto.PlayTogether} {
		set := Defaults()
		set[proto.SetPlay] = play
		set[proto.SetHoles] = proto.HolesThree
		set[proto.SetClock] = 1
		g := New(5, set, lib(t))
		me := g.Join("thom")
		if me != 0 || g.Host != 0 || g.Seats[0].Name != "THOM" {
			t.Fatalf("joined seat %d, host %d, name %q", me, g.Host, g.Seats[0].Name)
		}
		g.Start(me)
		if g.Phase != proto.PhPlay || len(g.Holes) != 3 {
			t.Fatalf("phase %d, %d holes", g.Phase, len(g.Holes))
		}
		seats := 0
		for i := range g.Seats {
			if g.Seats[i].Used {
				seats++
			}
		}
		if seats != 4 {
			t.Fatalf("%d seats", seats)
		}
		run(t, g, 200000, func() bool { return g.Phase == proto.PhOver })
		checkCards(t, g)
		if !g.Seats[me].Away {
			t.Error("a person who never swung is not marked away")
		}
		run(t, g, 2000, func() bool { return g.Phase == proto.PhWait })
		if !g.Seats[me].Used || g.Seats[1].Used {
			t.Error("after the round: the person should keep their seat, the bots go")
		}
	}
}

// TestPersonPlays: a person swinging the caddie's shots finishes a hole,
// in turn with a bot; the ball farthest from the hole always plays.
func TestPersonPlays(t *testing.T) {
	set := Defaults()
	set[proto.SetBots] = 1
	set[proto.SetHoles] = proto.HolesThree
	set[proto.SetWind] = 0
	g := New(9, set, lib(t))
	me := g.Join("AMY")
	g.Start(me)
	swings := 0
	run(t, g, 100000, func() bool {
		if g.Phase != proto.PhPlay {
			return true
		}
		h := g.Hole()
		if g.Turn >= 0 {
			// whoever's turn it is is farthest from the hole (or yet to tee off)
			ts := &g.Seats[g.Turn]
			for i := range g.Seats {
				o := &g.Seats[i]
				if o.Used && !o.In && ts.Strokes > 0 && o.Ball.Dist(h.Pin) > ts.Ball.Dist(h.Pin)+1e-9 {
					t.Fatalf("seat %d plays from %.0f yards while seat %d is %.0f away", g.Turn, ts.Ball.Dist(h.Pin), i, o.Ball.Dist(h.Pin))
				}
			}
		}
		if g.Turn == me && g.Seats[me].Sub == proto.SsAim {
			s := &g.Seats[me]
			plan := bot.Plan(h, s.Ball, s.Lie, g.Wind, 4)
			g.Swing(me, plan.Club, plan.Heading, int(math.Round(plan.Power*100)), 0)
			swings++
			if s.Sub != proto.SsFly || s.Shot == nil {
				t.Fatal("the swing did not start a shot")
			}
		}
		return false
	})
	s := &g.Seats[me]
	if s.Card[0] == 0 || swings < 2 || s.Card[0] > swings+1 { // (a gimme is a stroke without a swing)
		t.Errorf("card %d after %d swings", s.Card[0], swings)
	}
	if s.Away || s.Misses != 0 {
		t.Error("a person who swung is marked away")
	}
	t.Logf("hole 1 (par %d): %d strokes in %d swings", g.Entry.C.Holes[g.Holes[0]].Par, s.Card[0], swings)
}

// TestPenalties: water costs a stroke and a drop, out of bounds a stroke
// and the same place again; the stroke limit picks the ball up.
func TestPenalties(t *testing.T) {
	set := Defaults()
	set[proto.SetBots] = 0
	set[proto.SetWind] = 0
	set[proto.SetGimme] = 0
	set[proto.SetClock] = 0
	g := New(1, set, pondLib())
	me := g.Join("X")
	g.Start(me)
	h := g.Hole()
	s := &g.Seats[me]
	shoot := func(club int, heading float64, power int) {
		g.Swing(me, club, heading, power, 0)
		if s.Shot == nil {
			t.Fatal("no shot")
		}
		g.Played(me, s.Shot.SID)
	}
	shoot(3, h.Tee.Heading(course.Pt{X: 170, Y: 210}), 100) // into the pond
	if s.Strokes != 2 || s.Msg != proto.MsgWater || h.At(s.Ball.X, s.Ball.Y) == course.Water {
		t.Fatalf("after the pond: %d strokes, msg %d, ball on %s", s.Strokes, s.Msg, h.At(s.Ball.X, s.Ball.Y))
	}
	was := s.Ball
	shoot(0, math.Pi/2, 100) // over the fence
	if s.Strokes != 4 || s.Msg != proto.MsgOut || s.Ball != was {
		t.Fatalf("after the fence: %d strokes, msg %d, ball %v (was %v)", s.Strokes, s.Msg, s.Ball, was)
	}
	for !s.In {
		shoot(0, math.Pi/2, 100)
	}
	if s.Card[0] != 10 || s.Msg != proto.MsgPickUp {
		t.Errorf("picked up with %d strokes, msg %d", s.Card[0], s.Msg)
	}
	if g.Phase != proto.PhCard {
		t.Errorf("phase %d after the only player picked up", g.Phase)
	}
}

// TestGimme: a ball left inside the gimme is holed with one more stroke.
func TestGimme(t *testing.T) {
	set := Defaults()
	set[proto.SetBots] = 0
	set[proto.SetWind] = 0
	set[proto.SetGimme] = 2 // 4 feet
	g := New(1, set, pondLib())
	me := g.Join("X")
	g.Start(me)
	h := g.Hole()
	s := &g.Seats[me]
	s.Ball, s.Lie, s.Strokes = h.Pin.Add(course.Pt{Y: -6}), sim.LieGreen, 2
	g.aim(me)
	// a putt aimed wide that stops about a yard from the hole
	g.Swing(me, sim.Putter, s.Ball.Heading(h.Pin)+0.14, 43, 0) // (the bar's full length is 40 feet)
	g.Played(me, s.Shot.SID)
	if !s.In || s.Card[0] != 4 || s.Msg != proto.MsgGimme {
		t.Errorf("in %v, card %d, msg %d, %.2f yards away", s.In, s.Card[0], s.Msg, s.Ball.Dist(h.Pin))
	}
}

// TestLateAndAway: someone joining mid-round is given two over par for the
// holes gone; someone whose link drops is played for, and gets the seat
// back by name.
func TestLateAndAway(t *testing.T) {
	set := Defaults()
	set[proto.SetBots] = 1
	set[proto.SetHoles] = proto.HolesThree
	g := New(3, set, lib(t))
	a := g.Join("ANN")
	g.Start(a)
	run(t, g, 100000, func() bool { return g.At == 1 && g.Phase == proto.PhPlay })
	b := g.Join("BOB")
	sb := &g.Seats[b]
	if want := g.Entry.C.Holes[g.Holes[0]].Par + 2; sb.Card[0] != want {
		t.Errorf("late card %d, want %d", sb.Card[0], want)
	}
	g.SetConn(a, false)
	if !g.Seats[a].Away || g.Host != b {
		t.Errorf("away %v, host %d", g.Seats[a].Away, g.Host)
	}
	run(t, g, 100000, func() bool { return g.At == 2 && g.Phase == proto.PhPlay })
	if g.Seats[a].Card[1] == 0 || sb.Card[1] == 0 {
		t.Errorf("hole 2 cards: %d and %d", g.Seats[a].Card[1], sb.Card[1])
	}
	if again := g.Join("ann"); again != a || g.Seats[a].Away || !g.Seats[a].Conn {
		t.Errorf("came back to seat %d, away %v", again, g.Seats[a].Away)
	}
	// a full room: a newcomer takes a bot's seat
	for i := 0; i < 8; i++ {
		g.Join(string(rune('C' + i)))
	}
	for i := range g.Seats {
		if !g.Seats[i].Used || !g.Seats[i].Human {
			t.Errorf("seat %d: used %v human %v", i, g.Seats[i].Used, g.Seats[i].Human)
		}
	}
	if g.Join("LATE") != -1 {
		t.Error("a ninth person was seated")
	}
	// everyone gone: the round ends by itself
	for i := range g.Seats {
		g.SetConn(i, false)
	}
	run(t, g, 200000, func() bool { return g.Phase == proto.PhWait })
	for i := range g.Seats {
		if g.Seats[i].Used {
			t.Errorf("seat %d still taken in an empty room", i)
		}
	}
}

// TestHost: only the host changes settings and starts; the host moves on
// when the host goes.
func TestHost(t *testing.T) {
	l := lib(t)
	g := New(1, Defaults(), l)
	a, b := g.Join("A"), g.Join("B")
	g.SetSetting(b, proto.SetBots, 7)
	g.SetCourse(b, 2)
	g.Start(b)
	if g.Set[proto.SetBots] != 3 || g.Entry.Num != 1 || g.Phase != proto.PhWait {
		t.Fatal("a guest changed the room")
	}
	g.SetSetting(a, proto.SetBots, 7)
	g.SetSetting(a, proto.SetBots, 99)
	g.SetCourse(a, 2)
	g.SetCourse(a, 12345)
	if g.Set[proto.SetBots] != 7 || g.Entry.Num != 2 {
		t.Fatalf("bots %d, course %d", g.Set[proto.SetBots], g.Entry.Num)
	}
	g.SetConn(a, false)
	if g.Host != b || g.Seats[a].Used {
		t.Fatalf("host %d after the host left the waiting room", g.Host)
	}
	g.Start(b)
	n := 0
	for i := range g.Seats {
		if g.Seats[i].Used {
			n++
		}
	}
	if g.Phase != proto.PhPlay || n != 8 || len(g.Holes) != 18 {
		t.Fatalf("phase %d, %d seats, %d holes", g.Phase, n, len(g.Holes))
	}
}

// TestState: the document says what the game is at.
func TestState(t *testing.T) {
	set := Defaults()
	set[proto.SetBots] = 2
	g := New(4, set, lib(t))
	me := g.Join("THOM")
	cp := project.Presets["atari"]
	st := g.State(Viewer{Seat: me})
	if len(st) != proto.StateLen || st[proto.OPhase] != proto.PhWait || st[proto.OSeat] != 0 || st[proto.OHost] != 0 ||
		st[proto.OSubject] != proto.NoSeat || string(st[proto.OCName:proto.OCName+15]) != "CARTRIDGE CREEK" || st[proto.OCHoles] != 9 {
		t.Fatalf("waiting room state: % x", st[:proto.OSeats])
	}
	g.Start(me)
	h := g.Hole()
	sp, ok := g.Spec(g.Turn)
	if !ok || sp.Ball != h.Tee {
		t.Fatalf("spec %v %v", sp, ok)
	}
	cam := project.View(cp, sp.Ball, sp.Heading)
	st = g.State(Viewer{Seat: me, SV: 3, Cam: cam, Map: project.Map(cp, h)})
	get16 := func(o int) int { return int(st[o]) | int(st[o+1])<<8 }
	if st[proto.OPhase] != proto.PhPlay || st[proto.OTurn] != byte(g.Turn) || st[proto.OSubject] != byte(g.Turn) ||
		st[proto.OSub] != proto.SsAim || st[proto.OSV] != 3 || st[proto.OPar] != byte(h.Par) || get16(proto.OYards) != h.Yards() ||
		get16(proto.ODist) != h.Yards() || st[proto.OUnit] != 0 || st[proto.OStroke] != 1 || st[proto.OLie] != proto.LieTee {
		t.Errorf("playing state: % x", st[:proto.OSeats])
	}
	// the caddie's line is the view's middle
	if x := get16(proto.OAimX); x < cp.W*2-3 || x > cp.W*2+3 {
		t.Errorf("aim x %d quarter pixels", x)
	}
	r := st[proto.OSeats+me*proto.SeatRec:]
	if string(r[:4]) != "THOM" || r[proto.SFlags] != proto.SfUsed|proto.SfHuman|proto.SfConn {
		t.Errorf("seat record % x", r[:proto.SeatRec])
	}
	if st[proto.OCardPar] != byte(h.Par) {
		t.Errorf("card par %d", st[proto.OCardPar])
	}
	if c := Catalog(); len(c) < 100 || c[0] != proto.Version {
		t.Errorf("catalog %d bytes", len(c))
	}
}

// TestFuzz: random settings and random acts from random seats never break
// a round; it always ends.
func TestFuzz(t *testing.T) {
	l := lib(t)
	old := []int{BotThink, BotPace}
	BotThink, BotPace = 3, 6
	t.Cleanup(func() { BotThink, BotPace = old[0], old[1] }) // (after the seeds, which run side by side)
	rounds := 12
	if testing.Short() {
		rounds = 3
	}
	for seed := uint64(1); seed <= uint64(rounds); seed++ {
		t.Run(fmt.Sprint(seed), func(t *testing.T) { t.Parallel(); fuzz(t, l, seed) })
	}
}

func fuzz(t *testing.T, l memLib, seed uint64) {
	r := rand.New(rand.NewPCG(seed, 7))
	set := Defaults()
	for i := range set {
		set[i] = r.IntN(len(settings[i].choices))
	}
	set[proto.SetHoles] = proto.HolesThree
	set[proto.SetClock] = 1 + r.IntN(4)
	g := New(seed, set, l)
	people := 1 + r.IntN(4)
	for i := 0; i < people; i++ {
		g.Join(string(rune('A' + i)))
	}
	g.SetCourse(g.Host, 1+r.IntN(2))
	g.Start(g.Host)
	run(t, g, 400000, func() bool {
		if g.Phase == proto.PhOver {
			return true
		}
		seat := r.IntN(proto.Seats)
		switch r.IntN(40) {
		case 0:
			g.Swing(seat, r.IntN(len(sim.Clubs)), r.Float64()*7-3.5, r.IntN(140)-10, r.IntN(240)-120)
		case 1:
			g.SetClub(seat, r.IntN(20)-3)
		case 2:
			g.TurnView(seat, r.IntN(3)-1, project.Turn)
		case 3:
			g.SetAim(seat, r.Float64()*7)
		case 4:
			if r.IntN(30) == 0 {
				g.SetConn(seat, r.IntN(2) == 0)
			}
		case 5:
			if r.IntN(60) == 0 {
				g.Leave(seat)
			}
		case 6:
			if r.IntN(40) == 0 {
				g.Join(string(rune('A' + r.IntN(10))))
			}
		case 9: // people get up and watch, and sit down again
			if id := proto.Seats + 1 + seat; r.IntN(12) != 0 {
			} else if g.watch[id] {
				if r.IntN(4) == 0 {
					g.Unwatch(id)
				} else {
					g.Sit(id, string(rune('A'+seat)))
				}
			} else if s := &g.Seats[seat]; s.Used && s.Human && s.Conn {
				g.Stand(seat, id)
			} else {
				g.Watch(id, string(rune('A'+seat)))
			}
		case 10:
			g.Subject(-1)
			g.Talk(seat, proto.TextMin+r.IntN(30))
		case 7:
			g.Played(seat, byte(r.IntN(256)))
		case 8:
			g.State(Viewer{Seat: seat})
		}
		return g.Phase == proto.PhWait // (everyone left)
	})
	if g.Phase == proto.PhOver {
		checkCards(t, g)
	}
}
