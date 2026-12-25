package look

import (
	"fmt"
	"image"
	"math"
	"strconv"
	"strings"

	"fujigolf/internal/course"
	"fujigolf/internal/proto"
	"fujigolf/internal/sim"
	"fujigolf/internal/view"
	"fujigolf/internal/zx"
)

// ZX says whether `as` is the ZX Spectrum's preset.
func ZX(as string) bool { return as == "zx" }

// ZXStill is scene s's picture on the Spectrum's screen, and what stands on
// it before anything has happened: the pin, and the ball at rest.
func ZXStill(s *view.Scene) (*zx.Screen, zx.Things) {
	scr := zx.NewScreen()
	scr.Picture(s.Pix)
	things := zx.None()
	things.PinX, things.PinY, things.PinH = s.PinX, s.PinY, s.PinH
	if s.BallX >= 0 {
		things.BallX, things.BallY, things.Size = s.BallX, s.BallY, 2
	}
	return scr, things
}

// zxPicture is the picture's rows alone, about `tall` screen pixels a row.
func zxPicture(s *view.Scene, tall int) *image.RGBA {
	scr, things := ZXStill(s)
	scr.Show(things)
	tall = max(1, tall)
	return scr.Image(zx.PicY, zx.PicY+zx.PicH-1, tall, tall, 0)
}

// ZXWhole is the Spectrum's whole screen for scene sc of hole h (its number
// holeNum), the ball at `ball`, as the game would have it. opt: as
// VcsOptions.
func ZXWhole(h *course.Hole, holeNum int, sc *view.Scene, ball course.Pt, opt map[string]string) *zx.Screen {
	num := func(key string, def int) int {
		if val, err := strconv.Atoi(opt[key]); err == nil {
			return val
		}
		return def
	}
	scr, things := ZXStill(sc)
	var words [1 + zx.HudRows]string
	words[0] = fmt.Sprintf("%-22sWIND %d \x1c\x1f", fmt.Sprintf("HOLE %d PAR %d %d YDS", holeNum, h.Par, h.Yards()), num("wind", 8))
	if sc.Kind == proto.SkMap {
		words[1] = " THE HOLE FROM ABOVE"
		things.PinH = 5
		for row, text := range words {
			scr.Hud(row, text)
		}
		scr.Show(things)
		return scr
	}
	dist, lie := int(math.Round(ball.Dist(h.Pin))), "TEE"
	if ball != h.Tee {
		lie = map[course.Kind]string{course.Fairway: "FAIRWAY", course.Sand: "SAND", course.Green: "GREEN"}[h.At(ball.X, ball.Y)]
		if lie == "" {
			lie = "ROUGH"
		}
	}
	club := 0 // the longest club that does not carry past the pin
	for club < sim.Putter-1 && int(sim.Clubs[club].Carry) > dist+10 {
		club++
	}
	putt := sc.Kind == proto.SkPutt
	seat, other := num("seat", 0), opt["seat"] != "" && opt["mine"] == ""
	words[1] = " YOUR SHOT 1"
	if other {
		words[1] = " THOM'S SHOT 2"
	}
	words[2] = fmt.Sprintf(" %d YARDS  %s", dist, lie)
	words[3] = fmt.Sprintf(" CLUB %s  %d YARDS", sim.Clubs[club].Name, int(sim.Clubs[club].Carry))
	words[6] = " QAOP:AIM/CLUB SPACE:HIT M:MAP"
	if putt {
		words[2] = fmt.Sprintf(" %d FEET  GREEN", int(math.Round(ball.Dist(h.Pin)*3)))
		words[3] = fmt.Sprintf(" CLUB %s  THE BAR IS 40 FEET", sim.Clubs[sim.Putter].Name)
		words[4] = " THE GREEN FALLS \x1f  2.5"
	}
	if msg := opt["msg"]; msg != "" {
		words[5] = " THOM: " + strings.ReplaceAll(msg, "_", " ")
	}
	level, swinging := opt["gauge"]
	rows, _ := strconv.Atoi(level)
	if sc.BallX >= 0 && !putt {
		things.Pose, things.Seat, things.GolferX, things.GolferY = num("golfer", 0), seat, sc.BallX, sc.BallY
		if _, set := opt["golfer"]; swinging && !set {
			things.Pose = GaugePose(rows)
		}
	}
	things.Aim, things.AimRow = sc.AimX, sc.AimRow
	if other {
		words[6] = ""
	}
	if swinging {
		things.Gauge = rows
		if _, falling := opt["mark"]; falling {
			things.Mark = num("mark", 0)
		}
		words[6] = fmt.Sprintf(" POWER %3d%%   SPACE: TAKE IT", min(120, rows*rows/(zx.GaugeFull*zx.GaugeFull/100)))
	}
	if spot := strings.Split(opt["ball"], ":"); len(spot) == 4 { // the ball in the air: x:y:size:shadow
		var place [4]int
		for idx, text := range spot {
			place[idx], _ = strconv.Atoi(text)
		}
		things.BallX, things.BallY, things.Size, things.Shadow = place[0], place[1], place[2], place[3]
		things.Aim = -1
	}
	for row, text := range words {
		scr.Hud(row, text)
	}
	scr.Show(things)
	return scr
}
