package game

import (
	"math"

	"fujigolf/internal/bot"
	"fujigolf/internal/project"
	"fujigolf/internal/proto"
	"fujigolf/internal/sim"
)

// Viewer is who a STATE is for.
type Viewer struct {
	Seat   int             // -1: watching
	SV     byte            // the scene the server has for it
	Cam    *project.Camera // its view of the subject's ball (nil: none)
	Map    *project.Camera // its map of the hole (nil: none)
	CatLen int
	CatSum [2]byte
}

func put16(b []byte, off, v int) { b[off], b[off+1] = byte(v), byte(v>>8) }

// sixteenth is a heading relative to the view, in 16ths of a turn.
func sixteenth(heading, view float64) byte {
	a := math.Mod(heading-view, 2*math.Pi)
	if a < 0 {
		a += 2 * math.Pi
	}
	return byte(int(math.Round(a/(2*math.Pi)*16)) & 15)
}

func seatByte(s int) byte {
	if s < 0 {
		return proto.NoSeat
	}
	return byte(s)
}

// State is the STATE document for v.
func (g *Game) State(v Viewer) []byte {
	b := make([]byte, proto.StateLen)
	b[proto.OPhase] = byte(g.Phase)
	b[proto.OSeat] = seatByte(v.Seat)
	b[proto.OHost] = seatByte(g.Host)
	b[proto.OTurn] = seatByte(g.Turn)
	b[proto.OSV] = v.SV
	b[proto.OClock] = 0xFF
	copy(b[proto.OSet:], func() []byte {
		s := make([]byte, proto.NSettings)
		for i, x := range g.Set {
			s[i] = byte(x)
		}
		return s
	}())
	if e := g.Entry; e != nil {
		put16(b, proto.OCourse, e.Num)
		copy(b[proto.OCName:proto.OCName+proto.CourseName], e.Name)
		copy(b[proto.OCAuthor:proto.OCAuthor+proto.AuthorLen], e.Author)
		b[proto.OCPar], b[proto.OCHoles] = byte(e.C.Par()), byte(len(e.C.Holes))
	}
	put16(b, proto.OCatLen, v.CatLen)
	b[proto.OCatSum], b[proto.OCatSum+1] = v.CatSum[0], v.CatSum[1]

	h := g.Hole()
	subject := g.Subject(v.Seat)
	b[proto.OSubject] = seatByte(subject)
	b[proto.ORoundOf] = byte(len(g.Holes))
	b[proto.ORoundAt] = byte(g.At)
	if h != nil {
		b[proto.OHole] = byte(g.Holes[g.At] + 1)
		b[proto.OPar] = byte(h.Par)
		put16(b, proto.OYards, h.Yards())
		b[proto.OWindMph] = byte(g.WindMph)
	}
	for i, hi := range g.Holes {
		b[proto.OCardPar+i] = byte(g.Entry.C.Holes[hi].Par)
	}
	if subject >= 0 {
		s := &g.Seats[subject]
		sp, _ := g.Spec(subject)
		b[proto.OSub] = byte(s.Sub)
		ball, lie := s.Ball, s.Lie
		if s.Shot != nil {
			b[proto.OSID] = s.Shot.SID
			ball, lie = s.Shot.From, s.Shot.Lie
		}
		b[proto.OLie] = byte(lie)
		d := ball.Dist(h.Pin)
		if lie == sim.LieGreen {
			put16(b, proto.ODist, int(math.Round(d*3)))
			b[proto.OUnit] = 1
			b[proto.OPuttFt] = byte(bot.PuttScale(d))
		} else {
			put16(b, proto.ODist, int(math.Round(d)))
		}
		b[proto.OClub] = byte(s.Club)
		b[proto.OStroke] = byte(s.Strokes + 1)
		if g.WindMph > 0 {
			b[proto.OWindDir] = sixteenth(math.Atan2(g.Wind.X, g.Wind.Y), sp.Heading)
		}
		if h.Slope != nil && h.Slope.Pct > 0 && !g.slopeOff() {
			b[proto.OFallDir] = sixteenth(h.Slope.Dir*math.Pi/180, sp.Heading)
			b[proto.OFallPct] = byte(math.Round(h.Slope.Pct * 10))
		}
		if v.Cam != nil {
			x := int(math.Round(v.Cam.AimX(s.Aim, h.Pin) * proto.AimQuarter))
			put16(b, proto.OAimX, max(0, min(x, v.Cam.W*proto.AimQuarter-1)))
		}
		if s.Sub == proto.SsAim && s.Until > 0 {
			b[proto.OClock] = byte(max(0, min(250, int((s.Until-g.J+Hz-1)/Hz))))
		}
	}
	// the newest message: this seat's own when all play at once
	who := g.lastMsg
	if g.Together() && v.Seat >= 0 {
		who = v.Seat
	}
	if g.Phase != proto.PhWait && g.Seats[who].Used {
		s := &g.Seats[who]
		b[proto.OMsg], b[proto.OMsgSeat], b[proto.OMsgN] = byte(s.Msg), byte(who), byte(s.MsgN)
		put16(b, proto.OMsgVal, s.MsgVal)
	}
	for i := range g.Seats {
		s := &g.Seats[i]
		r := b[proto.OSeats+i*proto.SeatRec:]
		if !s.Used {
			continue
		}
		copy(r[proto.SName:proto.SName+proto.NameLen], s.Name)
		f := byte(proto.SfUsed)
		if s.Human {
			f |= proto.SfHuman
		}
		if s.Conn {
			f |= proto.SfConn
		}
		if s.Away {
			f |= proto.SfAway
		}
		if s.In {
			f |= proto.SfIn
		}
		r[proto.SFlags] = f
		r[proto.SStrokes] = byte(s.Strokes)
		r[proto.SSub] = byte(s.Sub)
		toPar, thru := 0, 0
		for k, hi := range g.Holes {
			if s.Card[k] > 0 {
				toPar += s.Card[k] - g.Entry.C.Holes[hi].Par
				thru++
				b[proto.OCard+i*proto.MaxHoles+k] = byte(s.Card[k])
			}
		}
		r[proto.SToPar], r[proto.SThru] = byte(int8(max(-128, min(127, toPar)))), byte(thru)
		if v.Map != nil && h != nil {
			ball := s.Ball
			if s.Shot != nil {
				ball = s.Shot.From
			}
			x, y, _, _ := v.Map.Project(ball.X, ball.Y, 0)
			put16(r, proto.SMapX, max(0, min(v.Map.W-1, int(x))))
			r[proto.SMapY] = byte(max(0, min(v.Map.H-1, int(y))))
		}
	}
	return b
}
