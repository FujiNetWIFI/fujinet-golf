package main

import (
	"fmt"
	"image"
	"log"
	"math"
	"strconv"
	"strings"

	"fujigolf/internal/astro"
	"fujigolf/internal/course"
	"fujigolf/internal/look"
	"fujigolf/internal/project"
	"fujigolf/internal/sim"
	"fujigolf/internal/view"
)

// astroShot is the Astrocade's whole screen for one picture of a hole: the
// header, the picture with what stands on it, the row of words. -with
// says what else it shows, as an Intellivision's.
func astroShot(hole int, h *course.Hole, cp project.Caps, kind string, ball course.Pt, turn float64) (*image.RGBA, string) {
	opt := map[string]string{}
	for _, word := range strings.Fields(strings.ReplaceAll(*with, ",", " ")) {
		key, val, _ := strings.Cut(word, "=")
		opt[key] = val
	}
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
	fit := project.Fit(project.Render(h, cam, cp, ball.Heading(h.Pin)), cp)
	bytes := fit.Scene()
	sc, err := view.Decode(bytes, cp)
	if err != nil {
		log.Fatal(err)
	}
	seat, other := num("seat", 0), opt["seat"] != ""
	scr := look.AstroScreen(sc, seat)
	scr.Header(hole, h.Par, h.Yards(), 12, 1, num("clock", -1))
	dist := int(math.Round(ball.Dist(h.Pin)))
	lie, lieName := 0, "TEE"
	if ball != h.Tee {
		switch h.At(ball.X, ball.Y) {
		case course.Fairway:
			lie, lieName = 1, "FAIRWAY"
		case course.Sand:
			lie, lieName = 3, "SAND"
		case course.Green:
			lie, lieName = 4, "GREEN"
		default:
			lie, lieName = 2, "ROUGH"
		}
	}
	club := 0 // the longest club that does not carry past the pin
	for club < sim.Putter-1 && int(sim.Clubs[club].Carry) > dist+10 {
		club++
	}
	name, carry := sim.Clubs[club].Name, int(sim.Clubs[club].Carry)
	switch {
	case kind == "map":
		scr.Text(astro.WordsLine, 0, astro.TextWhite, 0, "THE HOLE FROM ABOVE")
	case opt["msg"] != "":
		scr.WordsMessage(strings.ReplaceAll(opt["msg"], "_", " "), num("yards", 0))
	case other:
		scr.WordsOther("THOM", dist, false, lie, lieName)
	case kind == "putt":
		scr.WordsPutt(sim.Clubs[sim.Putter].Name, 20, int(math.Round(ball.Dist(h.Pin)*3)), 3, 25)
	default:
		scr.WordsMine(name, carry, dist, lie, lieName)
	}
	if kind != "map" {
		pose := num("golfer", 0)
		level, swinging := opt["gauge"]
		rows, _ := strconv.Atoi(level)
		if swinging {
			mark, falling := opt["mark"]
			scr.Gauge(rows, num("mark", 0), falling && mark != "")
			scr.WordsPower(name, carry, rows*rows/(astro.GaugeFull*astro.GaugeFull/100))
			if _, set := opt["golfer"]; !set {
				pose = 0
				if rows > 20 {
					pose = 1
				}
				if rows > 60 {
					pose = 2
				}
			}
		} else if !other && opt["msg"] == "" {
			scr.Aim(sc.AimX, sc.AimRow)
		}
		if kind == "view" && sc.BallX >= 0 {
			scr.Golfer(pose, sc.BallX, sc.BallY)
			scr.Ball(sc.BallX, sc.BallY, 2)
		}
	}
	writes := 0
	for _, each := range sc.Writes[1:] {
		writes += each
	}
	info := fmt.Sprintf("astro %s: whole screen, scene %d bytes, %d bands, %d writes after the first", kind, len(bytes), len(sc.Split), writes)
	return scr.Image(6, 7, 6), info
}
