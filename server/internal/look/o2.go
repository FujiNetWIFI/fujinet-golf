package look

import (
	"image"
	"math"
	"strconv"
	"strings"

	"fujigolf/courses"
	"fujigolf/internal/course"
	"fujigolf/internal/o2"
	"fujigolf/internal/project"
	"fujigolf/internal/proto"
	"fujigolf/internal/sim"
	"fujigolf/internal/view"
)

// O2 says whether `as` is one of the Odyssey 2's presets.
func O2(as string) bool { return as == "o2" || as == "o2pal" }

// O2Still is scene s on the Odyssey 2's screen, and what stands on it
// before anything has happened: the pin, and the ball at rest.
func O2Still(s *view.Scene) *o2.Screen {
	scr := o2.NewScreen()
	scr.Pic, scr.Kind = *s.Vdc, s.Kind
	high := s.PinH
	if s.Kind == proto.SkMap {
		high = o2.MapPin
	}
	scr.Pin(s.PinX, s.PinY, high)
	if s.BallX >= 0 {
		scr.Ball(s.BallX, s.BallY, 2)
	}
	return scr
}

// o2Picture is the picture's rows alone, about `tall` screen pixels a row.
func o2Picture(s *view.Scene, tall int) *image.RGBA {
	tall = max(1, tall)
	wide := max(1, (tall*o2.Par+32)/64)
	whole := O2Still(s).Pixels()
	var pix []uint8
	for row := o2.SeenTop; row < o2.SeenTop+o2.PicH; row++ {
		pix = append(pix, whole[row*o2.SeenW+o2.SeenLeft:row*o2.SeenW+o2.SeenLeft+o2.PicW]...)
	}
	return o2.Image(pix, o2.PicW, wide, tall)
}

// o2Lie is the number of a lie's word.
func o2Lie(h *course.Hole, ball course.Pt) int {
	if ball == h.Tee {
		return 0
	}
	switch h.At(ball.X, ball.Y) {
	case course.Fairway:
		return 1
	case course.Sand:
		return 3
	case course.Green:
		return 4
	}
	return 2
}

// O2Whole is the whole screen for scene sc of hole h (its number holeNum),
// the ball at `ball`, as the game would have it. opt: as VcsOptions.
func O2Whole(h *course.Hole, holeNum int, sc *view.Scene, ball course.Pt, opt map[string]string) *o2.Screen {
	num := func(key string, def int) int {
		if val, err := strconv.Atoi(opt[key]); err == nil {
			return val
		}
		return def
	}
	scr := O2Still(sc)
	putt := sc.Kind == proto.SkPutt
	clock := num("clock", -1)
	if putt {
		scr.Header(holeNum, h.Par, clock, true, num("fall", 25), 3)
	} else {
		scr.Header(holeNum, h.Par, clock, false, num("wind", 8), 1)
	}
	if sc.Kind == proto.SkMap {
		scr.Text(1, 0, o2.White, "THE HOLE")
		scr.Text(1, 12, o2.White, strconv.Itoa(h.Yards())+"Y")
		return scr
	}
	dist, lie := ball.Dist(h.Pin), o2Lie(h, ball)
	far := int(math.Round(dist))
	if putt {
		far = int(math.Round(dist * 3))
	}
	club, carry := 0, 0 // the longest club that does not carry past the pin
	for club < sim.Putter-1 && int(sim.Clubs[club].Carry) > int(dist)+10 {
		club++
	}
	carry = int(sim.Clubs[club].Carry)
	if putt {
		club, carry = sim.Putter, 40
	}
	seat, other := num("seat", 0), opt["seat"] != "" && opt["mine"] == ""
	level, swinging := opt["gauge"]
	rows, _ := strconv.Atoi(level)
	if sc.BallX >= 0 && !putt {
		pose := num("golfer", 0)
		if _, set := opt["golfer"]; swinging && !set {
			pose = GaugePose(rows)
		}
		scr.Stand(pose, seat, sc.BallX, sc.BallY)
	}
	switch {
	case swinging:
		scr.Up, scr.Level = true, rows
		mark := rows
		if _, falling := opt["mark"]; falling {
			mark = num("mark", 0)
		}
		scr.MarkAt(mark)
		scr.Power(sim.Clubs[club].Name, carry, putt, min(120, rows*rows/(o2.GaugeFull*o2.GaugeFull/100)))
	case other:
		scr.Other(seat, "Thom", far, putt, lie)
	default:
		scr.Shot(sim.Clubs[club].Name, carry, putt, far, putt, lie)
	}
	if !swinging {
		scr.Aim(sc.AimX, sc.AimRow)
	}
	if msg := opt["msg"]; msg != "" {
		scr.Said(seat, strings.ReplaceAll(msg, "_", " "))
	}
	if spot := strings.Split(opt["ball"], ":"); len(spot) == 4 { // the ball in the air: x:y:size:shadow
		var place [4]int
		for idx, text := range spot {
			place[idx], _ = strconv.Atoi(text)
		}
		scr.Ball(place[0], place[1], place[2])
		scr.Sprites[o2.SpMark] = o2.Sprite{}
		if place[3] >= 0 {
			scr.Shadow(place[0], place[3])
		}
	}
	return scr
}

// O2Local is what an Odyssey 2 client has of its own beside the STATE and
// the scene: where its own shot has got to, and the ball in flight.
type O2Local struct {
	Mode    int    // 0 not ours, 1 aiming, 2 the gauge rising, 3 the mark falling, 4 the swing sent
	Aim     int    // the aim mark, quarter pixels
	Club    int    // the club in hand
	Rows    int    // the gauge's rows up,
	Mark    int    // ...and its mark's, Mode 2
	Late    int    // Mode 3, 4: sixtieths past the line (before it: negative)
	Level   int    // the power, per cent
	Gauge   bool   // the gauge is up
	Message bool   // the last message still shows
	Talk    string // ...and the commentary, which has its place
	Flown   bool   // a script plays or has, in this scene: the ball is where it put it
	Pose    int    // the golfer's
	X, Y    int    // Flown: the ball,
	ShadowY int    // ...its shadow's row (-1: none),
	Size    int    // ...its size (0: hidden)
	Used    bool   // our seat is taken: on the map our ball is at MapX, MapY
	MapX    int
	MapY    int
}

// O2Live is the whole screen as the client shows scene sc with the STATE's
// head and what is the client's own (a seat's name is names[seat]). It is the
// client's logic (src/o2: hole.inc, thing.inc, words.inc) said again: the
// rigs hold the console's picture to it.
func O2Live(sc *view.Scene, state []byte, names [proto.Seats]string, loc O2Local) *o2.Screen {
	get := func(off int) int { return int(state[off]) }
	get16 := func(off int) int { return get(off) | get(off+1)<<8 }
	scr := o2.NewScreen()
	if sc != nil {
		scr.Pic, scr.Kind = *sc.Vdc, sc.Kind
	}
	subject := get(proto.OSubject)
	aiming := get(proto.OSub) == proto.SsAim

	// the words: the first row
	clock, feet := -1, get(proto.OUnit) != 0
	if state[proto.OClock] != 0xFF && aiming {
		clock = get(proto.OClock)
	}
	much, dir := get(proto.OWindMph), get(proto.OWindDir)
	if feet {
		much, dir = get(proto.OFallPct), get(proto.OFallDir)
	}
	scr.Header(get(proto.OHole), get(proto.OPar), clock, feet, much, (dir+1)>>1&7)
	// the second
	club := loc.Club
	putter := club == sim.Putter
	carry := int(sim.Clubs[club].Carry)
	if putter {
		carry = get(proto.OPuttFt)
	}
	lie := min(get(proto.OLie), proto.NLies-1)
	onMap := sc != nil && sc.Kind == proto.SkMap
	if loc.Talk != "" && loc.Mode != 0 {
		loc.Message = false // our own shot's row wins it
	}
	switch {
	case onMap:
		scr.Text(1, 0, o2.White, "THE HOLE")
		scr.Text(1, 12, o2.White, strconv.Itoa(get16(proto.OYards))+"Y")
	case loc.Mode >= 2:
		scr.Power(sim.Clubs[club].Name, carry, putter, loc.Level)
	case loc.Message && loc.Talk != "":
		scr.Clear(1)
		scr.Text(1, (16-len(loc.Talk))/2, o2.White, loc.Talk)
	case loc.Message:
		scr.Message(get(proto.OMsgSeat)&7, get(proto.OMsg), get16(proto.OMsgVal))
	case loc.Mode == 1:
		scr.Shot(sim.Clubs[club].Name, carry, putter, get16(proto.ODist), feet, lie)
	case subject < proto.Seats:
		scr.Other(subject, names[subject], get16(proto.ODist), feet, lie)
	}
	if sc == nil {
		return scr
	}

	// the things
	high := sc.PinH
	if onMap {
		high = o2.MapPin
	}
	scr.Pin(sc.PinX, sc.PinY, high)
	scr.Up, scr.Level = loc.Gauge, loc.Rows
	switch {
	case onMap:
		if loc.Used {
			scr.Ball(loc.MapX, loc.MapY, 2)
		}
		return scr
	case loc.Flown:
		scr.Ball(loc.X, loc.Y, loc.Size)
		if loc.ShadowY >= 0 {
			scr.Shadow(loc.X, loc.ShadowY)
		}
	case sc.BallX >= 0:
		scr.Ball(sc.BallX, sc.BallY, 2)
	}
	if sc.BallX >= 0 && sc.Kind == proto.SkView {
		scr.Stand(loc.Pose, subject&7, sc.BallX, sc.BallY)
	}
	switch {
	case loc.Gauge && loc.Mode == 2:
		scr.MarkAt(loc.Mark)
	case loc.Gauge:
		scr.MarkAt(MarkHeight(loc.Late))
	case loc.Flown || subject >= proto.Seats:
	case loc.Mode == 1:
		scr.Aim(loc.Aim, sc.AimRow)
	case aiming:
		scr.Aim(get16(proto.OAimX), sc.AimRow)
	}
	return scr
}

// O2TitleScene is what the title shows: a hole of a built-in course, from its
// tee.
func O2TitleScene() ([]byte, *view.Scene, error) {
	raw, err := courses.FS.ReadFile("sio-springs.json")
	if err != nil {
		return nil, nil, err
	}
	crs, err := course.Parse(raw)
	if err != nil {
		return nil, nil, err
	}
	caps := project.Presets["o2"]
	hole := &crs.Holes[2]
	line := hole.Tee.Heading(hole.Pin)
	bytes := project.Fit(project.Render(hole, project.View(caps, hole.Tee, line), caps, line), caps).Scene()
	scene, err := view.Decode(bytes, caps)
	return bytes, scene, err
}

// O2Title is the title's picture, the golfer on its tee; its two rows of
// words are the caller's.
func O2Title() (*o2.Screen, error) {
	_, scene, err := O2TitleScene()
	if err != nil {
		return nil, err
	}
	scr := O2Still(scene)
	scr.Stand(0, 0, scene.BallX, scene.BallY)
	return scr, nil
}
