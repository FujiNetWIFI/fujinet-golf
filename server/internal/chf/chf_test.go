package chf_test

import (
	"os"
	"testing"

	"fujigolf/internal/chf"
	"fujigolf/internal/course"
	"fujigolf/internal/project"
	"fujigolf/internal/proto"
	"fujigolf/internal/view"
)

// views is every kind of picture of every hole of the built-in courses.
func views(t *testing.T, each func(name string, sc *view.Scene, size int)) {
	t.Helper()
	cp := project.Presets["chf"]
	for _, file := range []string{"sio-springs", "cartridge-creek"} {
		raw, err := os.ReadFile("../../courses/" + file + ".json")
		if err != nil {
			t.Fatal(err)
		}
		crs, err := course.Parse(raw)
		if err != nil {
			t.Fatal(err)
		}
		for num := range crs.Holes {
			hole := &crs.Holes[num]
			line := hole.Tee.Heading(hole.Pin)
			cams := []*project.Camera{project.Map(cp, hole), project.View(cp, hole.Tee, line)}
			for part := 1; part < 5; part++ {
				spot := hole.Tee.Add(hole.Pin.Sub(hole.Tee).Mul(float64(part) / 5))
				cams = append(cams, project.View(cp, spot, spot.Heading(hole.Pin)), project.View(cp, spot, line+0.4))
			}
			for _, off := range []float64{1, 4, 12} {
				cams = append(cams, project.Putt(cp, hole.Pin.Add(course.Dir(line).Mul(-off)), hole.Pin))
			}
			for _, cam := range cams {
				raw := project.Fit(project.Render(hole, cam, cp, line), cp).Scene()
				sc, err := view.Decode(raw, cp)
				if err != nil {
					t.Fatal(err)
				}
				each(file, sc, len(raw))
			}
		}
	}
}

// TestRows: no row of any picture wants two palettes. Sky is only over the
// horizon and ground only from it down, so the client can give a row its
// palette before the row's pixels come.
func TestRows(t *testing.T) {
	count, most := 0, 0
	views(t, func(name string, sc *view.Scene, size int) {
		count++
		most = max(most, size)
		for spot, class := range sc.Pix {
			row := spot / sc.W
			sky := chf.RowPal(sc.Kind, sc.Horizon, row) == chf.PalSky
			switch class {
			case proto.CSky:
				if !sky && sc.Kind != proto.SkMap {
					t.Fatalf("%s: sky at %d,%d, the horizon %d", name, spot%sc.W, row, sc.Horizon)
				}
			case proto.CRough, proto.CFairway, proto.CGreen, proto.CSand, proto.CWater, proto.CCup:
				if sky {
					t.Fatalf("%s: class %d at %d,%d, the horizon %d", name, class, spot%sc.W, row, sc.Horizon)
				}
			}
		}
	})
	t.Logf("%d pictures, the biggest %d bytes", count, most)
	if most > 700 {
		t.Errorf("a scene of %d bytes", most)
	}
}

// TestThings: everything that stands on a picture stays in it, and what is
// drawn is seen: the ball's value is not the one mostly under it.
func TestThings(t *testing.T) {
	views(t, func(name string, sc *view.Scene, _ int) {
		scr := chf.NewScreen()
		scr.Picture(sc.Pix, sc.Kind, sc.Horizon)
		clean := *scr
		scr.Pin(sc.PinX, sc.PinY, sc.PinH)
		scr.Golfer(2, sc.BallX, sc.BallY, 3)
		scr.Aim(sc.AimLo, sc.AimRow)
		scr.Aim(sc.AimHi, sc.AimRow)
		scr.Gauge(80, 10, true)
		for spot := range scr.Vram {
			col, row := spot%chf.Wide-chf.PicLeft, spot/chf.Wide-chf.PicTop
			if (col < 0 || col >= chf.PicW || row < 0 || row >= chf.PicH) && scr.Vram[spot] != clean.Vram[spot] {
				t.Fatalf("%s: something is drawn outside the picture, at %d,%d", name, col, row)
			}
		}
	})
	for class := uint8(0); class < proto.NClasses; class++ {
		same := 0
		for spot := 0; spot < 16; spot++ {
			if chf.Class[class].At(spot%4, spot/4) == chf.Chalk(class) {
				same++
			}
		}
		if same > 2 {
			t.Errorf("the ball on class %d is the value of %d pixels in 16 there", class, same)
		}
	}
}

// TestGauge: the gauge's ends, and a tick a row apart or more.
func TestGauge(t *testing.T) {
	if top, low := chf.GaugeRow(chf.GaugeMax), chf.GaugeRow(-chf.GaugeLow); top != chf.GaugeTop || low != chf.GaugeEnd {
		t.Errorf("the gauge runs from row %d to %d", top, low)
	}
	was := chf.GaugeLine
	for _, tick := range chf.GaugeTicks {
		if row := chf.GaugeRow(tick); row >= was {
			t.Errorf("the tick at %d is on row %d, the one before on %d", tick, row, was)
		} else {
			was = row
		}
	}
	if was <= chf.GaugeRow(chf.GaugeFull) {
		t.Errorf("90%% and 100%% share row %d", was)
	}
}

// TestSeats: no two seats' golfers wear the same.
func TestSeats(t *testing.T) {
	for one := range chf.Seat {
		for two := 0; two < one; two++ {
			if chf.Seat[one] == chf.Seat[two] {
				t.Errorf("seats %d and %d wear the same", two, one)
			}
		}
	}
}
