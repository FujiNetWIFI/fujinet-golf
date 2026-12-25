package arcadia_test

import (
	"os"
	"testing"

	"fujigolf/internal/arcadia"
	"fujigolf/internal/course"
	"fujigolf/internal/project"
	"fujigolf/internal/proto"
	"fujigolf/internal/view"
)

// views is every kind of picture of every hole of the built-in courses.
func views(t *testing.T, each func(name string, sc *view.Scene, size int)) {
	t.Helper()
	cp := project.Presets["arcadia"]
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

// TestCells: the horizon lies between two rows of cells, no cell of a
// picture is a code that changes its row's mode, and a cell of one class is
// its fill to the block.
func TestCells(t *testing.T) {
	count, most, lost := 0, 0, 0
	views(t, func(name string, sc *view.Scene, size int) {
		count++
		most = max(most, size)
		if sc.Kind != proto.SkMap && sc.Horizon >= 0 && sc.Horizon < sc.H && sc.Horizon%arcadia.CellH != 0 {
			t.Fatalf("%s: the horizon is row %d", name, sc.Horizon)
		}
		scr := arcadia.NewScreen()
		scr.Picture(sc.Pix, sc.Kind)
		fills := arcadia.Fills(sc.Kind)
		for spot := 0; spot < arcadia.PicRows*arcadia.Cols; spot++ {
			code := scr.Cells[spot]
			if code&arcadia.Blocks == 0 && code&arcadia.InYellow != 0 {
				t.Fatalf("%s: cell %d is %02X", name, spot, code)
			}
			same := true
			first := sc.Pix[spot/arcadia.Cols*arcadia.CellH*sc.W+spot%arcadia.Cols*arcadia.CellW]
			for part := 0; part < 6; part++ {
				col, row := spot%arcadia.Cols*arcadia.CellW+part%3, spot/arcadia.Cols*arcadia.CellH+part/3
				class := sc.Pix[row*sc.W+col]
				same = same && class == first
				show := uint8(arcadia.Lawn)
				switch {
				case code&arcadia.Bit(part) != 0 && code&arcadia.InYellow != 0:
					show = arcadia.Gold
				case code&arcadia.Bit(part) != 0:
					show = arcadia.Ink
				case code&arcadia.OnCyan != 0:
					show = arcadia.Sky
				}
				if show != fills[class](col, row) {
					lost++
					if same && part == 5 {
						t.Fatalf("%s: cell %d, all of class %d, is %02X", name, spot, class, code)
					}
				}
			}
		}
	})
	t.Logf("%d pictures, the biggest %d bytes; %d blocks a picture are not their fill", count, most, lost/count)
	if most > 400 {
		t.Errorf("a scene of %d bytes", most)
	}
}

// TestThings: nothing that stands on a picture touches the words or makes a
// code that changes its row's mode.
func TestThings(t *testing.T) {
	views(t, func(name string, sc *view.Scene, _ int) {
		for pose := 0; pose < arcadia.GolferPoses; pose++ {
			scr := arcadia.NewScreen()
			scr.Picture(sc.Pix, sc.Kind)
			scr.Pin(sc.PinX, sc.PinY, sc.PinH)
			scr.Golfer(pose, sc.BallX, sc.BallY, 3)
			scr.Gauge(80, 10, true)
			for spot, code := range scr.Cells {
				if spot >= arcadia.PicRows*arcadia.Cols && code != arcadia.OnCyan || code&arcadia.Blocks == 0 && code&arcadia.InYellow != 0 {
					t.Fatalf("%s: cell %d is %02X", name, spot, code)
				}
			}
		}
	})
}

// TestGauge: the gauge's ends, and a tick a row apart or more.
func TestGauge(t *testing.T) {
	if top, low := arcadia.GaugeRow(arcadia.GaugeMax), arcadia.GaugeRow(-arcadia.GaugeLow); top != arcadia.GaugeLine-arcadia.GaugeTop || low != arcadia.GaugeLine-arcadia.GaugeEnd {
		t.Errorf("the gauge runs %d rows up and %d down", top, low)
	}
	was := 0
	for _, tick := range append(arcadia.GaugeTicks[:], arcadia.GaugeFull) {
		if row := arcadia.GaugeRow(tick); row <= was {
			t.Errorf("the tick at %d is %d rows up, the one before %d", tick, row, was)
		} else {
			was = row
		}
	}
	for row := arcadia.GaugeTop / 2; row < arcadia.GaugeEnd/2; row++ {
		for fill := 0; fill <= arcadia.GaugeRow(arcadia.GaugeMax); fill++ {
			if code := arcadia.GaugeCode(row, fill); code&arcadia.Blocks == 0 && code&arcadia.InYellow != 0 {
				t.Errorf("the gauge's cell %d filled %d is %02X", row, fill, code)
			}
		}
	}
}

// TestSeats: no two seats' golfers wear the same.
func TestSeats(t *testing.T) {
	seen := map[arcadia.ShirtOf]bool{}
	for seat, shirt := range arcadia.Seat {
		if seen[shirt] {
			t.Errorf("seat %d wears another's shirt", seat)
		}
		seen[shirt] = true
	}
}
