package look

import (
	"fmt"
	"testing"

	"fujigolf/courses"
	"fujigolf/internal/a78"
	"fujigolf/internal/course"
	"fujigolf/internal/project"
	"fujigolf/internal/view"
)

// TestA78Cost: MARIA has time for every line of the Atari 7800's picture
// with the golfer, the gauge, its mark, the ball, its shadow, the aim mark
// and the pin all out, on any hole.
func TestA78Cost(t *testing.T) {
	caps := project.Presets["atari7800"]
	most := 0
	for _, file := range []string{"sio-springs", "cartridge-creek"} {
		text, err := courses.FS.ReadFile(file + ".json")
		if err != nil {
			t.Fatal(err)
		}
		crs, err := course.Parse(text)
		if err != nil {
			t.Fatal(err)
		}
		for num := range crs.Holes {
			hole := &crs.Holes[num]
			for _, back := range []float64{0, 12, 25, 60, 150} {
				ball, cam := hole.Tee, (*project.Camera)(nil)
				if back > 0 {
					ball = hole.Pin.Add(course.Dir(hole.Pin.Heading(hole.Tee)).Mul(back))
				}
				if back == 12 {
					cam = project.Putt(caps, ball, hole.Pin)
				} else {
					cam = project.View(caps, ball, ball.Heading(hole.Pin))
				}
				scene, err := view.Decode(project.Fit(project.Render(hole, cam, caps, 0), caps).Scene(), caps)
				if err != nil {
					t.Fatal(err)
				}
				for pose := 0; pose < a78.GolferPoses; pose++ {
					for mark := -a78.GaugeLow; mark < a78.GaugeMax; mark += 5 {
						opt := map[string]string{"gauge": "80", "mark": fmt.Sprint(mark), "golfer": fmt.Sprint(pose)}
						scr := A78Whole(hole, num+1, scene, ball, opt)
						scr.Shadow(scene.BallX, scene.BallY, 2)
						most = max(most, scr.Cost())
					}
				}
			}
		}
	}
	t.Logf("at most %d of %d cycles a line", most, a78.Budget)
	if most >= a78.Budget {
		t.Errorf("%d cycles in a line", most)
	}
}
