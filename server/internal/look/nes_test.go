package look

import (
	"fmt"
	"testing"

	"fujigolf/courses"
	"fujigolf/internal/course"
	"fujigolf/internal/nes"
	"fujigolf/internal/project"
	"fujigolf/internal/proto"
	"fujigolf/internal/view"
)

// TestNesLines: no line of the NES's screen has more sprites than it can
// show, with the golfer, the gauge, its mark, the ball, its shadow, the aim
// mark and the pin all out, on any hole from its tee and its green.
func TestNesLines(t *testing.T) {
	cp := project.Presets["nes"]
	for _, file := range []string{"sio-springs", "cartridge-creek"} {
		text, err := courses.FS.ReadFile(file + ".json")
		if err != nil {
			t.Fatal(err)
		}
		crs, err := course.Parse(text)
		if err != nil {
			t.Fatal(err)
		}
		most := 0
		for num := range crs.Holes {
			hole := &crs.Holes[num]
			for _, back := range []float64{0, 12, 60, 150} {
				ball, cam := hole.Tee, (*project.Camera)(nil)
				if back > 0 {
					ball = hole.Pin.Add(course.Dir(hole.Pin.Heading(hole.Tee)).Mul(back))
				}
				if back == 12 {
					cam = project.Putt(cp, ball, hole.Pin)
				} else {
					cam = project.View(cp, ball, ball.Heading(hole.Pin))
				}
				scene, err := view.Decode(project.Fit(project.Render(hole, cam, cp, 0), cp).Scene(), cp)
				if err != nil {
					t.Fatal(err)
				}
				for pose := 0; pose < nes.GolferPoses; pose++ {
					for mark := -nes.GaugeLow; mark < nes.GaugeMax; mark += 7 {
						opt := map[string]string{"gauge": "80", "mark": fmt.Sprint(mark), "golfer": fmt.Sprint(pose)}
						scr := NesWhole(hole, num+1, scene, ball, opt)
						scr.Shadow(scene.BallX, scene.BallY, 2)
						most = max(most, scr.Crowd())
					}
				}
			}
		}
		if most > nes.PerLine {
			t.Errorf("%s: %d sprites on a line", file, most)
		}
		t.Logf("%s: at most %d sprites on a line", file, most)
	}
	if nes.Colour[proto.CDark] != nes.Colour[proto.CCup] {
		t.Error("the cup is drawn as the dark: they must be one colour")
	}
}
