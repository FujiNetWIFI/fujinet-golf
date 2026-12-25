package main

import (
	"fmt"
	"image"
	"log"
	"math"

	"fujigolf/internal/course"
	"fujigolf/internal/look"
	"fujigolf/internal/o2"
	"fujigolf/internal/project"
	"fujigolf/internal/sim"
	"fujigolf/internal/view"
)

// o2Set has the pictures made in another of the looks that were compared.
func o2Set(name string) {
	if o2.Client = o2.LookNamed(name); o2.Client == nil {
		log.Fatalf("no look %q", name)
	}
}

// o2Shot is the Odyssey 2's whole screen for one picture of a hole: the
// picture with what stands on it, and the two rows of words under it. -with
// says what else it shows, as an Intellivision's; The words need the console's
// character ROM (o2.Charset).
func o2Shot(hole int, h *course.Hole, cp project.Caps, kind string, ball course.Pt, turn float64) (*image.RGBA, string) {
	if err := o2.Charset(); err != nil {
		log.Fatal(err)
	}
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
	info := fmt.Sprintf("o2 %s: whole screen, scene %d bytes, %d bands, %d quads, %d singles", kind, len(bytes),
		len(sc.Vdc.Bands), len(sc.Vdc.Quads), len(sc.Vdc.Singles))
	return o2.Image(look.O2Whole(h, hole, sc, ball, opt).Pixels(), o2.SeenW, 5, 3), info
}
