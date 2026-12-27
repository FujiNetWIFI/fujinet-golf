// Package game is one room's round of golf: who sits where, whose turn it
// is, what each stroke came to and the scorecard. It knows nothing of
// links or pixels: the server feeds it people's actions and asks it what
// each seat should see.
package game

import (
	"math"
	"math/rand/v2"
	"sort"
	"strings"

	"fujigolf/internal/bot"
	"fujigolf/internal/course"
	"fujigolf/internal/proto"
	"fujigolf/internal/sim"
)

// Hz is the game's clock: ticks a second.
const Hz = 10

// Times, in ticks (package vars so tests can change them).
var (
	BotThink   = 25  // a bot looks at its shot this long when all watch
	BotPace    = 70  // ...and about this long when everyone plays at once
	FlySlack   = 80  // a shot's watchers get this long past its flight
	CardTime   = 200 // the scorecard between holes
	OverTime   = 450 // the final scorecard
	EmptyTime  = 300 // a round with nobody at it ends
	AwayThink  = 15  // a bot standing in for someone swings this soon
	clockTimes = [...]int{0, 30, 45, 60, 90}
	gimmeFeet  = [...]float64{0, 2, 4}
)

// Entry is a course the room can play.
type Entry struct {
	Num    int
	Name   string
	Author string
	C      *course.Course
}

// Library is where a room finds its courses.
type Library interface {
	Course(num int) *Entry // nil: no such course
	First() *Entry         // the course a fresh room plays
}

// Seat is one player's place.
type Seat struct {
	Used    bool
	Name    string
	Human   bool // a person holds it
	Conn    bool // ...and their link is up
	Away    bool // a bot plays for them
	Tier    int
	Ball    course.Pt
	Lie     sim.Lie
	Strokes int  // this hole
	In      bool // done with this hole
	Card    [proto.MaxHoles]int
	Sub     int
	Club    int
	Heading float64 // where its view looks
	Aim     float64 // where its aim mark points
	Shot    *Shot
	Until   int64 // the clock's end
	Think   int64 // when a bot swings
	Misses  int   // clocks run out in a row
	Msg     int
	MsgVal  int
	MsgN    int
	MsgAt   int64    // when it was said
	Said    []string // the commentary's words for it
	Left    bool     // its player gave it up (a bot holds the card for them)
}

// Shot is a stroke in the air: it is over when everyone who should see it
// has, or at End.
type Shot struct {
	SID     byte
	Seat    int
	From    course.Pt
	Lie     sim.Lie
	Heading float64 // the view it is seen in
	Putt    bool    // ...which is the putting view
	Putter  bool    // the putter swung
	Res     *sim.Result
	Wait    map[int]bool // who is still watching it: seats, and spectators' ids
	End     int64
}

// Game is a room's state.
type Game struct {
	Phase int
	Set   [proto.NSettings]int
	Entry *Entry
	Seats [proto.Seats]Seat
	Host  int // the host's seat (-1: none)
	Turn  int // whose turn (-1: none, or all play at once)
	J     int64
	Dev   bool

	Holes   []int // the round: indices into the course's holes
	At      int   // which of them is being played
	Wind    course.Pt
	WindMph int
	order   []int // who tees off first
	sid     byte
	until   int64 // the scorecard's end
	empty   int64 // since when nobody is here (0: somebody is)
	lastMsg int   // the seat whose message is newest
	done    map[int]bool
	lib     Library
	rng     *rand.Rand
	Epoch   int // counts rounds and holes: a view from an older one is stale

	watch  map[int]bool // the spectators, by id (proto.Seats and up)
	lag    map[int]bool // ...those a shot is not held for: they let one run out
	follow int          // the seat the spectators follow when all play at once (-1: to be picked)

	talk    []string // the commentary's line, long to short (talk.go)
	talkAt  int64
	waiting [][]string
	came    map[int]arrival // spectators not spoken of yet
}

// Defaults are a fresh room's settings.
func Defaults() [proto.NSettings]int {
	var s [proto.NSettings]int
	s[proto.SetBots] = 3
	s[proto.SetWind] = 1
	s[proto.SetClock] = 3
	s[proto.SetGimme] = 1
	return s
}

// New makes a room's game.
func New(seed uint64, set [proto.NSettings]int, lib Library) *Game {
	g := &Game{Set: set, lib: lib, Host: -1, Turn: -1, follow: -1, watch: map[int]bool{}, lag: map[int]bool{}, came: map[int]arrival{}, rng: rand.New(rand.NewPCG(seed, seed^0xC0FFEE))}
	g.Entry = lib.First()
	return g
}

// Hole is the hole being played (nil in the waiting room).
func (g *Game) Hole() *course.Hole {
	if g.Phase == proto.PhWait || g.At >= len(g.Holes) {
		return nil
	}
	return &g.Entry.C.Holes[g.Holes[g.At]]
}

// Together says everyone plays the hole at once.
func (g *Game) Together() bool { return g.Set[proto.SetPlay] == proto.PlayTogether }

// Humans counts the people whose links are up.
func (g *Game) Humans() int {
	n := 0
	for i := range g.Seats {
		if s := &g.Seats[i]; s.Used && s.Human && s.Conn {
			n++
		}
	}
	return n
}

func clean(name string) string {
	name = strings.ToUpper(strings.TrimSpace(name))
	if len(name) > proto.NameLen {
		name = name[:proto.NameLen]
	}
	return name
}

// Join seats a person: in their old seat if they have one, in a free one,
// or in a bot's (its card becomes theirs). -1: the room is full.
func (g *Game) Join(name string) int {
	name = clean(name)
	for i := range g.Seats {
		if s := &g.Seats[i]; s.Used && s.Human && s.Name == name {
			s.Conn = true
			g.back(i)
			g.rehost()
			return i
		}
	}
	// the seat they gave up, if its card is still there; a free one; a
	// bot's; one somebody else gave up
	seat := g.find(func(s *Seat) bool { return s.Used && s.Left && s.Name == name })
	if seat < 0 {
		seat = g.find(func(s *Seat) bool { return !s.Used })
	}
	if seat < 0 {
		seat = g.find(func(s *Seat) bool { return !s.Human && !s.Left })
	}
	if seat < 0 {
		seat = g.find(func(s *Seat) bool { return !s.Human })
	}
	if seat < 0 {
		return -1
	}
	if g.Phase == proto.PhPlay {
		g.later(sayJoin(name))
	}
	if g.Seats[seat].Used {
		s := &g.Seats[seat]
		s.Name, s.Human, s.Conn, s.Left = name, true, true, false
		g.back(seat)
		g.rehost()
		return seat
	}
	s := &g.Seats[seat]
	*s = Seat{Used: true, Name: name, Human: true, Conn: true}
	if g.Phase != proto.PhWait {
		// late: the holes already played count two over par
		c := g.Entry.C
		for i := 0; i < g.At && i < len(g.Holes); i++ {
			s.Card[i] = c.Holes[g.Holes[i]].Par + 2
		}
		if g.Phase == proto.PhPlay {
			g.tee(seat)
			if g.Together() {
				g.aim(seat)
			} else if g.Turn < 0 {
				g.next()
			}
		} else if g.At < len(g.Holes) {
			s.Card[g.At] = c.Holes[g.Holes[g.At]].Par + 2
			s.In, s.Sub = true, proto.SsIn
		}
	}
	g.rehost()
	return seat
}

// find is the first seat ok says yes to, or -1.
func (g *Game) find(ok func(*Seat) bool) int {
	for i := range g.Seats {
		if ok(&g.Seats[i]) {
			return i
		}
	}
	return -1
}

// back puts a person in charge of their seat again: the bot that stood in
// makes no stroke it was about to, and the clock starts afresh.
func (g *Game) back(seat int) {
	s := &g.Seats[seat]
	if s.Sub == proto.SsAim && s.Think > 0 {
		s.Think = 0
		s.Until = g.clock()
	}
	s.Away, s.Misses = false, 0
}

// Watch adds a spectator: id is proto.Seats or more. A shot in the air is
// not held for them.
func (g *Game) Watch(id int, name string) {
	g.watch[id] = true
	if name = clean(name); name != "" {
		g.came[id] = arrival{name, g.J}
	}
}

// Unwatch takes a spectator away.
func (g *Game) Unwatch(id int) {
	delete(g.watch, id)
	delete(g.lag, id)
	delete(g.came, id)
	g.forget(id)
}

// Sit takes a spectator to a seat: -1, and still watching, if there is
// none. A shot in the air waits for them where it did.
func (g *Game) Sit(id int, name string) int {
	if clean(name) == "" {
		return -1
	}
	seat := g.Join(name)
	if seat >= 0 {
		g.swap(id, seat)
		delete(g.watch, id)
		delete(g.lag, id)
		delete(g.came, id)
	}
	return seat
}

// Stand makes the player in seat a spectator.
func (g *Game) Stand(seat, id int) {
	name := g.Seats[seat].Name
	g.Watch(id, name)
	g.swap(seat, id)
	g.Leave(seat)
}

// swap has every shot that waits for one viewer wait for another instead.
func (g *Game) swap(from, to int) {
	for i := range g.Seats {
		if sh := g.Seats[i].Shot; sh != nil && sh.Wait[from] {
			delete(sh.Wait, from)
			sh.Wait[to] = true
		}
	}
}

// SetConn notes a seat's link going down or coming back. A person whose
// link is down is played for until they return.
func (g *Game) SetConn(seat int, up bool) {
	if seat < 0 || !g.Seats[seat].Used {
		return
	}
	s := &g.Seats[seat]
	s.Conn = up
	if up {
		g.back(seat)
		g.rehost()
		return
	}
	if g.Phase == proto.PhWait {
		*s = Seat{}
	} else {
		s.Away = true
		if s.Sub == proto.SsAim {
			s.Think = g.J + int64(AwayThink)
		}
		g.forget(seat)
	}
	g.rehost()
}

// Leave gives a seat up for good: a bot keeps its card.
func (g *Game) Leave(seat int) {
	if seat < 0 || !g.Seats[seat].Used {
		return
	}
	s := &g.Seats[seat]
	if g.Phase == proto.PhWait {
		*s = Seat{}
	} else {
		s.Human, s.Conn, s.Away, s.Left = false, false, false, true
		s.Tier = 2
		if s.Sub == proto.SsAim {
			s.Think = g.J + int64(AwayThink)
		}
		g.forget(seat)
	}
	g.rehost()
}

// forget stops every shot waiting for seat (or a spectator) to watch it.
func (g *Game) forget(seat int) {
	for i := range g.Seats {
		if sh := g.Seats[i].Shot; sh != nil && sh.Wait[seat] {
			delete(sh.Wait, seat)
			if len(sh.Wait) == 0 {
				sh.End = min(sh.End, g.J+10) // nobody left to see it
			}
		}
	}
	delete(g.done, seat)
}

// rehost keeps the host a person who is here.
func (g *Game) rehost() {
	if g.Host >= 0 {
		if s := &g.Seats[g.Host]; s.Used && s.Human && s.Conn {
			return
		}
	}
	g.Host = -1
	for i := range g.Seats {
		if s := &g.Seats[i]; s.Used && s.Human && s.Conn {
			g.Host = i
			return
		}
	}
}

func (g *Game) clock() int64 {
	if t := clockTimes[g.Set[proto.SetClock]]; t > 0 {
		return g.J + int64(t*Hz)
	}
	return 0
}

// SetSetting changes a setting: the host's, in the waiting room.
func (g *Game) SetSetting(seat, which, value int) {
	if seat < 0 || seat != g.Host || g.Phase != proto.PhWait || which < 0 || which >= proto.NSettings {
		return
	}
	if value < 0 || value >= len(settings[which].choices) {
		return
	}
	g.Set[which] = value
}

// SetCourse picks the course: the host's, in the waiting room.
func (g *Game) SetCourse(seat, num int) {
	if seat < 0 || seat != g.Host || g.Phase != proto.PhWait {
		return
	}
	if e := g.lib.Course(num); e != nil {
		g.Entry = e
	}
}

// Start begins the round: the host's.
func (g *Game) Start(seat int) {
	if seat < 0 || seat != g.Host || g.Phase != proto.PhWait {
		return
	}
	if e := g.lib.Course(g.Entry.Num); e != nil {
		g.Entry = e // the newest version
	}
	c := g.Entry.C
	n := len(c.Holes)
	g.Holes = g.Holes[:0]
	from, to := 0, n
	switch g.Set[proto.SetHoles] {
	case proto.HolesFront:
		to = min(n, 9)
	case proto.HolesBack:
		if n > 9 {
			from = 9
		}
	case proto.HolesThree:
		from = g.rng.IntN(max(1, n-2))
		to = min(n, from+3)
	}
	for i := from; i < to; i++ {
		g.Holes = append(g.Holes, i)
	}
	// bots fill the seats the setting asks for
	people := 0
	for i := range g.Seats {
		if g.Seats[i].Used {
			people++
		}
	}
	bots := min(g.Set[proto.SetBots], proto.Seats-people)
	names := append([]string(nil), botNames...)
	g.rng.Shuffle(len(names), func(a, b int) { names[a], names[b] = names[b], names[a] })
	for i := range g.Seats {
		s := &g.Seats[i]
		if s.Used {
			s.Card = [proto.MaxHoles]int{}
			continue
		}
		if bots == 0 {
			continue
		}
		bots--
		tier := g.Set[proto.SetSkill] - 1
		if tier < 0 {
			tier = g.rng.IntN(len(bot.Tiers))
		}
		*s = Seat{Used: true, Name: names[bots], Tier: tier}
	}
	g.order = g.order[:0]
	for i := range g.Seats {
		if g.Seats[i].Used {
			g.order = append(g.order, i)
		}
	}
	g.At = 0
	quiet(g)
	g.startHole()
}

var botNames = []string{"BOGEY", "MULLIGAN", "DIVOT", "FORE", "CHIP", "WEDGE", "BIRDIE", "CADDIE", "SHANK", "DORMIE"}

func (g *Game) startHole() {
	g.Phase = proto.PhPlay
	g.Epoch++
	g.Turn, g.follow = -1, -1
	mph := 0
	switch g.Set[proto.SetWind] {
	case 1:
		mph = g.rng.IntN(10)
	case 2:
		mph = 5 + g.rng.IntN(16)
	}
	g.WindMph = mph
	g.Wind = course.Dir(g.rng.Float64() * 2 * math.Pi).Mul(float64(mph) * sim.MPH)
	for i := range g.Seats {
		if g.Seats[i].Used {
			g.tee(i)
		}
	}
	h := g.Hole()
	g.now(sayHole(g.Holes[g.At]+1, h.Par, h.Yards()))
	if g.At > 0 {
		g.later(g.lead(g.At, false))
	}
	if g.Together() {
		for i := range g.Seats {
			if g.Seats[i].Used {
				g.aim(i)
			}
		}
		return
	}
	g.next()
}

// hole is the hole as it is played: its greens flat if the room says so.
func (g *Game) hole() *course.Hole { return g.Hole() }

func (g *Game) slopeOff() bool { return g.Set[proto.SetGreens] == 1 }

// tee puts a seat's ball on the tee.
func (g *Game) tee(seat int) {
	s := &g.Seats[seat]
	h := g.Hole()
	s.Ball, s.Lie, s.Strokes, s.In, s.Sub, s.Shot = h.Tee, sim.LieTee, 0, false, proto.SsWait, nil
	s.Msg, s.Said = proto.MsgNone, nil
}

// aim starts a seat choosing its shot: the caddie's club and line, the
// clock, and for a bot the moment it swings.
func (g *Game) aim(seat int) {
	s := &g.Seats[seat]
	h := g.playHole()
	s.Sub = proto.SsAim
	s.Club, s.Heading = bot.Caddie(h, s.Ball, s.Lie, g.Wind)
	if s.Lie == sim.LieGreen {
		s.Club, s.Heading = sim.Putter, s.Ball.Heading(h.Pin)
	}
	s.Aim = s.Heading
	s.Until = g.clock()
	s.Think = 0
	if !s.Human || s.Away {
		think := BotThink
		if g.Together() {
			think = BotPace/2 + g.rng.IntN(BotPace)
		}
		if s.Away {
			think = AwayThink
		}
		s.Think = g.J + int64(think)
	}
}

// playHole is the hole the ball is simulated on: the real one, or a copy
// with flat greens.
func (g *Game) playHole() *course.Hole {
	h := g.Hole()
	if g.slopeOff() && h.Slope != nil {
		flat := *h
		flat.Slope = nil
		return &flat
	}
	return h
}

// next gives the turn to whoever plays next: those yet to tee off, in
// order; then the ball farthest from the hole. With nobody left the hole
// is over.
func (g *Game) next() {
	h := g.Hole()
	pick, far := -1, -1.0
	for _, i := range g.order {
		if s := &g.Seats[i]; s.Used && !s.In && s.Strokes == 0 {
			pick = i
			break
		}
	}
	if pick < 0 {
		for i := range g.Seats {
			s := &g.Seats[i]
			if !s.Used || s.In {
				continue
			}
			if d := s.Ball.Dist(h.Pin); d > far {
				pick, far = i, d
			}
		}
	}
	g.Turn = pick
	if pick < 0 {
		g.endHole()
		return
	}
	g.aim(pick)
	g.talkPutt(pick)
}

func (g *Game) endHole() {
	g.Turn = -1
	// the next tee's order: this hole's best first
	sort.SliceStable(g.order, func(a, b int) bool {
		return g.Seats[g.order[a]].Card[g.At] < g.Seats[g.order[b]].Card[g.At]
	})
	g.done = map[int]bool{}
	if g.At+1 >= len(g.Holes) {
		g.Phase = proto.PhOver
		g.later(g.lead(len(g.Holes), true))
		g.until = g.J + int64(OverTime)
		return
	}
	g.Phase = proto.PhCard
	g.until = g.J + int64(CardTime)
}

// Done says a seat has seen the scorecard; when everyone here has, the
// game goes on.
func (g *Game) Done(seat int) {
	if g.Phase != proto.PhCard && g.Phase != proto.PhOver || seat < 0 {
		return
	}
	g.done[seat] = true
	for i := range g.Seats {
		if s := &g.Seats[i]; s.Used && s.Human && s.Conn && !g.done[i] {
			return
		}
	}
	g.until = g.J
}

// reset takes the room back to the waiting room: people keep their seats.
func (g *Game) reset() {
	g.Phase, g.Turn, g.At, g.follow = proto.PhWait, -1, 0, -1
	quiet(g)
	g.Epoch++
	g.Holes = g.Holes[:0]
	for i := range g.Seats {
		s := &g.Seats[i]
		if !s.Used || !s.Human || !s.Conn {
			*s = Seat{}
			continue
		}
		*s = Seat{Used: true, Name: s.Name, Human: true, Conn: true}
	}
	g.rehost()
}

// SetClub notes the club a seat picked (the others see it).
func (g *Game) SetClub(seat, club int) {
	if s := g.aiming(seat); s != nil && club >= 0 && club < len(sim.Clubs) {
		s.Club = club
		s.Misses = 0
	}
}

// SetAim notes where a seat's aim mark points.
func (g *Game) SetAim(seat int, heading float64) {
	if s := g.aiming(seat); s != nil {
		s.Aim = heading
		s.Misses = 0
	}
}

// TurnView turns a seat's view a step left (-1) or right (1). The green's
// view always faces the cup.
func (g *Game) TurnView(seat, dir int, step func(heading float64, dir int) float64) {
	if s := g.aiming(seat); s != nil && s.Lie != sim.LieGreen {
		s.Heading = step(s.Heading, dir)
		s.Aim = s.Heading
		s.Misses = 0
	}
}

// aiming is the seat if it may act on its shot now.
func (g *Game) aiming(seat int) *Seat {
	if g.Phase != proto.PhPlay || seat < 0 || seat >= proto.Seats {
		return nil
	}
	s := &g.Seats[seat]
	if !s.Used || s.Sub != proto.SsAim || (!g.Together() && g.Turn != seat) {
		return nil
	}
	return s
}

// Swing plays a seat's stroke: power 0-120 of the bar, snap -100..100.
func (g *Game) Swing(seat, club int, heading float64, power, snap int) {
	s := g.aiming(seat)
	if s == nil || club < 0 || club >= len(sim.Clubs) {
		return
	}
	s.Misses = 0
	s.Away = false
	g.swing(seat, sim.Swing{Club: club, Heading: heading,
		Power: float64(max(0, min(power, 120))) / 100,
		Snap:  float64(max(-100, min(snap, 100))) / 100})
}

func (g *Game) swing(seat int, sw sim.Swing) {
	s := &g.Seats[seat]
	h := g.playHole()
	if sw.Club == sim.Putter {
		sw.PuttMax = float64(bot.PuttScale(s.Ball.Dist(h.Pin))) / 3
	}
	g.sid++
	if g.sid == 0 {
		g.sid = 1
	}
	res := sim.Shot(h, s.Ball, s.Lie, sw, sim.Cond{Wind: g.Wind, Seed: g.rng.Uint64()})
	sh := &Shot{SID: g.sid, Seat: seat, From: s.Ball, Lie: s.Lie, Heading: s.Heading, Putt: s.Lie == sim.LieGreen,
		Putter: sw.Club == sim.Putter, Res: res, Wait: map[int]bool{}}
	sh.End = g.J + int64(res.Time*Hz) + int64(FlySlack)
	for i := range g.Seats {
		o := &g.Seats[i]
		if o.Used && o.Human && o.Conn && (!g.Together() || i == seat) {
			sh.Wait[i] = true
		}
	}
	for id := range g.watch {
		if !g.lag[id] && (!g.Together() || g.followed() == seat) {
			sh.Wait[id] = true
		}
	}
	if len(sh.Wait) == 0 {
		// nobody to watch: over when the ball would stop (sooner when all
		// play at once: nobody sees it)
		sh.End = g.J + int64(res.Time*Hz) + 10
		if g.Together() {
			sh.End = g.J + 10
		}
	}
	s.Club = sw.Club
	s.Shot, s.Sub = sh, proto.SsFly
}

// Played says a seat, or a spectator, has watched shot sid to its end.
func (g *Game) Played(seat int, sid byte) {
	delete(g.lag, seat)
	for i := range g.Seats {
		if sh := g.Seats[i].Shot; sh != nil && sh.SID == sid {
			delete(sh.Wait, seat)
			if len(sh.Wait) == 0 {
				g.land(i)
			}
		}
	}
}

// land ends a seat's shot: the ball lies where it went, the strokes are
// counted, and the turn moves on.
func (g *Game) land(seat int) {
	s := &g.Seats[seat]
	sh := s.Shot
	if sh == nil {
		return
	}
	h := g.Hole()
	s.Shot = nil
	res := sh.Res
	var pen int
	s.Ball, s.Lie, pen = sim.Settle(h, sh.From, sh.Lie, res)
	s.Strokes += 1 + pen
	s.Sub = proto.SsWait
	msg := proto.MsgRough
	switch {
	case res.Holed:
		msg = proto.MsgHoled
		switch d := s.Strokes - h.Par; {
		case s.Strokes == 1:
			msg = proto.MsgAce
		case d <= -3:
			msg = proto.MsgAlbatross
		case d == -2:
			msg = proto.MsgEagle
		case d == -1:
			msg = proto.MsgBirdie
		case d == 0:
			msg = proto.MsgPar
		case d == 1:
			msg = proto.MsgBogey
		case d == 2:
			msg = proto.MsgDouble
		}
		g.finish(seat)
	case res.Out:
		msg = proto.MsgOut
	case res.Water:
		msg = proto.MsgWater
	default:
		switch s.Lie {
		case sim.LieFairway:
			msg = proto.MsgFairway
		case sim.LieSand:
			msg = proto.MsgSand
		case sim.LieGreen:
			msg = proto.MsgGreen
		}
		for _, e := range res.Events {
			if e.Kind == sim.EvTree && s.Lie != sim.LieGreen {
				msg = proto.MsgTree
			}
		}
	}
	if !s.In {
		most := 2*h.Par + 2
		switch feet := gimmeFeet[g.Set[proto.SetGimme]]; {
		case s.Strokes < most && s.Lie == sim.LieGreen && s.Ball.Dist(h.Pin)*3 <= feet:
			s.Strokes++
			msg = proto.MsgGimme
			g.finish(seat)
		case s.Strokes >= most:
			s.Strokes = most
			msg = proto.MsgPickUp
			g.finish(seat)
		}
	}
	s.Msg, s.MsgVal = msg, int(math.Round(res.Total))
	s.MsgN++
	s.MsgAt = g.J
	g.lastMsg = seat
	g.talkShot(seat, sh, msg)
	if g.Together() {
		if !s.In {
			g.aim(seat)
			return
		}
		for i := range g.Seats {
			if o := &g.Seats[i]; o.Used && !o.In {
				return
			}
		}
		g.endHole()
		return
	}
	g.next()
}

func (g *Game) finish(seat int) {
	s := &g.Seats[seat]
	s.In, s.Sub = true, proto.SsIn
	s.Card[g.At] = s.Strokes
}

// Advance runs the clock n ticks.
func (g *Game) Advance(n int) {
	for ; n > 0; n-- {
		g.J++
		g.tick()
		g.talkTick()
	}
}

func (g *Game) tick() {
	// a round with nobody at it ends
	if g.Phase != proto.PhWait {
		if g.Humans() > 0 || len(g.watch) > 0 {
			g.empty = 0
		} else if g.empty == 0 {
			g.empty = g.J
		} else if g.J-g.empty > int64(EmptyTime) {
			g.reset()
			return
		}
	}
	switch g.Phase {
	case proto.PhCard:
		if g.J >= g.until {
			g.At++
			g.startHole()
		}
	case proto.PhOver:
		if g.J >= g.until {
			g.reset()
		}
	case proto.PhPlay:
		for i := range g.Seats {
			s := &g.Seats[i]
			if !s.Used {
				continue
			}
			switch s.Sub {
			case proto.SsFly:
				if g.J >= s.Shot.End {
					for id := range s.Shot.Wait {
						if id >= proto.Seats {
							g.lag[id] = true // (until they see one to its end)
						}
					}
					g.land(i)
				}
			case proto.SsAim:
				if !g.Together() && g.Turn != i {
					continue
				}
				switch {
				case s.Think > 0 && g.J >= s.Think:
					g.botSwing(i)
				case s.Think == 0 && s.Until > 0 && g.J >= s.Until:
					// the clock ran out: the caddie swings; twice running
					// and a bot plays on for them
					s.Misses++
					if s.Misses >= 2 {
						s.Away = true
					}
					g.botSwing(i)
					s.Msg, s.MsgN, s.MsgAt = proto.MsgClock, s.MsgN+1, g.J
					g.lastMsg = i
					s.Said = sayClock(s.Name)
					if !g.Together() {
						g.now(s.Said)
					}
				}
			}
		}
	}
}

func (g *Game) botSwing(seat int) {
	s := &g.Seats[seat]
	tier := s.Tier
	if s.Human {
		tier = 1 // whoever stands in for a person is no star
	}
	h := g.playHole()
	plan := bot.Plan(h, s.Ball, s.Lie, g.Wind, tier)
	s.Heading = plan.Heading
	if s.Lie == sim.LieGreen {
		s.Heading = s.Ball.Heading(h.Pin)
	}
	s.Aim = plan.Heading
	g.swing(seat, bot.Swing(plan, tier, g.rng))
}

// Subject is the seat whose ball a viewer in seat (or -1, watching)
// follows: -1 for none.
func (g *Game) Subject(seat int) int {
	if g.Phase != proto.PhPlay {
		return -1
	}
	if !g.Together() {
		return g.Turn
	}
	if seat < 0 {
		return g.followed()
	}
	if g.Seats[seat].Used && !g.Seats[seat].In {
		return seat
	}
	return -1
}

// followed is the seat spectators follow when all play at once: a person if
// there is one, till they are in, then the next.
func (g *Game) followed() int {
	if g.Phase != proto.PhPlay {
		return -1
	}
	playing := func(s *Seat) bool { return s.Used && !s.In }
	if g.follow < 0 || !playing(&g.Seats[g.follow]) {
		g.follow = g.find(func(s *Seat) bool { return playing(s) && s.Human && s.Conn })
		if g.follow < 0 {
			g.follow = g.find(playing)
		}
	}
	return g.follow
}

// Spec is what a view of a seat's ball is drawn from.
type Spec struct {
	Hole    *course.Hole
	Epoch   int
	Ball    course.Pt
	Heading float64
	Putt    bool
	Aim     float64
}

// Spec is the view of subject's ball: where it lies, or while its shot is
// in the air, where it was struck from.
func (g *Game) Spec(subject int) (Spec, bool) {
	h := g.Hole()
	if h == nil || subject < 0 || !g.Seats[subject].Used {
		return Spec{Hole: h, Epoch: g.Epoch}, false
	}
	s := &g.Seats[subject]
	sp := Spec{Hole: h, Epoch: g.Epoch, Ball: s.Ball, Heading: s.Heading, Putt: s.Lie == sim.LieGreen, Aim: s.Aim}
	if sh := s.Shot; sh != nil {
		sp.Ball, sp.Heading, sp.Putt = sh.From, sh.Heading, sh.Putt
	}
	if sp.Putt {
		sp.Heading = sp.Ball.Heading(h.Pin)
	}
	return sp, true
}
