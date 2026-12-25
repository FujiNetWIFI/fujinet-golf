package look

import (
	"fmt"
	"image"
	"math"
	"strconv"
	"strings"

	"fujigolf/internal/a78"
	"fujigolf/internal/course"
	"fujigolf/internal/proto"
	"fujigolf/internal/sim"
	"fujigolf/internal/view"
)

// A78 says whether `as` is the Atari 7800's preset.
func A78(as string) bool { return as == "atari7800" }

// a78Picture is the picture's rows alone, the pin and the ball on them.
func a78Picture(sc *view.Scene, tall int) *image.RGBA {
	scr := a78.NewScreen()
	scr.Picture(int(sc.Kind), sc.Pix)
	if sc.BallX >= 0 {
		scr.Ball(sc.BallX, sc.BallY, 2)
	}
	scr.Pin(sc.PinX, sc.PinY, sc.PinH)
	return scr.Image(a78.PicY, a78.PicY+a78.PicH-1, max(1, tall))
}

// A78Whole is the Atari 7800's whole screen for scene sc of hole h (its number
// holeNum), the ball at `ball`, as the game would have it. opt: as
// VcsOptions.
func A78Whole(h *course.Hole, holeNum int, sc *view.Scene, ball course.Pt, opt map[string]string) *a78.Screen {
	num := func(key string, def int) int {
		if val, err := strconv.Atoi(opt[key]); err == nil {
			return val
		}
		return def
	}
	scr := a78.NewScreen()
	scr.Picture(int(sc.Kind), sc.Pix)
	var words [a78.HudRows + 1]string
	words[0] = fmt.Sprintf("%-26sWIND %d \x1c\x1f", fmt.Sprintf(" HOLE %d  PAR %d  %d YDS", holeNum, h.Par, h.Yards()), num("wind", 8))
	done := func() *a78.Screen {
		for row, text := range words {
			scr.Hud(row, text)
		}
		return scr
	}
	if sc.Kind == proto.SkMap {
		words[1] = " THE HOLE FROM ABOVE"
		words[6] = " 2: BACK TO THE BALL"
		if sc.BallX >= 0 {
			scr.Ball(sc.BallX, sc.BallY, 1)
		}
		scr.Pin(sc.PinX, sc.PinY, 7)
		return done()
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
	seat := num("seat", 0)
	other := opt["seat"] != "" && opt["mine"] == ""
	scr.Seat = seat
	words[1] = " YOUR SHOT 1"
	if other {
		words[1] = " THOM'S SHOT 2"
	}
	words[2] = fmt.Sprintf(" %d YARDS  %s", dist, lie)
	words[3] = fmt.Sprintf(" CLUB %s  %d YARDS", sim.Clubs[club].Name, int(sim.Clubs[club].Carry))
	words[6] = " \x1e\x1f AIM  \x1c\x1d CLUB   1: SWING   2: MAP"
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
	// the last in front: the pin, the golfer, the ball, the gauge
	scr.Pin(sc.PinX, sc.PinY, sc.PinH)
	if sc.BallX >= 0 && !putt {
		pose := 0
		if swinging {
			switch {
			case rows > 70:
				pose = 2
			case rows > 28:
				pose = 1
			}
		}
		scr.Golfer(num("golfer", pose), sc.BallX, sc.BallY)
	}
	if spot := strings.Split(opt["ball"], ":"); len(spot) == 4 { // the ball in the air: x:y:size:shadow
		var place [4]int
		for idx, text := range spot {
			place[idx], _ = strconv.Atoi(text)
		}
		scr.Shadow(place[0], place[3], place[2])
		scr.Ball(place[0], place[1], place[2])
	} else {
		if sc.BallX >= 0 {
			scr.Ball(sc.BallX, sc.BallY, 2)
		}
		scr.Aim(sc.AimX, sc.AimRow)
	}
	if swinging {
		_, falling := opt["mark"]
		scr.Swing(rows, num("mark", 0), falling)
		words[6] = fmt.Sprintf(" POWER %3d%%   1: TAKE IT", min(120, rows*rows*100/(a78.GaugeFull*a78.GaugeFull)))
	}
	if other {
		words[6] = ""
	}
	return done()
}
