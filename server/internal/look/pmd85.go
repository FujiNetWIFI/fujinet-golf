package look

import (
	"fmt"
	"image"
	"math"
	"strconv"
	"strings"

	"fujigolf/internal/course"
	"fujigolf/internal/pmd85"
	"fujigolf/internal/proto"
	"fujigolf/internal/sim"
	"fujigolf/internal/view"
)

// Pmd85 is the colour mode of a PMD 85's preset, nil for another machine's.
func Pmd85(as string) *pmd85.Mode {
	for idx, name := range [...]string{"pmd85", "pmd85rgbm", "pmd85ace"} {
		if as == name {
			return pmd85.Modes[idx]
		}
	}
	return nil
}

// pmd85Still is scene sc on the machine's screen, and what stands on it
// before anything has happened: the pin, and the ball at rest.
func pmd85Still(mode *pmd85.Mode, sc *view.Scene) (*pmd85.Screen, pmd85.Things) {
	scr := pmd85.NewScreen(mode)
	scr.Picture(sc.Pix)
	at := pmd85.None()
	at.PinX, at.PinY, at.PinH = sc.PinX, sc.PinY, sc.PinH
	if sc.BallX >= 0 {
		at.BallX, at.BallY, at.Size = sc.BallX, sc.BallY, 2
	}
	return scr, at
}

// pmd85Picture is the picture's rows alone.
func pmd85Picture(mode *pmd85.Mode, sc *view.Scene, tall int) *image.RGBA {
	scr, at := pmd85Still(mode, sc)
	scr.Show(at)
	return scr.Image(pmd85.PicY, pmd85.PicY+pmd85.PicH-1, max(1, tall))
}

// Pmd85Whole is the machine's whole screen for scene sc of hole h (its
// number num), the ball at `ball`, as the game would have it. opt: as
// VcsOptions.
func Pmd85Whole(mode *pmd85.Mode, h *course.Hole, num int, sc *view.Scene, ball course.Pt, opt map[string]string) *pmd85.Screen {
	number := func(key string, def int) int {
		if val, err := strconv.Atoi(opt[key]); err == nil {
			return val
		}
		return def
	}
	scr, at := pmd85Still(mode, sc)
	scr.Hud(0, fmt.Sprintf(" %-36s WIND %d \x1c\x1f", fmt.Sprintf("HOLE %d  PAR %d  %d YDS", num, h.Par, h.Yards()), number("wind", 8)))
	if sc.Kind == proto.SkMap {
		scr.Hud(1, " THE HOLE FROM ABOVE")
		scr.Hud(3, " M: BACK TO THE BALL")
		at.PinH = max(at.PinH, 9)
		scr.Show(at)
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
	left, below := fmt.Sprintf("%d YARDS  %s", dist, lie), fmt.Sprintf("CLUB %s  %d YARDS", sim.Clubs[club].Name, int(sim.Clubs[club].Carry))
	if sc.Kind == proto.SkPutt {
		left = fmt.Sprintf("%d FEET  GREEN", int(math.Round(ball.Dist(h.Pin)*3)))
		below = fmt.Sprintf("%-28s FALL \x1f 2.5", "PUTTER  THE BAR IS 40 FEET")
	}
	help := "ARROWS: AIM, CLUB  SPACE: SWING  M: MAP"
	rows, swinging := 0, false
	if text, ok := opt["gauge"]; ok {
		swinging = true
		rows, _ = strconv.Atoi(text)
		at.Gauge, at.Mark = rows, number("mark", pmd85.NoMark)
		help = fmt.Sprintf("POWER %3d%%   SPACE: TAKE IT", min(120, rows*rows*100/(pmd85.GaugeFull*pmd85.GaugeFull)))
	}
	if sc.BallX >= 0 && sc.Kind != proto.SkPutt {
		at.Pose, at.GolferX, at.GolferY = number("golfer", 0), sc.BallX, sc.BallY
		if _, set := opt["golfer"]; swinging && !set {
			at.Pose = GaugePose(rows * 90 / pmd85.GaugeFull)
		}
	}
	at.Aim, at.AimRow = sc.AimX, sc.AimRow
	if spot := strings.Split(opt["ball"], ":"); len(spot) == 4 { // the ball in the air: x:y:size:shadow
		var place [4]int
		for idx, text := range spot {
			place[idx], _ = strconv.Atoi(text)
		}
		at.BallX, at.BallY, at.Size, at.Shadow, at.Aim = place[0], place[1], place[2], place[3], -1
	}
	scr.Hud(1, fmt.Sprintf(" %-20s %s", "YOUR SHOT 1", left))
	scr.Hud(2, " "+below)
	scr.Hud(3, " "+help)
	scr.Show(at)
	return scr
}
