package project_test

import (
	"fmt"
	"sort"
	"testing"

	"fujigolf/internal/course"
	"fujigolf/internal/project"
	"fujigolf/internal/proto"
	"fujigolf/internal/view"
)

// splitObeys holds a split picture to its family's rules: the bands' rows
// and their writes; a slot written (its ink, or only its shade) after rows
// of rest in which nothing is drawn in it; the split moved only across
// pixels both sides show in one colour; slot 0 out of the first band and
// free again at the end.
func splitObeys(t *testing.T, name string, cp project.Caps, sc *view.Scene) {
	t.Helper()
	bands := sc.Split
	if len(bands) > cp.Bands() || bands[0].Row != 0 || bands[len(bands)-1].Row != cp.H {
		t.Fatalf("%s: %d bands from row %d to %d", name, len(bands), bands[0].Row, bands[len(bands)-1].Row)
	}
	side := func(band project.SplitBand, col int) (int, [4]uint8) {
		if col/proto.SplitGrid < band.Split {
			return 0, band.Left
		}
		return 1, band.Right
	}
	// which slots each side of each row shows
	used := make([][2][4]bool, cp.H)
	at := 0
	rowBand := make([]int, cp.H)
	for row := 0; row < cp.H; row++ {
		for bands[at+1].Row <= row {
			at++
		}
		rowBand[row] = at
		for col := 0; col < cp.W; col++ {
			which, inks := side(bands[at], col)
			slot := sc.Slot[row*cp.W+col]
			if inks[slot]&proto.InkMask >= proto.InkNone {
				t.Fatalf("%s: pixel %d,%d is slot %d, which holds nothing", name, col, row, slot)
			}
			used[row][which][slot] = true
		}
	}
	if bands[0].Left[0] != proto.InkNone || bands[0].Right[0] != proto.InkNone {
		t.Fatalf("%s: the first band's slot 0 holds %x and %x", name, bands[0].Left[0], bands[0].Right[0])
	}
	if end := bands[len(bands)-1]; end.Left[0] != proto.InkNone || end.Right[0] != proto.InkNone {
		t.Fatalf("%s: the end leaves slot 0 holding %x and %x", name, end.Left[0], end.Right[0])
	}
	if shape := project.SplitShapes[cp.Plat]; shape != nil && shape.MidTo > 0 && sc.Kind != proto.SkMap {
		found := false
		for _, band := range bands {
			found = found || (band.Row >= shape.MidFrom && band.Row <= shape.MidTo)
		}
		if !found {
			t.Fatalf("%s: no band begins on rows %d to %d", name, shape.MidFrom, shape.MidTo)
		}
	}
	if all := cp.AllWrites(); all > 0 {
		sum := 0
		for _, num := range sc.Writes[1:] {
			sum += num
		}
		if sum > all {
			t.Fatalf("%s: the bands after the first write %d registers", name, sum)
		}
	}
	for num := 1; num < len(bands); num++ {
		was, now := bands[num-1], bands[num]
		if now.Row-was.Row < cp.Gap() {
			t.Fatalf("%s: bands at rows %d and %d", name, was.Row, now.Row)
		}
		if most := cp.Writes(); sc.Writes[num] > most {
			t.Fatalf("%s: the band at row %d writes %d registers", name, now.Row, sc.Writes[num])
		}
		for back := max(0, now.Row-cp.Rest()); back < now.Row; back++ {
			for slot := 0; slot < 4; slot++ {
				if was.Left[slot] != now.Left[slot] && used[back][0][slot] {
					t.Fatalf("%s: the band at row %d writes the left's slot %d, which row %d shows", name, now.Row, slot, back)
				}
				if was.Right[slot] != now.Right[slot] && used[back][1][slot] {
					t.Fatalf("%s: the band at row %d writes the right's slot %d, which row %d shows", name, now.Row, slot, back)
				}
			}
			if was.Split != now.Split {
				for col := min(was.Split, now.Split) * proto.SplitGrid; col < max(was.Split, now.Split)*proto.SplitGrid; col++ {
					slot := sc.Slot[back*cp.W+col]
					// (the band writes its colours before it moves the split)
					if now.Left[slot] != now.Right[slot] {
						t.Fatalf("%s: the band at row %d moves the split over pixel %d,%d, whose slot %d the sides hold differently", name, now.Row, col, back, slot)
					}
				}
			}
		}
	}
}

type splitTally struct {
	each                    []float64
	lost, total             [proto.NInks]int
	bands, writes, bytes    []int
	noBall, noGolfer, noAim int
	views                   int
	shift                   []float64 // of a view's or a putt's pixels, those that change ink while the left's registers are taken
	loud, apart             []int     // margin rows in a thing's ink; not the ink of the pixel beside them
	loudViews               int
	shiftLoud               []int // the ground's pixels that turn a thing's colour while the gauge is up
}

func pct(vals []float64) (mean, p90, most float64) {
	sorted := append([]float64(nil), vals...)
	sort.Float64s(sorted)
	for _, val := range sorted {
		mean += val
	}
	return mean / float64(len(sorted)), sorted[len(sorted)*9/10], sorted[len(sorted)-1]
}

func ints(vals []int) (mid, p90, most int) {
	sorted := append([]int(nil), vals...)
	sort.Ints(sorted)
	return sorted[len(sorted)/2], sorted[len(sorted)*9/10], sorted[len(sorted)-1]
}

// TestSplit: every view of the built-in courses, fitted for the Astrocade:
// the family's rules hold, the bytes decode to the fitted picture, and how
// much of the picture the fit changed is said.
func TestSplit(t *testing.T) {
	cp := project.Presets["astro"]
	shape := project.SplitShapes[cp.Plat]
	var tally splitTally
	for _, file := range []string{"sio-springs", "cartridge-creek"} {
		crs := load(t, file)
		for hole := range crs.Holes {
			spot := &crs.Holes[hole]
			for cam, camera := range cameras(spot, cp) {
				name := fmt.Sprintf("%s hole %d camera %d", file, hole+1, cam)
				pic := project.Render(spot, camera, cp, spot.Tee.Heading(spot.Pin))
				before := append([]uint8(nil), pic.Pix...)
				fit := project.Fit(pic, cp)
				bytes := fit.Scene()
				sc, err := view.Decode(bytes, cp)
				if err != nil {
					t.Fatalf("%s: %v", name, err)
				}
				for at := range sc.Pix {
					if sc.Pix[at] != fit.Pix[at] {
						t.Fatalf("%s: pixel %d,%d is %d, fitted %d", name, at%cp.W, at/cp.W, sc.Pix[at], fit.Pix[at])
					}
				}
				splitObeys(t, name, cp, sc)
				tallySplit(&tally, cp, shape, camera, before, fit, sc, len(bytes))
			}
		}
	}
	mean, p90, most := pct(tally.each)
	t.Logf("%d views: pixels changed mean %.3f%% p90 %.3f%% max %.3f%%", tally.views, mean, p90, most)
	lost := ""
	for ink := range tally.total {
		if tally.total[ink] > 0 {
			lost += fmt.Sprintf(" %d:%.1f%%", ink, 100*float64(tally.lost[ink])/float64(tally.total[ink]))
		}
	}
	t.Logf("lost by ink:%s", lost)
	mean, p90, most = pct(tally.shift)
	t.Logf("pixels that change ink while the gauge is up: mean %.2f%% p90 %.2f%% max %.2f%%", mean, p90, most)
	mid, high, top := ints(tally.shiftLoud)
	all := 0
	for _, num := range tally.shiftLoud {
		all += num
	}
	t.Logf("...of them, the ground's pixels that turn white, the flag's or the golfer's colour: median %d p90 %d max %d, %d in all", mid, high, top, all)
	mid, high, top = ints(tally.bands)
	t.Logf("bands median %d p90 %d max %d", mid, high, top)
	mid, high, top = ints(tally.writes)
	t.Logf("writes after the first band: median %d p90 %d max %d", mid, high, top)
	mid, high, top = ints(tally.bytes)
	t.Logf("scene bytes median %d p90 %d max %d", mid, high, top)
	mid, high, top = ints(tally.loud)
	t.Logf("margin rows (of %d, two margins a row) in white, the flag's or the golfer's ink: median %d p90 %d max %d, in %d views", 2*cp.H, mid, high, top, tally.loudViews)
	mid, high, top = ints(tally.apart)
	t.Logf("margin rows not the ink of the pixel beside them: median %d p90 %d max %d", mid, high, top)
	t.Logf("views with no white at the ball %d, no ink for all the golfer %d, no white on some of the aim row %d", tally.noBall, tally.noGolfer, tally.noAim)
}

func tallySplit(tally *splitTally, cp project.Caps, shape *project.SplitShape, cam *project.Camera, before []uint8, fit *project.Fitted, sc *view.Scene, size int) {
	tally.views++
	bad := 0
	for at := range before {
		want := before[at]
		if fit.Pix[at] >= proto.NClasses {
			continue // the pin
		}
		tally.total[want]++
		if fit.Pix[at] != want {
			bad++
			tally.lost[want]++
		}
	}
	// the pin's own pixels: there if the picture has them
	if fit.PinH > 0 {
		for row := fit.PinY - fit.PinH + 1; row <= fit.PinY; row++ {
			if row >= 0 && row < cp.H {
				tally.total[proto.InkWhite]++
				if fit.Pix[row*cp.W+fit.PinX] != proto.InkWhite {
					tally.lost[proto.InkWhite]++
				}
			}
		}
	}
	tally.each = append(tally.each, 100*float64(bad)/float64(len(before)))
	tally.bands = append(tally.bands, len(sc.Split))
	sum := 0
	for _, num := range sc.Writes[1:] {
		sum += num
	}
	tally.writes = append(tally.writes, sum)
	tally.bytes = append(tally.bytes, size)
	loud, apart := marginRows(sc, cp)
	tally.loud = append(tally.loud, loud)
	tally.apart = append(tally.apart, apart)
	if loud > 0 {
		tally.loudViews++
	}
	has := func(col, row int, ink uint8) bool {
		if col < 0 || col >= cp.W || row < 0 || row >= cp.H {
			return true
		}
		at := 0
		for sc.Split[at+1].Row <= row {
			at++
		}
		inks := sc.Split[at].Right
		if col/proto.SplitGrid < sc.Split[at].Split {
			inks = sc.Split[at].Left
		}
		for _, held := range inks {
			if held&proto.InkMask == ink {
				return true
			}
		}
		return false
	}
	if fit.BallX >= 0 && fit.BallX < cp.W && fit.BallY >= 0 && fit.BallY < cp.H {
		if !has(fit.BallX, fit.BallY, proto.InkWhite) || !has(fit.BallX+1, fit.BallY, proto.InkWhite) {
			tally.noBall++
		}
		if cam.Kind == proto.SkView {
			left, top, wide, tall := shape.Golfer(fit.BallX, fit.BallY)
			miss := false
			for row := top; row < top+tall; row++ {
				for col := left; col < left+wide; col += 1 {
					if !has(col, row, proto.InkGolfer) {
						miss = true
					}
				}
			}
			if miss {
				tally.noGolfer++
			}
		}
	}
	if cam.Kind != proto.SkMap {
		moved, loud, at := 0, 0, 0
		for row := 0; row < cp.H; row++ {
			for sc.Split[at+1].Row <= row {
				at++
			}
			band := sc.Split[at]
			for col := 8; col < band.Split*proto.SplitGrid; col++ {
				if slot := sc.Slot[row*cp.W+col]; band.Right[slot]&proto.InkMask != band.Left[slot]&proto.InkMask {
					moved++
					if ink := band.Right[slot] & proto.InkMask; ink >= proto.NClasses && ink != proto.InkNone && band.Left[slot]&proto.InkMask < proto.NClasses {
						loud++
					}
				}
			}
		}
		tally.shift = append(tally.shift, 100*float64(moved)/float64(len(before)))
		tally.shiftLoud = append(tally.shiftLoud, loud)
		miss := false
		for col := 0; col < cp.W; col++ {
			if !has(col, fit.AimRow, proto.InkWhite) || !has(col, fit.AimRow-1, proto.InkWhite) {
				miss = true
			}
		}
		if miss {
			tally.noAim++
		}
	}
}

// marginRows counts, for each margin, the rows on which it shows an ink
// that is not the ground's: white, the flag's or the golfer's (a bar of it
// beside the picture); and the rows on which it is not the ink of the
// picture's pixel next to it.
func marginRows(sc *view.Scene, cp project.Caps) (loud, apart int) {
	at := 0
	for row := 0; row < cp.H; row++ {
		for sc.Split[at+1].Row <= row {
			at++
		}
		band := sc.Split[at]
		inks := [2]uint8{band.Left[band.Margin] & proto.InkMask, band.Right[band.Margin] & proto.InkMask}
		edge := [2]int{0, cp.W - 1}
		for side, ink := range inks {
			if ink >= proto.NClasses && ink != proto.InkNone {
				loud++
			}
			col := edge[side]
			held := band.Right
			if col/proto.SplitGrid < band.Split {
				held = band.Left
			}
			if held[sc.Slot[row*cp.W+col]]&proto.InkMask != ink {
				apart++
			}
		}
	}
	return loud, apart
}

var _ = course.Pt{}
