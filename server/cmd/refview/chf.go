package main

import (
	"fmt"
	"image"
	"log"
	"math"

	"fujigolf/internal/chf"
	"fujigolf/internal/course"
	"fujigolf/internal/look"
	"fujigolf/internal/project"
	"fujigolf/internal/sim"
	"fujigolf/internal/view"
)

// chfShot is the Channel F's whole screen for one picture of a hole: the
// picture with what stands on it, and the two rows of words under it. -with
// says what else it shows, as an Intellivision's.
func chfShot(hole int, h *course.Hole, cp project.Caps, kind string, ball course.Pt, turn float64) (*image.RGBA, string) {
	opt := look.VcsOptions(*with)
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
	info := fmt.Sprintf("chf %s: whole screen, scene %d bytes", kind, len(bytes))
	return look.ChfWhole(h, hole, sc, ball, opt).Image(chf.SeenTop, chf.SeenTop+chf.SeenH-1, 6, 8, 3), info
}
