package main

import (
	"fmt"
	"image"
	"log"
	"math"

	"fujigolf/internal/apple2gs"
	"fujigolf/internal/course"
	"fujigolf/internal/look"
	"fujigolf/internal/project"
	"fujigolf/internal/sim"
	"fujigolf/internal/view"
)

// gsShot is the Apple IIgs's whole screen for one picture of a hole, or
// (-with screen=title, card or room) one of its others. -with also takes
// spot=drive (where a straight drive ends) and look.GSWhole's.
func gsShot(hole int, h *course.Hole, cp project.Caps, kind string, ball course.Pt, turn float64) (*image.RGBA, string) {
	opt := look.VcsOptions(*with)
	if opt["spot"] == "drive" {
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
	var scr *apple2gs.Screen
	switch opt["screen"] {
	case "title":
		scr = look.GSTitle(sc)
	case "card":
		scr = look.GSCard()
	case "room":
		scr = look.GSRoom()
	default:
		scr = look.GSWhole(h, hole, sc, ball, opt)
	}
	return scr.Image(0, apple2gs.High, 5, 6), fmt.Sprintf("a2gs %s: scene %d bytes, %d colours on the screen", kind, len(bytes), scr.Colours())
}
