package look

import (
	"image"
	"math"
	"strconv"
	"strings"

	"fujigolf/internal/chf"
	"fujigolf/internal/course"
	"fujigolf/internal/proto"
	"fujigolf/internal/sim"
	"fujigolf/internal/view"
)

// Chf says whether `as` is the Fairchild Channel F's preset.
func Chf(as string) bool { return as == "chf" }

// ChfScreen is the Channel F's screen with scene s on it as its client puts
// it there (internal/chf): the picture and the pin.
func ChfScreen(s *view.Scene) *chf.Screen {
	scr := chf.NewScreen()
	scr.Picture(s.Pix, s.Kind, s.Horizon)
	scr.Pin(s.PinX, s.PinY, s.PinH)
	return scr
}

// chfPicture is the picture alone with the ball at rest, a pixel three by
// four (its shape) times a whole number that makes a row about `tall`.
func chfPicture(s *view.Scene, tall int) *image.RGBA {
	scr := ChfScreen(s)
	if s.BallX >= 0 {
		scr.Ball(s.BallX, s.BallY, 2, -1)
	}
	scale := max(1, (tall+2)/4)
	return scr.Image(chf.PicTop, chf.PicTop+chf.PicH-1, 3*scale, 4*scale, 0)
}

// ChfWhole is the Channel F's whole screen for scene sc of hole h (its
// number holeNum), the ball at `ball`: the picture with what stands on it
// and the two rows of words under it, as the game would have them. opt: as
// VcsOptions.
func ChfWhole(h *course.Hole, holeNum int, sc *view.Scene, ball course.Pt, opt map[string]string) *chf.Screen {
	num := func(key string, def int) int {
		if val, err := strconv.Atoi(opt[key]); err == nil {
			return val
		}
		return def
	}
	scr := ChfScreen(sc)
	scr.Header(holeNum, h.Par, num("wind", 12), 1, num("clock", -1))
	dist := int(math.Round(ball.Dist(h.Pin)))
	lie := "TEE"
	if ball != h.Tee {
		switch h.At(ball.X, ball.Y) {
		case course.Fairway:
			lie = "FAIRWAY"
		case course.Sand:
			lie = "SAND"
		case course.Green:
			lie = "GREEN"
		default:
			lie = "ROUGH"
		}
	}
	club := 0 // the longest club that does not carry past the pin
	for club < sim.Putter-1 && int(sim.Clubs[club].Carry) > dist+10 {
		club++
	}
	name, carry := sim.Clubs[club].Name, int(sim.Clubs[club].Carry)
	putt := sc.Kind == proto.SkPutt
	if putt {
		name, carry = sim.Clubs[sim.Putter].Name, 20
	}
	seat, other := num("seat", 0), opt["seat"] != "" && opt["mine"] == ""
	switch {
	case sc.Kind == proto.SkMap:
		scr.WordsMap()
		return scr
	case opt["msg"] != "":
		scr.WordsMessage(seat, strings.ReplaceAll(opt["msg"], "_", " "), num("yards", 0))
	case other:
		scr.WordsOther(seat, "THOM", dist, false, lie)
	case putt:
		scr.WordsShot(name, carry, true, int(math.Round(ball.Dist(h.Pin)*3)), true, lie, 3, 25)
	default:
		scr.WordsShot(name, carry, false, dist, false, lie, 0, 0)
	}
	pose := num("golfer", 0)
	level, swinging := opt["gauge"]
	rows, _ := strconv.Atoi(level)
	if _, set := opt["golfer"]; swinging && !set {
		pose = GaugePose(rows)
	}
	if sc.Kind == proto.SkView && sc.BallX >= 0 {
		scr.Golfer(pose, sc.BallX, sc.BallY, seat)
	}
	if !swinging && !other && opt["msg"] == "" {
		scr.Aim(sc.AimX, sc.AimRow)
	}
	if sc.BallX >= 0 {
		scr.Ball(sc.BallX, sc.BallY, 2, -1)
	}
	if swinging {
		mark, falling := opt["mark"]
		scr.Gauge(rows, num("mark", 0), falling && mark != "")
		scr.WordsPower(name, carry, putt, rows*rows/(chf.GaugeFull*chf.GaugeFull/100))
	}
	return scr
}

// ChfMemory is what the console's video memory holds for the screen, a
// value a pixel: the pixels, and each row's palette in columns 125 and 126.
func ChfMemory(scr *chf.Screen) []uint8 {
	out := append([]uint8(nil), scr.Vram[:]...)
	for row, pal := range scr.Pal {
		out[row*chf.Wide+125] = pal & 1 * 2
		out[row*chf.Wide+126] = pal & 2
	}
	return out
}
