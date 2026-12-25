package look

import (
	"fmt"
	"testing"

	"fujigolf/courses"
	"fujigolf/internal/course"
	"fujigolf/internal/project"
	"fujigolf/internal/sms"
	"fujigolf/internal/view"
)

// TestSmsLines: no line of the Master System's screen has more sprites than it can
// show, with the golfer, the gauge, its mark, the ball, its shadow, the aim
// mark and the pin all out, on any hole from its tee and its green.
func TestSmsLines(t *testing.T) {
	caps := project.Presets["sms"]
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
					cam = project.Putt(caps, ball, hole.Pin)
				} else {
					cam = project.View(caps, ball, ball.Heading(hole.Pin))
				}
				scene, err := view.Decode(project.Fit(project.Render(hole, cam, caps, 0), caps).Scene(), caps)
				if err != nil {
					t.Fatal(err)
				}
				for pose := 0; pose < sms.GolferPoses; pose++ {
					for mark := -sms.GaugeLow; mark < sms.GaugeMax; mark += 7 {
						opt := map[string]string{"gauge": "80", "mark": fmt.Sprint(mark), "golfer": fmt.Sprint(pose)}
						scr := SmsWhole(hole, num+1, scene, ball, opt)
						scr.Shadow(scene.BallX, scene.BallY, 2)
						most = max(most, scr.Crowd())
					}
				}
			}
		}
		if most > sms.PerLine {
			t.Errorf("%s: %d sprites on a line", file, most)
		}
		t.Logf("%s: at most %d sprites on a line", file, most)
	}
}

// TestSmsTiles: a picture of any built-in hole takes no more tiles than the chip can hold beside the sprites
// and the letters; and how often two in a row do, so that the new one can
// be made while the old one shows.
func TestSmsTiles(t *testing.T) {
	const room = 300 // of 448
	caps := project.Presets["sms"]
	most, twice, over, pairs, total := 0, 0, 0, 0, 0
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
			cams := []*project.Camera{project.Map(caps, hole), project.View(caps, hole.Tee, hole.Tee.Heading(hole.Pin))}
			for _, far := range []float64{0.15, 0.3, 0.45, 0.6, 0.75, 0.9} {
				spot := hole.Tee.Add(hole.Pin.Sub(hole.Tee).Mul(far))
				for _, turn := range []float64{-0.6, -0.3, 0, 0.3, 0.6} {
					cams = append(cams, project.View(caps, spot, spot.Heading(hole.Pin)+turn))
				}
			}
			cams = append(cams, project.Putt(caps, hole.Pin.Add(course.Pt{X: 6, Y: -3}), hole.Pin))
			last := map[string]bool{}
			for _, cam := range cams {
				scene, err := view.Decode(project.Fit(project.Render(hole, cam, caps, 0), caps).Scene(), caps)
				if err != nil {
					t.Fatal(err)
				}
				inks := sms.Inks(scene.Pix)
				now := map[string]bool{}
				for top := 0; top < sms.PicH; top += sms.Tile {
					for left := 0; left < sms.PicW; left += sms.Tile {
						var cell []byte
						for line := top; line < top+sms.Tile; line++ {
							cell = append(cell, inks[line*sms.PicW+left:][:sms.Tile]...)
						}
						now[string(cell)] = true
					}
				}
				if len(now) != sms.Count(inks) {
					t.Fatal("Count is wrong")
				}
				most = max(most, len(now))
				total++
				if len(last) > 0 {
					both := len(last)
					for cell := range now {
						if !last[cell] {
							both++
						}
					}
					pairs++
					twice = max(twice, both)
					if both > room {
						over++
					}
				}
				last = now
			}
		}
	}
	t.Logf("%d pictures: at most %d tiles; two in a row at most %d, over %d in %d of %d", total, most, twice, room, over, pairs)
	if most > room {
		t.Errorf("a picture of %d tiles", most)
	}
}
