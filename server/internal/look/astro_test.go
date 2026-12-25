package look

import (
	"testing"

	"fujigolf/courses"
	"fujigolf/internal/astro"
	"fujigolf/internal/course"
	"fujigolf/internal/project"
	"fujigolf/internal/proto"
	"fujigolf/internal/view"
)

// TestAstroAgainstVGA: how far the Astrocade's picture is from VGA's:
// over every view of the built-in courses, the mean difference
// between a pixel's colour as its band shows it and the colour VGA's ramp
// has for the class the pixel should be on that row (so a pixel the fit
// changed counts for what it was changed to). About 2 is the least anyone
// sees side by side.
func TestAstroAgainstVGA(t *testing.T) {
	cp := project.Presets["astro"]
	for _, lk := range []*astro.Look{astro.Client} {
		sum, num := 0.0, 0
		var each [proto.NClasses]float64
		var count [proto.NClasses]int
		for _, file := range []string{"sio-springs", "cartridge-creek"} {
			data, err := courses.FS.ReadFile(file + ".json")
			if err != nil {
				t.Fatal(err)
			}
			crs, err := course.Parse(data)
			if err != nil {
				t.Fatal(err)
			}
			for hole := range crs.Holes {
				spot := &crs.Holes[hole]
				mid := spot.Tee.Add(spot.Pin.Sub(spot.Tee).Mul(0.6))
				for _, cam := range []*project.Camera{
					project.View(cp, spot.Tee, spot.Tee.Heading(spot.Pin)),
					project.View(cp, mid, mid.Heading(spot.Pin)),
					project.Putt(cp, spot.Pin.Add(course.Pt{X: 6, Y: -3}), spot.Pin),
					project.Map(cp, spot),
				} {
					fit := project.Fit(project.Render(spot, cam, cp, spot.Tee.Heading(spot.Pin)), cp)
					sc, err := view.Decode(fit.Scene(), cp)
					if err != nil {
						t.Fatal(err)
					}
					band := 0
					for row := 0; row < cp.H; row++ {
						for sc.Split[band+1].Row <= row {
							band++
						}
						for col := 0; col < cp.W; col++ {
							want := fit.True[row*cp.W+col]
							if want >= proto.NClasses {
								continue // the pin
							}
							inks := sc.Split[band].Right
							if col/proto.SplitGrid < sc.Split[band].Split {
								inks = sc.Split[band].Left
							}
							got := astro.Palette[lk.Colour(inks[sc.Slot[row*cp.W+col]], 0)]
							aim := astro.Target(want, astro.Step(want, row, sc.Horizon, sc.Kind, cp.H))
							diff := astro.Diff(astro.ToLab(got), astro.ToLab(aim))
							sum += diff
							num++
							each[want] += diff
							count[want]++
						}
					}
				}
			}
		}
		line := ""
		for class, total := range each {
			if count[class] > 0 {
				line += " " + []string{"sky", "rough", "fairway", "green", "sand", "water", "leaf", "dark", "trunk", "cup"}[class] + " " + ftoa(total/float64(count[class]))
			}
		}
		t.Logf("%-6s mean difference from VGA %.2f (%s )", lk.Name, sum/float64(num), line)
	}
}

func ftoa(v float64) string {
	whole := int(v*10 + 0.5)
	return string(rune('0'+whole/100%10)) + string(rune('0'+whole/10%10)) + "." + string(rune('0'+whole%10))
}
