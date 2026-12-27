package game

import (
	"strings"
	"testing"

	"fujigolf/internal/proto"
)

const wid = proto.Seats + 1 // a spectator's id

func threeHoles(bots int, set func(*[proto.NSettings]int)) *Game {
	s := Defaults()
	s[proto.SetBots], s[proto.SetHoles], s[proto.SetClock] = bots, proto.HolesThree, 0
	if set != nil {
		set(&s)
	}
	return New(5, s, pondLib())
}

// TestNobodySeated: with only spectators in the room there is no host, and
// none of them can do a host's things.
func TestNobodySeated(t *testing.T) {
	g := threeHoles(2, nil)
	g.Watch(wid, "ANN")
	was := g.Set
	g.SetSetting(-1, proto.SetBots, 5)
	g.SetCourse(-1, 7)
	g.Start(-1)
	if g.Phase != proto.PhWait || g.Set != was || g.Host != -1 {
		t.Fatalf("a spectator is the host: phase %d host %d", g.Phase, g.Host)
	}
	seat := g.Sit(wid, "ANN")
	if seat != 0 || g.Host != 0 || len(g.watch) != 0 {
		t.Fatalf("seat %d host %d, %d watching", seat, g.Host, len(g.watch))
	}
	// the host stands: the next person is the host
	g.Join("BOB")
	g.Stand(0, wid)
	if g.Host != 1 || g.Seats[0].Used || !g.watch[wid] {
		t.Fatalf("host %d, seat 0 used %v", g.Host, g.Seats[0].Used)
	}
	g.Start(1)
	if g.Phase != proto.PhPlay {
		t.Fatal("the new host cannot start")
	}
}

// TestStandAndSit: a player who stands and sits again has their own card,
// in every phase of the round, and the bot that kept it swings no more.
func TestStandAndSit(t *testing.T) {
	g := threeHoles(3, nil)
	g.Join("ANN")
	g.Start(0)
	seen := map[int]bool{}
	for hole := 0; hole < 3; hole++ {
		run(t, g, 20000, func() bool {
			return g.Phase == proto.PhPlay && g.At == hole && g.Turn == 0 && g.Seats[0].Sub == proto.SsAim
		})
		card := g.Seats[0].Card
		g.Stand(0, wid)
		if s := g.Seats[0]; s.Human || s.Name != "ANN" || s.Think == 0 {
			t.Fatalf("hole %d: standing left %+v", hole, s)
		}
		seen[g.Phase] = true
		if got := g.Sit(wid, "ann"); got != 0 {
			t.Fatalf("hole %d: sat in %d", hole, got)
		}
		if s := g.Seats[0]; !s.Human || !s.Conn || s.Left || s.Think != 0 || s.Card != card || s.Sub != proto.SsAim {
			t.Fatalf("hole %d: sitting made %+v", hole, s)
		}
		was := g.sid
		g.Advance(BotThink + AwayThink + 20)
		if g.sid != was {
			t.Fatal("a bot swung for someone who had sat down")
		}
		g.Swing(0, 0, g.Seats[0].Aim, 80, 0)
		if g.Seats[0].Shot == nil {
			t.Fatal("no swing after sitting down")
		}
		// stand in the middle of the flight: the shot waits for the
		// spectator now, and then for the player again
		sh := g.Seats[0].Shot
		g.Stand(0, wid)
		if sh.Wait[0] || !sh.Wait[wid] {
			t.Fatalf("standing in flight: waits for %v", sh.Wait)
		}
		g.Sit(wid, "ANN")
		if !sh.Wait[0] || sh.Wait[wid] {
			t.Fatalf("sitting in flight: waits for %v", sh.Wait)
		}
		run(t, g, 20000, func() bool {
			if g.Phase == proto.PhPlay && g.Turn == 0 && g.Seats[0].Sub == proto.SsAim {
				g.botSwing(0)
			}
			return g.Phase != proto.PhPlay
		})
		seen[g.Phase] = true
		g.Stand(0, wid)
		if got := g.Sit(wid, "ANN"); got != 0 {
			t.Fatalf("on the card: sat in %d", got)
		}
	}
	if !seen[proto.PhPlay] || !seen[proto.PhCard] || !seen[proto.PhOver] {
		t.Errorf("phases %v", seen)
	}
	checkCards(t, g)
}

// TestFullRoom: eight people play; a ninth can only watch, till one stands.
// Somebody new takes a bot's card before one that a person may come back to.
func TestFullRoom(t *testing.T) {
	g := threeHoles(0, nil)
	for _, n := range []string{"A", "B", "C", "D", "E", "F", "G"} {
		g.Join(n)
	}
	g.Set[proto.SetBots] = 7
	g.Start(0) // seven people and a bot
	g.Stand(2, wid)
	if got := g.Join("NEW"); got != 7 {
		t.Fatalf("a newcomer sat in %d, not the bot's", got)
	}
	g.Watch(wid+1, "LATE")
	if got := g.Sit(wid+1, "LATE"); got != 2 {
		t.Fatalf("the last free card is 2, not %d", got)
	}
	if got := g.Sit(wid, "C"); got != -1 || !g.watch[wid] {
		t.Fatalf("a full room gave seat %d", got)
	}
	if g.Sit(wid, " ") != -1 {
		t.Fatal("somebody with no name sat down")
	}
}

// TestShotWaits: a shot is held for a spectator till they have seen it, no
// longer than its limit, and not at all for one who let one run out.
func TestShotWaits(t *testing.T) {
	g := threeHoles(1, nil)
	g.Join("ANN")
	g.Start(0)
	g.Watch(wid, "")
	strike := func() *Shot {
		t.Helper()
		for i := 0; i < 5000; i++ {
			for s := range g.Seats {
				if sh := g.Seats[s].Shot; sh != nil {
					return sh
				}
			}
			if g.Turn == 0 && g.Seats[0].Sub == proto.SsAim {
				g.Swing(0, 0, g.Seats[0].Aim, 60, 0)
				continue
			}
			g.Advance(1)
		}
		t.Fatal("nobody swings")
		return nil
	}
	sh := strike()
	g.Played(0, sh.SID)
	if g.Seats[sh.Seat].Shot != sh {
		t.Fatal("the shot was over before the spectator had seen it")
	}
	g.Played(wid, sh.SID)
	if g.Seats[sh.Seat].Shot != nil {
		t.Fatal("all have seen it, and it is not over")
	}
	sh = strike()
	g.Played(0, sh.SID)
	g.Advance(int(sh.End-g.J) + 1)
	if g.Seats[sh.Seat].Shot == sh {
		t.Fatal("held past its limit")
	}
	sh = strike()
	if sh.Wait[wid] {
		t.Fatal("held for a spectator who does not answer")
	}
	g.Played(wid, sh.SID)
	g.Played(0, sh.SID)
	sh = strike()
	if !sh.Wait[wid] {
		t.Fatal("not held for one who answers again")
	}
	g.Unwatch(wid)
	if sh.Wait[wid] {
		t.Fatal("held for one who has gone")
	}
}

// TestBotsForSpectators: the round goes on while somebody watches it, to its
// end, and stops when nobody does.
func TestBotsForSpectators(t *testing.T) {
	for _, play := range []int{proto.PlayTurns, proto.PlayTogether} {
		g := threeHoles(3, func(s *[proto.NSettings]int) { s[proto.SetPlay] = play })
		g.Join("ANN")
		g.Start(0)
		g.Stand(0, wid)
		follows := map[int]bool{}
		last := -1
		run(t, g, 60000, func() bool {
			if g.Phase == proto.PhPlay {
				f := g.Subject(-1)
				if f < 0 || g.Seats[f].In {
					t.Fatalf("play %d: follows %d", play, f)
				}
				if play == proto.PlayTogether && last >= 0 && f != last && !g.Seats[last].In && g.Seats[last].Strokes > 0 {
					t.Fatalf("left %d for %d in the middle of a hole", last, f)
				}
				last = f
				follows[f] = true
			}
			return g.Phase == proto.PhOver
		})
		if g.Phase != proto.PhOver {
			t.Fatalf("play %d: stopped in phase %d", play, g.Phase)
		}
		if len(follows) < 2 {
			t.Errorf("play %d: followed only %v", play, follows)
		}
		checkCards(t, g)
	}
	g := threeHoles(3, nil)
	g.Join("ANN")
	g.Start(0)
	g.Stand(0, wid)
	g.Unwatch(wid)
	g.Advance(EmptyTime + 50)
	if g.Phase != proto.PhWait {
		t.Error("a round nobody watches goes on")
	}
}

// TestTalk: the commentary through a round: something to say on every hole,
// each line up long enough to read unless a stroke has overtaken it, and
// nothing in the waiting room.
func TestTalk(t *testing.T) {
	g := threeHoles(3, nil)
	g.Join("ANN")
	if g.Talk(0, 40) != "" {
		t.Error("talk in the waiting room")
	}
	g.Start(0)
	last, at := "", int64(0)
	lines, quick, putts := 0, 0, 0
	g.Stand(0, wid)
	for i := 0; i < 60000 && (g.Phase != proto.PhOver || g.J <= g.until-int64(OverTime)+2*TalkHold); i++ {
		g.Advance(1)
		for s := range g.Seats { // the spectator sees each shot in its own time
			if sh := g.Seats[s].Shot; sh != nil && g.J >= sh.End-int64(FlySlack)+15 {
				g.Played(wid, sh.SID)
			}
		}
		if s := g.Talk(-1, 40); s != last {
			if s == "" {
				t.Fatalf("nothing after %q", last)
			}
			if g.J-at < TalkHold && last != "" {
				quick++
			}
			if strings.Contains(s, " PUTTS FOR ") {
				putts++
			}
			t.Logf("%5d %s", g.J, s)
			last, at = s, g.J
			lines++
		}
	}
	if lines < 25 || quick > lines/4 || putts < 3 {
		t.Errorf("%d lines, %d gone too soon, %d putts set up", lines, quick, putts)
	}
	g.Advance(OverTime)
	if g.Phase != proto.PhWait || g.Talk(-1, 40) != "" {
		t.Errorf("phase %d says %q", g.Phase, g.Talk(-1, 40))
	}
}

// TestGoneIsNotWatching: somebody who gets up and leaves the room is never
// said to be watching, and nobody's coming or going hides who won.
func TestGoneIsNotWatching(t *testing.T) {
	g := threeHoles(1, nil)
	g.Join("ANN")
	g.Join("BOB")
	g.Start(0)
	g.Stand(1, wid)
	g.Unwatch(wid)
	g.Stand(0, wid+1)
	said := map[string]bool{}
	won := ""
	for i := 0; i < 60000 && g.Phase != proto.PhWait; i++ {
		g.Advance(1)
		for s := range g.Seats {
			if sh := g.Seats[s].Shot; sh != nil {
				g.Played(wid+1, sh.SID)
			}
		}
		s := g.Talk(-1, 40)
		said[s] = true
		for _, forms := range g.waiting { // (a shot's result can take a waiting line's place)
			said[forms[0]] = true
		}
		if g.Phase == proto.PhOver {
			if g.J == g.until-int64(OverTime)+2*TalkHold {
				won = s
				g.Watch(wid+2, "CAROL")
			} else if won != "" && s != won {
				t.Fatalf("%q hides %q", s, won)
			}
		}
	}
	if said["BOB IS WATCHING"] || !said["ANN IS WATCHING"] || won == "" {
		t.Errorf("won %q; said %v", won, said)
	}
}

// TestOwnWords: a clock that runs out is said, and in a round played all at
// once a player reads their own last shot in the server's words.
func TestOwnWords(t *testing.T) {
	for _, play := range []int{proto.PlayTurns, proto.PlayTogether} {
		g := threeHoles(0, func(s *[proto.NSettings]int) { s[proto.SetPlay], s[proto.SetClock] = play, 1 })
		g.Join("ANN")
		g.Join("BOB")
		g.Start(0)
		late, own := false, false
		for i := 0; i < 4000; i++ {
			g.Advance(1)
			s := g.Talk(0, 40)
			late = late || s == "ANN IS OUT OF TIME"
			if late && s != "ANN IS OUT OF TIME" && strings.HasPrefix(s, "ANN ") || strings.HasSuffix(s, "BY ANN: 294 YARDS") {
				own = true
			}
			if g.Seats[0].Msg != proto.MsgNone && s == "" {
				t.Fatalf("play %d: a message (%d) with no words", play, g.Seats[0].Msg)
			}
		}
		if !late || !own {
			t.Errorf("play %d: out of time said %v, the shot said %v", play, late, own)
		}
	}
}
