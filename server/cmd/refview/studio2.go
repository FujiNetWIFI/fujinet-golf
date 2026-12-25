package main

import (
	"fmt"
	"image"
	"log"
	"math"
	"strconv"
	"strings"

	"fujigolf/internal/course"
	"fujigolf/internal/look"
	"fujigolf/internal/project"
	"fujigolf/internal/sim"
	"fujigolf/internal/studio2"
	"fujigolf/internal/view"
)

// studio2Shot is the RCA Studio II's whole screen for one picture of a
// hole: the picture with what stands on it, and the four rows of words.
// -with says what else it shows, as an Intellivision's.
func studio2Shot(hole int, h *course.Hole, cp project.Caps, kind string, ball course.Pt, turn float64) (*image.RGBA, string) {
	opt := look.VcsOptions(*with)
	num := func(key string, def int) int {
		if val, err := strconv.Atoi(opt[key]); err == nil {
			return val
		}
		return def
	}
	if opt["spot"] == "drive" { // where a straight drive from the tee comes to rest on the fairway
		best := -1.0
		for off := -0.5; off <= 0.5; off += 0.05 {
			res := sim.Trace(h, h.Tee, sim.LieTee, sim.Swing{Club: 0, Heading: h.Tee.Heading(h.Pin) + off, Power: 1}, sim.Cond{})
			if res.Kind == course.Fairway && res.Total > best {
				best, ball = res.Total, res.End
			}
		}
	}
	var cam *project.Camera
	switch kind {
	case "putt":
		cam = project.Putt(cp, ball, h.Pin)
	case "map":
		cam = project.Map(cp, h)
	default:
		cam = project.View(cp, ball, ball.Heading(h.Pin)+turn*math.Pi/180)
	}
	bytes := project.Fit(project.Render(h, cam, cp, ball.Heading(h.Pin)), cp).Scene()
	sc, err := view.Decode(bytes, cp)
	if err != nil {
		log.Fatal(err)
	}
	scr := look.Studio2Scene(sc)
	dist, feet := int(math.Round(ball.Dist(h.Pin))), kind == "putt"
	if feet {
		dist = int(math.Round(ball.Dist(h.Pin) * 3))
	}
	lie := "TEE"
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
	clubText := fmt.Sprintf("%s %dY", sim.Clubs[club].Name, int(sim.Clubs[club].Carry))
	scr.Header(hole, h.Par, h.Yards(), 12, 1)
	level, swinging := opt["gauge"]
	rows, _ := strconv.Atoi(level)
	who := "SHOT 1"
	if opt["seat"] != "" {
		who = "THOM"
	}
	switch {
	case kind == "map":
		scr.Row(1, "THE HOLE FROM", "")
		scr.Row(2, "ABOVE", "")
		scr.Row(3, "7 BACK", "")
	case swinging:
		scr.Second(who, dist, feet)
		scr.Row(2, clubText, fmt.Sprintf("%d%%", rows*rows/(studio2.GaugeFull*studio2.GaugeFull/100)))
		scr.Row(3, "5 STOPS IT", "")
	case feet:
		scr.Second(who, dist, feet)
		scr.Row(2, "PT 20FT", "FALL"+studio2.Arrow(3)+"2.5")
		scr.Row(3, "5 SWING", "7 MAP")
	default:
		scr.Second(who, dist, feet)
		scr.Row(2, clubText, lie)
		if opt["msg"] != "" {
			scr.Row(3, strings.ReplaceAll(opt["msg"], "_", " "), "")
		} else {
			scr.Row(3, "5 SWING", "7 MAP")
		}
	}
	if kind != "map" {
		pose := num("golfer", look.GaugePose(rows))
		if swinging {
			_, falling := opt["mark"]
			scr.Gauge(rows, num("mark", 0), falling)
		} else if opt["seat"] == "" {
			scr.Aim(sc.AimX/4, sc.AimRow)
		}
		if kind == "view" && sc.BallX >= 0 {
			scr.Golfer(pose, sc.BallX, sc.BallY)
		}
	}
	return scr.Image(10, 3, studio2.Lines), fmt.Sprintf("studio2 %s: whole screen, scene %d bytes", kind, len(bytes))
}
