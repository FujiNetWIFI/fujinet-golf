package look

import (
	"errors"
	"image"
	"math"
	"strconv"
	"strings"

	"fujigolf/internal/course"
	"fujigolf/internal/proto"
	"fujigolf/internal/sim"
	"fujigolf/internal/vcs"
	"fujigolf/internal/view"
)

// Vcs says whether `as` is one of the Atari 2600's presets, and which
// television it has.
func Vcs(as string) (tele int, ok bool) {
	switch as {
	case "vcs":
		return vcs.NTSC, true
	case "vcspal":
		return vcs.PAL, true
	}
	return 0, false
}

// VcsScreen is the Atari 2600's screen with scene s on it as its client
// puts it there (internal/vcs): the picture's rows, the pin, the ball at
// rest.
func VcsScreen(s *view.Scene, tele int) (*vcs.Screen, error) {
	bands := make([]vcs.Band, len(s.Bands))
	for idx, band := range s.Bands {
		if len(band.Inks) != 2 {
			return nil, errors.New("vcs: a band of other than two inks")
		}
		bands[idx] = vcs.Band{Row: band.Row, Inks: [2]uint8{band.Inks[0], band.Inks[1]}}
	}
	scr := vcs.NewScreen(tele)
	if s.W != vcs.PicW || s.H != vcs.PicH {
		return nil, errors.New("vcs: not a picture of forty by eighty")
	}
	if err := scr.Picture(s.Slot, bands, s.PinX, s.PinY, s.PinH, s.BallX, s.BallY); err != nil {
		return nil, err
	}
	return scr, nil
}

// vcsPicture is the picture's eighty rows alone, a colour clock five by a
// scanline three (their shape), times a whole number that makes a row
// about `tall`.
func vcsPicture(s *view.Scene, tele, tall int) *image.RGBA {
	scr, err := VcsScreen(s, tele)
	if err != nil {
		return nil
	}
	scale := max(1, (tall+3)/6)
	return scr.Image(nil, 0, vcs.PicLines-1, 5*scale, 3*scale, 0)
}

// VcsOptions reads what an Atari 2600's whole screen shows besides the
// picture and its words: "golfer=POSE gauge=LEVEL mark=HEIGHT seat=N
// (another seat's shot) msg=TEXT yards=N clock=SECONDS".
func VcsOptions(with string) map[string]string {
	opt := map[string]string{}
	for _, word := range strings.Fields(strings.ReplaceAll(with, ",", " ")) {
		key, val, _ := strings.Cut(word, "=")
		opt[key] = val
	}
	return opt
}

// VcsWhole is the Atari 2600's whole screen for scene sc of hole h (its
// number holeNum), the ball at `ball`: the picture with what stands on it,
// and the two rows of words under it, as the game would have them.
func VcsWhole(h *course.Hole, holeNum int, sc *view.Scene, ball course.Pt, tele int, opt map[string]string) (*vcs.Screen, error) {
	num := func(key string, def int) int {
		if val, err := strconv.Atoi(opt[key]); err == nil {
			return val
		}
		return def
	}
	scr, err := VcsScreen(sc, tele)
	if err != nil {
		return nil, err
	}
	scr.Header(holeNum, h.Par, num("wind", 12), 1, num("clock", -1))
	dist := int(math.Round(ball.Dist(h.Pin)))
	lieName := "TEE"
	if ball != h.Tee {
		switch h.At(ball.X, ball.Y) {
		case course.Fairway:
			lieName = "FAIRWAY"
		case course.Sand:
			lieName = "SAND"
		case course.Green:
			lieName = "GREEN"
		default:
			lieName = "ROUGH"
		}
	}
	club := 0 // the longest club that does not carry past the pin
	for club < sim.Putter-1 && int(sim.Clubs[club].Carry) > dist+10 {
		club++
	}
	clubText := vcs.ClubText(sim.Clubs[club].Name, int(sim.Clubs[club].Carry), false)
	seat, other := num("seat", 0), opt["seat"] != "" && opt["mine"] == ""
	switch {
	case sc.Kind == proto.SkMap:
		scr.WordsMap()
	case opt["msg"] != "":
		scr.WordsMessage(seat, strings.ReplaceAll(opt["msg"], "_", " "), num("yards", 0))
	case other:
		scr.WordsOther(seat, "THOM", dist, false, lieName)
	case sc.Kind == proto.SkPutt:
		scr.WordsPutt(vcs.ClubText(sim.Clubs[sim.Putter].Name, 20, true), int(math.Round(ball.Dist(h.Pin)*3)), true, 3, 25)
	default:
		scr.WordsMine(clubText, dist, false, lieName)
	}
	if sc.Kind == proto.SkMap {
		scr.AtRest(false, 0)
		return scr, nil
	}
	pose := num("golfer", 0)
	if level, asked := opt["gauge"]; asked {
		rows, _ := strconv.Atoi(level)
		mark, falling := opt["mark"]
		scr.Swinging(rows, num("mark", 0), falling && mark != "")
		scr.WordsPower(clubText, rows*rows/(vcs.GaugeFull*vcs.GaugeFull/100))
		if _, set := opt["golfer"]; !set {
			pose = GaugePose(rows)
		}
	} else if !other && opt["msg"] == "" {
		scr.Aim(sc.AimX, sc.AimRow, sc.Kind == proto.SkPutt)
	}
	if sc.Kind == proto.SkView && sc.BallX >= 0 {
		scr.Stand(pose, seat)
	}
	return scr, nil
}

// GaugePose is the golfer's pose with the gauge `rows` up.
func GaugePose(rows int) int {
	switch {
	case rows > 60:
		return 2
	case rows > 20:
		return 1
	}
	return 0
}

// VcsLocal is what an Atari 2600 client has of its own beside the STATE
// and the scene: where its own shot has got to.
type VcsLocal struct {
	Mode    int    // 0 not ours, 1 aiming, 2 the gauge rising, 3 the mark falling, 4 the swing sent
	Aim     int    // the aim mark, colour clocks
	Club    int    // the club in hand
	Rows    int    // the gauge's rows up
	Late    int    // falling: sixtieths past the line (before it: negative)
	Level   int    // the power, per cent
	Message bool   // the last message (or new words) still shows
	Talk    string // the server's commentary (row 0 of its words)
	Playing bool   // a script plays...
	Swung   bool   // ...or has, in this scene: the ball and the golfer are as it left them
	Pose    int    // (Playing or Swung) the golfer's pose; -1: none
	BallX   int    // (Playing or Swung) the ball: its left colour clock,
	BallY   int    //   its row (-1: hidden),
	BallW   int    //   its width in colour clocks
}

// MarkHeight is the falling mark's height above the line (under it:
// negative) `late` sixtieths past the line: a row and a half a sixtieth.
func MarkHeight(late int) int {
	if late < 0 {
		return min(-late+(-late)/2, vcs.GaugeMax)
	}
	return -min(late+late/2, vcs.GaugeLow)
}

// VcsLive is the Atari 2600's whole screen as its client shows scene sc
// with STATE state (a seat's name is names[seat]), the catalog's words and
// what is the client's own. The client's logic (src/atari2600/hole.asm,
// words.asm), said again here: the rigs hold the console's picture to it.
func VcsLive(sc *view.Scene, state []byte, names [proto.Seats]string, cat []byte, loc VcsLocal, tele int) (*vcs.Screen, error) {
	scr, err := VcsScreen(sc, tele)
	if err != nil {
		return nil, err
	}
	get16 := func(off int) int { return int(state[off]) | int(state[off+1])<<8 }
	lies, msgs := CatalogNames(cat)
	subject, mySeat := int(state[proto.OSubject]), int(state[proto.OSeat])
	// the first row
	clock := -1
	if state[proto.OClock] != 0xFF && state[proto.OSub] == proto.SsAim {
		clock = int(state[proto.OClock])
	}
	scr.Header(int(state[proto.OHole]), int(state[proto.OPar]), int(state[proto.OWindMph]), (int(state[proto.OWindDir])+1)>>1&7, clock)
	// the second
	club := loc.Club
	if loc.Mode == 0 {
		club = int(state[proto.OClub])
	}
	if club >= len(sim.Clubs) {
		club = 0
	}
	clubText := vcs.ClubText(sim.Clubs[club].Name, int(sim.Clubs[club].Carry), false)
	if club == sim.Putter {
		clubText = vcs.ClubText(sim.Clubs[club].Name, int(state[proto.OPuttFt]), true)
	}
	feet := state[proto.OUnit] != 0
	lie := ""
	if int(state[proto.OLie]) < len(lies) {
		lie = lies[state[proto.OLie]]
	}
	msg, msgSeat := int(state[proto.OMsg]), int(state[proto.OMsgSeat])
	switch {
	case sc.Kind == proto.SkMap:
		scr.WordsMap()
	case loc.Mode >= 2:
		scr.WordsPower(clubText, loc.Level)
	case loc.Talk != "" && loc.Mode != 1 && (loc.Message || subject >= proto.Seats):
		scr.Talk(loc.Talk)
	case loc.Talk == "" && loc.Message && msg != 0 && msg < len(msgs) && msgSeat < proto.Seats:
		yards := 0
		if msg < proto.MsgGimme {
			yards = get16(proto.OMsgVal)
		}
		scr.WordsMessage(msgSeat, msgs[msg], yards)
	case loc.Mode == 1:
		if club == sim.Putter && state[proto.OPuttFt] != 0 {
			fall := 0
			if feet {
				fall = int(state[proto.OFallPct])
			}
			scr.WordsPutt(clubText, get16(proto.ODist), feet, (int(state[proto.OFallDir])+1)>>1&7, fall)
		} else {
			scr.WordsMine(clubText, get16(proto.ODist), feet, lie)
		}
	case subject < proto.Seats:
		scr.WordsOther(subject, names[subject], get16(proto.ODist), feet, lie)
	default:
		scr.Blank()
	}
	// the things
	seat := subject & 7
	if loc.Mode >= 2 {
		mark, falling := 0, loc.Mode >= 3
		if falling {
			mark = MarkHeight(loc.Late)
		}
		scr.Swinging(loc.Rows, mark, falling)
	}
	if loc.Playing || loc.Swung {
		scr.Dot = vcs.Thing{}
		scr.AtRest(false, 0)
		if loc.BallY >= 0 && loc.Mode < 2 {
			scr.Dot = vcs.Thing{Left: loc.BallX, Wide: loc.BallW, Span: 1}
			scr.Dot.Bits[loc.BallY], scr.Dot.Hue[loc.BallY] = 1, vcs.White
		}
		if loc.Pose >= 0 {
			scr.Stand(loc.Pose, seat)
		}
		return scr, nil
	}
	if sc.Kind == proto.SkMap {
		scr.AtRest(false, 0)
		if mySeat < proto.Seats && state[proto.OSeats+mySeat*proto.SeatRec+proto.SFlags]&proto.SfUsed != 0 && loc.Mode < 2 {
			rec := state[proto.OSeats+mySeat*proto.SeatRec:]
			scr.Dot = vcs.Thing{Left: int(rec[proto.SMapX])*vcs.PixClocks + 1, Wide: 2, Span: 1}
			row := int(rec[proto.SMapY])
			if row < vcs.PicH {
				scr.Dot.Bits[row], scr.Dot.Hue[row] = 1, vcs.White
			}
		}
		return scr, nil
	}
	if sc.BallX >= 0 && sc.Kind == proto.SkView {
		pose := 0
		if loc.Mode >= 2 {
			pose = GaugePose(loc.Rows)
		}
		scr.Stand(pose, seat)
	}
	if loc.Mode < 2 && subject < proto.Seats && (loc.Mode != 0 || state[proto.OSub] == proto.SsAim) {
		aim := loc.Aim
		if loc.Mode == 0 {
			aim = get16(proto.OAimX)
		}
		scr.Aim(min(aim, vcs.Clocks-2), sc.AimRow, sc.Kind == proto.SkPutt)
	}
	return scr, nil
}

// CatalogNames reads the lies' and the messages' names out of the
// catalog, as a client that had it would.
func CatalogNames(cat []byte) (lies, msgs []string) {
	pos := 1
	list := func() []string {
		var out []string
		count := int(cat[pos])
		pos++
		for ; count > 0; count-- {
			out = append(out, string(cat[pos+1:pos+1+int(cat[pos])]))
			pos += 1 + int(cat[pos])
		}
		return out
	}
	count := int(cat[pos]) // the clubs: a carry, then a name
	pos++
	for ; count > 0; count-- {
		pos += 3 + int(cat[pos+2])
	}
	lies = list()
	list() // the tiers
	count = int(cat[pos])
	pos++
	for ; count > 0; count-- {
		pos += 1 + int(cat[pos]) // a setting's label
		list()
	}
	msgs = list()
	return lies, msgs
}
