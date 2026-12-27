package game

import (
	"fmt"
	"math"
	"strings"

	"fujigolf/internal/proto"
	"fujigolf/internal/sim"
)

// The commentary: one line about the round at a time, in the server's
// words. A line is written in several lengths, the longest first, the last
// of them in TextMin letters or fewer: each client gets the longest that
// fits its row. Capitals, digits and , . : ' + - only: every machine's font
// has those, or something for them.

// TalkHold is how long a line stands before one that can wait follows it,
// in ticks.
var TalkHold = int64(35)

// maxWaiting is how many lines wait their turn; the oldest gives way.
const maxWaiting = 2

// Fit is the longest of a line's forms that fits width letters.
func Fit(forms []string, width int) string {
	for _, f := range forms {
		if len(f) <= width {
			return f
		}
	}
	return ""
}

// Talk is the line now, for a row of width letters. A seat that plays at
// the same time as everyone reads what its own last shot did until there is
// something newer to say about the others.
func (g *Game) Talk(seat, width int) string {
	if g.Phase == proto.PhWait {
		return ""
	}
	if g.Together() && seat >= 0 && g.Seats[seat].MsgAt > g.talkAt {
		return Fit(g.Seats[seat].Said, width)
	}
	return Fit(g.talk, width)
}

func (g *Game) show(forms []string) { g.talk, g.talkAt = forms, g.J }

// now says a line at once; what was waiting is old news.
func (g *Game) now(forms []string) {
	g.waiting = nil
	g.show(forms)
}

// later says a line when the one that stands has been read.
func (g *Game) later(forms []string) {
	last := g.talk
	if n := len(g.waiting); n > 0 {
		last = g.waiting[n-1]
	}
	if len(last) > 0 && last[0] == forms[0] {
		return
	}
	g.waiting = append(g.waiting, forms)
	if len(g.waiting) > maxWaiting {
		g.waiting = g.waiting[1:]
	}
}

// arrival is a spectator who has just come, or got up from a seat.
type arrival struct {
	name string
	at   int64
}

// StayTime is how long a spectator has been there when they are spoken of:
// someone who gets up to leave the room is one for a moment too.
const StayTime = 20

// talkTick brings the next line on.
func (g *Game) talkTick() {
	for id, a := range g.came {
		if g.J-a.at >= StayTime {
			delete(g.came, id)
			if g.Phase == proto.PhPlay { // (the cards have the scores to speak of)
				g.later(sayWatch(a.name))
			}
		}
	}
	if len(g.waiting) > 0 && (len(g.talk) == 0 || g.J-g.talkAt >= TalkHold) {
		g.show(g.waiting[0])
		g.waiting = g.waiting[1:]
	}
}

func quiet(g *Game) { g.talk, g.waiting = nil, nil }

func plural(n int, one, many string) string {
	if n == 1 {
		return "1 " + one
	}
	return fmt.Sprintf("%d %s", n, many)
}

func parText(d int) string {
	if d == 0 {
		return "EVEN PAR"
	}
	return fmt.Sprintf("%+d", d)
}

func sayHole(num, par, yards int) []string {
	return []string{
		fmt.Sprintf("HOLE %d: A PAR %d OF %d YARDS", num, par, yards),
		fmt.Sprintf("HOLE %d, PAR %d, %d YDS", num, par, yards),
		fmt.Sprintf("HOLE %d, PAR %d", num, par),
	}
}

// sayLead is where the round stands: the seats in front and by how much.
func sayLead(names []string, toPar, by int, over bool) []string {
	switch {
	case len(names) == 0:
		return nil
	case len(names) == 1 && over && by > 0:
		return []string{
			fmt.Sprintf("%s WINS BY %s AT %s", names[0], plural(by, "STROKE", "STROKES"), parText(toPar)),
			fmt.Sprintf("%s WINS BY %d", names[0], by),
			names[0] + " WINS",
		}
	case len(names) == 1 && over:
		return []string{names[0] + " IS ROUND IN " + parText(toPar), names[0] + " IS IN"}
	case len(names) == 1 && by > 0:
		return []string{
			fmt.Sprintf("%s LEADS BY %s AT %s", names[0], plural(by, "STROKE", "STROKES"), parText(toPar)),
			fmt.Sprintf("%s LEADS BY %d", names[0], by),
			names[0] + " LEADS",
		}
	case len(names) == 1:
		return []string{names[0] + " STANDS AT " + parText(toPar), names[0] + ": " + strings.TrimSuffix(parText(toPar), " PAR")}
	case len(names) == 2 && over:
		return []string{
			fmt.Sprintf("%s AND %s TIE AT %s", names[0], names[1], parText(toPar)),
			fmt.Sprintf("%s, %s TIE", names[0], names[1]), "A TIE FOR FIRST",
		}
	case len(names) == 2:
		return []string{
			fmt.Sprintf("%s AND %s SHARE THE LEAD", names[0], names[1]),
			fmt.Sprintf("%s, %s LEAD", names[0], names[1]), "TWO IN THE LEAD",
		}
	case over:
		return []string{fmt.Sprintf("A TIE FOR FIRST: %d AT %s", len(names), parText(toPar)), "A TIE FOR FIRST"}
	}
	return []string{fmt.Sprintf("%d SHARE THE LEAD AT %s", len(names), parText(toPar)), fmt.Sprintf("%d IN THE LEAD", len(names))}
}

// sayPutt sets a putt up: what it is for. nil: nothing worth saying.
func sayPutt(name string, d, feet int) []string {
	what := map[int]string{-3: "ALBATROSS", -2: "EAGLE", -1: "BIRDIE", 0: "PAR", 1: "BOGEY"}[d]
	if what == "" {
		return nil
	}
	return []string{
		fmt.Sprintf("%s PUTTS FOR %s FROM %s", name, what, plural(feet, "FOOT", "FEET")),
		fmt.Sprintf("%s FOR %s, %d FT", name, what, feet),
		fmt.Sprintf("%s FOR %s", name, what),
		name + " PUTTS",
	}
}

func sayJoin(name string) []string {
	return []string{name + " JOINS THE ROUND", name + " JOINS"}
}

func sayClock(name string) []string {
	return []string{name + " IS OUT OF TIME", name + ": NO TIME"}
}

func sayWatch(name string) []string {
	return []string{name + " IS WATCHING", name + " WATCHES"}
}

// sayIn is a hole finished: strokes, against par d.
func sayIn(name string, hole, strokes, d, msg int) []string {
	tiny := fmt.Sprintf("%s: %d", name, strokes)
	what := ""
	switch msg {
	case proto.MsgAce:
		return []string{"A HOLE IN ONE FOR " + name, name + ": HOLE IN 1", tiny}
	case proto.MsgPickUp:
		return []string{fmt.Sprintf("%s PICKS UP AFTER %d STROKES", name, strokes), name + " PICKS UP", tiny}
	case proto.MsgGimme:
		return []string{fmt.Sprintf("%s IS GIVEN THE PUTT, IN FOR %d", name, strokes), fmt.Sprintf("GIMME, %s IN FOR %d", name, strokes), tiny}
	case proto.MsgPar:
		return []string{fmt.Sprintf("%s MAKES PAR ON HOLE %d", name, hole), name + " MAKES PAR", name + ": PAR"}
	case proto.MsgAlbatross:
		what = "AN ALBATROSS"
	case proto.MsgEagle:
		what = "AN EAGLE"
	case proto.MsgBirdie:
		what = "A BIRDIE"
	case proto.MsgBogey:
		what = "A BOGEY"
	case proto.MsgDouble:
		what = "A DOUBLE BOGEY"
	default:
		return []string{fmt.Sprintf("%s IS IN AT LAST, FOR %d", name, strokes), fmt.Sprintf("%s IS IN FOR %d", name, strokes), tiny}
	}
	return []string{fmt.Sprintf("%s FOR %s ON HOLE %d", what, name, hole), what + " FOR " + name, fmt.Sprintf("%s: %+d", name, d)}
}

// sayShot is a stroke that did not finish the hole. left is what is left
// to the pin: yards, or feet on the green.
func sayShot(name string, msg, lie int, putt, tee bool, went, left int) []string {
	yards := plural(left, "YARD", "YARDS")
	switch {
	case msg == proto.MsgWater:
		return []string{name + " FINDS THE WATER: A STROKE GONE", name + " IS IN THE WATER", name + ": WATER"}
	case msg == proto.MsgOut:
		return []string{name + " IS OUT OF BOUNDS: A STROKE GONE", name + " IS OUT OF BOUNDS", name + ": OUT"}
	case lie == proto.LieGreen && putt:
		return []string{fmt.Sprintf("%s MISSES, WITH %s LEFT", name, plural(left, "FOOT", "FEET")), fmt.Sprintf("%s MISSES, %d FT", name, left), name + " MISSES"}
	case lie == proto.LieGreen && left <= 8:
		return []string{fmt.Sprintf("%s PUTS IT CLOSE: %s AWAY", name, plural(left, "FOOT", "FEET")), fmt.Sprintf("%s IS CLOSE: %d FT", name, left), name + ": CLOSE"}
	case lie == proto.LieGreen:
		return []string{fmt.Sprintf("%s IS ON THE GREEN, %d FEET AWAY", name, left), fmt.Sprintf("%s: GREEN, %d FT", name, left), name + ": GREEN"}
	case msg == proto.MsgTree:
		return []string{fmt.Sprintf("%s HITS A TREE, %s OUT", name, yards), name + " HITS A TREE", name + ": TREE"}
	case lie == proto.LieSand:
		return []string{fmt.Sprintf("%s FINDS THE SAND, %s OUT", name, yards), fmt.Sprintf("%s: SAND, %s OUT", name, yards), fmt.Sprintf("%s: SAND, %d YDS", name, left), name + ": SAND"}
	case lie == proto.LieFairway && tee && went >= 280:
		return []string{fmt.Sprintf("A BIG DRIVE BY %s: %d YARDS", name, went), fmt.Sprintf("%s DRIVES %d", name, went), fmt.Sprintf("%s: %d", name, went)}
	case lie == proto.LieFairway:
		return []string{fmt.Sprintf("%s IS ON THE FAIRWAY, %s OUT", name, yards), fmt.Sprintf("%s: FAIRWAY, %s OUT", name, yards), fmt.Sprintf("%s: FAIRWAY, %d", name, left), name + " FAIRWAY"}
	}
	return []string{fmt.Sprintf("%s IS IN THE ROUGH, %s OUT", name, yards), fmt.Sprintf("%s: ROUGH, %s OUT", name, yards), fmt.Sprintf("%s: ROUGH, %d YDS", name, left), name + ": ROUGH"}
}

// SayWatching lists who is watching (some may have no name).
func SayWatching(names []string, count int) []string {
	if count == 0 {
		return nil
	}
	var forms []string
	for n := len(names); n > 0; n-- {
		f := "WATCHING: "
		for i, name := range names[:n] {
			if i > 0 {
				f += ", "
			}
			f += name
		}
		if more := count - n; more > 0 {
			f += fmt.Sprintf(" +%d", more)
		}
		forms = append(forms, f)
	}
	return append(forms, fmt.Sprintf("WATCHING: %d", count))
}

// talkShot is what the commentary makes of a stroke that has landed.
func (g *Game) talkShot(seat int, sh *Shot, msg int) {
	s := &g.Seats[seat]
	h := g.Hole()
	var forms []string
	if s.In {
		forms = sayIn(s.Name, g.Holes[g.At]+1, s.Strokes, s.Strokes-h.Par, msg)
	} else {
		left := s.Ball.Dist(h.Pin)
		if s.Lie == sim.LieGreen {
			left *= 3
		}
		forms = sayShot(s.Name, msg, int(s.Lie), sh.Putt, sh.Lie == sim.LieTee, s.MsgVal, max(1, int(math.Round(left))))
	}
	s.Said = forms
	if !g.Together() {
		g.now(forms)
	} else if s.In || msg == proto.MsgWater || msg == proto.MsgOut {
		g.later(forms) // many play at once: only what matters
	}
}

// talkPutt sets up the putt the turn has come to.
func (g *Game) talkPutt(seat int) {
	s := &g.Seats[seat]
	h := g.Hole()
	if s.Lie != sim.LieGreen {
		return
	}
	if f := sayPutt(s.Name, s.Strokes+1-h.Par, max(1, int(math.Round(s.Ball.Dist(h.Pin)*3)))); f != nil {
		g.later(f)
	}
}

// lead is where the round stands after the holes everyone has played.
func (g *Game) lead(holes int, over bool) []string {
	best, second := math.MaxInt, math.MaxInt
	var names []string
	for i := range g.Seats {
		s := &g.Seats[i]
		if !s.Used {
			continue
		}
		d := 0
		for k := 0; k < holes; k++ {
			d += s.Card[k] - g.Entry.C.Holes[g.Holes[k]].Par
		}
		switch {
		case d < best:
			best, second, names = d, best, []string{s.Name}
		case d == best:
			names = append(names, s.Name)
		case d < second:
			second = d
		}
	}
	by := 0
	if second != math.MaxInt {
		by = second - best
	}
	return sayLead(names, best, by, over)
}
