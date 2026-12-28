package look

import (
	"fmt"
	"image"
	"math"
	"strconv"

	"fujigolf/internal/apple2gs"
	"fujigolf/internal/course"
	"fujigolf/internal/proto"
	"fujigolf/internal/sim"
	"fujigolf/internal/view"
)

// Apple2gs says whether `as` is the Apple IIgs's preset.
func Apple2gs(as string) bool { return as == "a2gs" }

// gsScene is the screen with the picture, the pin and the ball at rest.
func gsScene(sc *view.Scene) *apple2gs.Screen {
	scr := apple2gs.NewScreen()
	scr.Picture(sc.Pix, sc.Horizon, sc.Kind)
	size := 2
	if sc.Kind == proto.SkMap {
		size = 1
		scr.Pin(sc.PinX, sc.PinY, 5)
	} else {
		scr.Pin(sc.PinX, sc.PinY, sc.PinH)
	}
	if sc.BallX >= 0 {
		scr.Ball(sc.BallX, sc.BallY, size)
	}
	return scr
}

// gsPicture is the picture's rows alone.
func gsPicture(sc *view.Scene, tall int) *image.RGBA {
	img := gsScene(sc).Image(0, apple2gs.PicH, 5, 6)
	if tall < 4 {
		return Half(img)
	}
	return img
}

// GSWhole is the IIgs's whole screen for scene sc of hole h (its number
// holeNum), the ball at `ball`, as the game would have it. opt: gauge=rows
// filled, mark=the falling mark's row, golfer=pose, wind=mph.
func GSWhole(h *course.Hole, holeNum int, sc *view.Scene, ball course.Pt, opt map[string]string) *apple2gs.Screen {
	num := func(key string, def int) int {
		if val, err := strconv.Atoi(opt[key]); err == nil {
			return val
		}
		return def
	}
	scr := gsScene(sc)
	head := fmt.Sprintf("%-26sWIND %d \x1c\x1f", fmt.Sprintf(" HOLE %d  PAR %d  %d YDS", holeNum, h.Par, h.Yards()), num("wind", 8))
	if sc.Kind == proto.SkMap {
		scr.Words([]string{head, " THE HOLE FROM ABOVE", "", " M: BACK TO THE BALL"})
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
	who := fmt.Sprintf(" %-19s%d YARDS  %s", "YOUR SHOT 1", dist, lie)
	with := fmt.Sprintf(" CLUB %s  %d YARDS", sim.Clubs[club].Name, int(sim.Clubs[club].Carry))
	help := " ARROWS: AIM, CLUB  SPACE: SWING  M: MAP"
	putt := sc.Kind == proto.SkPutt
	if putt {
		who = fmt.Sprintf(" %-19s%d FEET  GREEN", "YOUR SHOT 3", int(math.Round(ball.Dist(h.Pin)*3)))
		with = fmt.Sprintf(" CLUB %-22sFALL \x1f  2.5", sim.Clubs[sim.Putter].Name+"  THE BAR IS 40 FT")
	}
	level, swinging := opt["gauge"]
	rows, _ := strconv.Atoi(level)
	if swinging {
		help = " SPACE: TAKE IT"
	}
	scr.Words([]string{head, who, with, help})
	if sc.BallX >= 0 && !putt {
		scr.Golfer(num("golfer", 0), sc.BallX, sc.BallY)
	}
	scr.Aim(sc.AimX/proto.AimQuarter, sc.AimRow)
	if sc.BallX >= 0 {
		scr.Ball(sc.BallX, sc.BallY, 2)
	}
	if swinging {
		scr.Gauge(rows, num("mark", -128))
	}
	return scr
}

// GSTitle is the title over scene sc: a hole from its tee.
func GSTitle(sc *view.Scene) *apple2gs.Screen {
	scr := gsScene(sc)
	scr.Golfer(4, sc.BallX, sc.BallY)
	const name = "FUJINET GOLF"
	scr.Big((apple2gs.Wide-len(name)*24)/2, 8, 3, name)
	scr.Words([]string{
		"       EIGHT PLAYERS, ANY MACHINE",
		"   COURSES BY EVERYONE: BUILD YOUR OWN",
		"              PRESS SPACE",
		" H: HI-RES  D: DOUBLE HI-RES  ESC: QUIT",
	})
	return scr
}

// GSCard and GSRoom are the scorecard and the waiting room, with made-up
// players (src/room.c writes the real ones).
func GSCard() *apple2gs.Screen {
	scr := apple2gs.NewText()
	scr.Row(0, apple2gs.RowTitle, " SIO SPRINGS: AFTER 7 OF 9")
	scr.Row(2, apple2gs.RowHead, " HOLE      1  2  3  4  5  6  7  8  9")
	scr.Row(3, apple2gs.RowHead, " PAR       4  5  3  4  4  3  5  4  4")
	for seat, line := range []string{
		" THOM      4  4  3  5  4  2  5  .  .  -1", " BOGIE     5  6  3  4  5  3  6  .  .  +4",
		" MULLIGAN  4  5  4  4  4  3  6  .  .  +2", " DIVOT     6  5  4  5  4  4  5  .  .  +5"} {
		kind := apple2gs.RowSeat + seat
		if seat == 0 {
			kind = apple2gs.RowPick
		}
		scr.Row(5+seat, kind, line)
	}
	scr.Row(23, apple2gs.RowHead, " SPACE: GO ON")
	return scr
}

func GSRoom() *apple2gs.Screen {
	scr := apple2gs.NewText()
	scr.Row(0, apple2gs.RowTitle, " THE FIRST TEE")
	scr.Row(2, apple2gs.RowPick, " COURSE 1  SIO SPRINGS")
	scr.Row(3, apple2gs.RowText, "        BY FUJINET, 9 HOLES, PAR 36")
	for seat, name := range []string{"THOM      HOST (YOU)", "BOGIE", "MULLIGAN", "DIVOT", "CADDIE", "SHANK", "BIRDIE", ""} {
		kind := apple2gs.RowSeat + seat
		if name == "" {
			kind = apple2gs.RowDim
		}
		scr.Row(5+seat, kind, fmt.Sprintf(" %d %s", seat+1, name))
	}
	for idx, line := range []string{"HOLES        ALL", "PLAY         STRICT TURNS", "WIND         BREEZE", "BOTS         3", "BOT SKILL    CLUB"} {
		scr.Row(14+idx, apple2gs.RowText, "   "+line)
	}
	scr.Row(23, apple2gs.RowHead, " ARROWS: CHANGE   SPACE: TEE OFF")
	return scr
}
