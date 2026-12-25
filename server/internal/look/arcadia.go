package look

import (
	"image"
	"math"
	"strconv"
	"strings"

	"fujigolf/internal/arcadia"
	"fujigolf/internal/course"
	"fujigolf/internal/proto"
	"fujigolf/internal/sim"
	"fujigolf/internal/view"
)

// Arcadia says whether `as` is the Emerson Arcadia 2001's preset.
func Arcadia(as string) bool { return as == "arcadia" }

// ArcadiaScreen is the Arcadia's screen with scene s on it as its client
// puts it there (internal/arcadia): the picture and the pin.
func ArcadiaScreen(s *view.Scene) *arcadia.Screen {
	scr := arcadia.NewScreen()
	scr.Picture(s.Pix, s.Kind)
	scr.Pin(s.PinX, s.PinY, s.PinH)
	return scr
}

// arcadiaPicture is the picture with the ball at rest.
func arcadiaPicture(s *view.Scene, tall int) *image.RGBA {
	scr := ArcadiaScreen(s)
	if s.BallX >= 0 {
		scr.SetBall(s.BallX, s.BallY, 2, -1)
	}
	scale := max(1, tall/12)
	img := scr.Image(5*scale, 3*scale, 0)
	return img.SubImage(image.Rect(0, 0, arcadia.DotsW*5*scale, arcadia.PicRows*8*3*scale)).(*image.RGBA)
}

// ArcadiaWhole is the Arcadia's whole screen for scene sc of hole h (its
// number holeNum), the ball at `ball`: the picture with what stands on it
// and the two rows of words, as the game would have them. opt: as
// VcsOptions.
func ArcadiaWhole(h *course.Hole, holeNum int, sc *view.Scene, ball course.Pt, opt map[string]string) *arcadia.Screen {
	num := func(key string, def int) int {
		if val, err := strconv.Atoi(opt[key]); err == nil {
			return val
		}
		return def
	}
	scr := ArcadiaScreen(sc)
	scr.Header(holeNum, h.Par, num("wind", 12), 1, num("clock", -1))
	dist := int(math.Round(ball.Dist(h.Pin)))
	lie := 0
	if ball != h.Tee {
		switch h.At(ball.X, ball.Y) {
		case course.Fairway:
			lie = 1
		case course.Sand:
			lie = 3
		case course.Green:
			lie = 4
		default:
			lie = 2
		}
	}
	club := 0 // the longest club that does not carry past the pin
	for club < sim.Putter-1 && int(sim.Clubs[club].Carry) > dist+10 {
		club++
	}
	name, carry := sim.Clubs[club].Name, int(sim.Clubs[club].Carry)
	putt := sc.Kind == proto.SkPutt
	if putt {
		name = sim.Clubs[sim.Putter].Name
	}
	seat, other := num("seat", 0), opt["seat"] != "" && opt["mine"] == ""
	switch {
	case sc.Kind == proto.SkMap:
		scr.WordsMap()
		return scr
	case opt["msg"] != "":
		scr.WordsMessage("THOMAS", strings.ReplaceAll(opt["msg"], "_", " "), num("yards", 0))
	case other:
		scr.WordsOther("THOMAS", dist, false, lie)
	case putt:
		scr.WordsPutt(name, 20, int(math.Round(ball.Dist(h.Pin)*3)), 3, 25)
	default:
		scr.WordsShot(name, carry, dist, lie)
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
		scr.SetBall(sc.BallX, sc.BallY, 2, -1)
	}
	if swinging {
		mark, falling := opt["mark"]
		scr.Gauge(rows, num("mark", 0), falling && mark != "")
		scr.WordsPower(name, rows*rows/(arcadia.GaugeFull*arcadia.GaugeFull/100))
	}
	return scr
}
