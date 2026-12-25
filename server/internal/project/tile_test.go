package project_test

import (
	"math"
	"testing"

	"fujigolf/internal/project"
	"fujigolf/internal/proto"
)

// TestTileFaith holds the NES's four palettes to the picture the camera saw:
// few pixels of another class, and no green, bunker or pond half lost.
func TestTileFaith(t *testing.T) {
	cp := project.Presets["nes"]
	for _, file := range []string{"sio-springs", "cartridge-creek"} {
		c := load(t, file)
		for hi := range c.Holes {
			h := &c.Holes[hi]
			t.Run(file, func(t *testing.T) {
				t.Parallel()
				cams := cameras(h, cp)
				for _, dist := range []float64{0.2, 0.4, 0.8} {
					at := h.Tee.Add(h.Pin.Sub(h.Tee).Mul(dist))
					for _, turn := range []float64{-0.6, 0, 0.6} {
						cams = append(cams, project.View(cp, at, at.Heading(h.Pin)+turn))
					}
				}
				sum, worst, big := 0.0, 0.0, 0
				for ci, cam := range cams {
					raw := project.Render(h, cam, cp, h.Tee.Heading(h.Pin))
					was := append([]uint8(nil), raw.Pix...)
					fit := project.Fit(raw, cp)
					big = max(big, len(fit.Scene()))
					off := 0
					var had, has [proto.NClasses]int
					for idx, class := range was {
						had[class]++
						if fit.Pix[idx] == class {
							has[class]++
						} else if class != proto.CCup || fit.Pix[idx] != proto.CDark {
							off++
						}
					}
					for _, class := range []int{proto.CGreen, proto.CSand, proto.CWater} {
						if had[class] > 40 && has[class] < had[class]/2 {
							t.Errorf("hole %d camera %d: class %d kept %d of %d pixels", hi+1, ci, class, has[class], had[class])
						}
					}
					pct := 100 * float64(off) / float64(len(was))
					sum, worst = sum+pct, math.Max(worst, pct)
				}
				t.Logf("hole %d: %.2f%% off in the mean, %.1f%% at worst, biggest scene %d", hi+1, sum/float64(len(cams)), worst, big)
				if worst > 3 || big > 2048 {
					t.Errorf("hole %d: %.1f%% off, %d bytes", hi+1, worst, big)
				}
			})
		}
	}
}
