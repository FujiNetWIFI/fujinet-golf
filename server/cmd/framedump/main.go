// framedump prints, as hex, the frames a client is sent for one scene: for
// checking a client's frame decoder against real traffic.
//
//	framedump -hole 16 -as atari -kind map
package main

import (
	"flag"
	"fmt"
	"log"

	"fujigolf/courses"
	"fujigolf/internal/course"
	"fujigolf/internal/project"
	"fujigolf/internal/proto"
)

func main() {
	hole := flag.Int("hole", 1, "the hole, from 1")
	as := flag.String("as", "atari", "the client's preset")
	kind := flag.String("kind", "view", "view, putt or map")
	sv := flag.Int("sv", 2, "the scene's number")
	flag.Parse()
	b, err := courses.FS.ReadFile(courses.Order[0])
	if err != nil {
		log.Fatal(err)
	}
	c, err := course.Parse(b)
	if err != nil {
		log.Fatal(err)
	}
	h := &c.Holes[*hole-1]
	cp := project.Presets[*as]
	head := h.Tee.Heading(h.Pin)
	var cam *project.Camera
	switch *kind {
	case "map":
		cam = project.Map(cp, h)
	case "putt":
		cam = project.Putt(cp, h.Pin.Add(course.Pt{X: 3, Y: -5}), h.Pin)
	default:
		cam = project.View(cp, h.Tee, head)
	}
	fit := project.Fit(project.Render(h, cam, cp, head), cp)
	for _, p := range project.SceneFrames(byte(*sv), fit.Scene()) {
		fmt.Printf("%x\n", proto.Frame(proto.CSScene, p))
	}
}
