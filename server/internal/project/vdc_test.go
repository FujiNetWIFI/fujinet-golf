package project_test

import (
	"sort"
	"testing"
	"time"

	"fujigolf/internal/o2"
	"fujigolf/internal/project"
	"fujigolf/internal/proto"
	"fujigolf/internal/view"
)

// vdcObeys holds a fitted picture to what the client's interrupts have time
// for and the chip can show.
func vdcObeys(t *testing.T, name string, cp project.Caps, sc *view.Scene) {
	t.Helper()
	pic := sc.Vdc
	if len(pic.Bands) > cp.VdcBands() || len(pic.Quads) > cp.VdcQuads() || len(pic.Singles) > cp.VdcSingles(sc.Kind) {
		t.Fatalf("%s: %d bands, %d quads, %d singles", name, len(pic.Bands), len(pic.Quads), len(pic.Singles))
	}
	loads := 0
	for num, band := range pic.Bands {
		if band.Load {
			loads++
		}
		if band.Back > 7 || band.Grid > 15 || band.Row&1 != 0 {
			t.Fatalf("%s: band %d is %+v", name, num, band)
		}
		if num == 0 {
			continue
		}
		before, need := pic.Bands[num-1], o2.AfterInk
		if before.Load {
			need = o2.AfterGrd
		}
		if num > 1 && band.Row-before.Row < need {
			t.Fatalf("%s: bands at rows %d and %d (load %v)", name, before.Row, band.Row, before.Load)
		}
		if !band.Load && band.Back == before.Back && band.Grid == before.Grid {
			t.Fatalf("%s: band %d changes nothing", name, num)
		}
	}
	if last := pic.Bands[len(pic.Bands)-1]; len(pic.Bands) > 1 && (o2.PicH-last.Row < o2.AfterInk || last.Load && o2.PicH-last.Row < o2.AfterGrd) {
		t.Fatalf("%s: the last band at row %d is too near the end", name, last.Row)
	}
	if loads > o2.MaxLoads {
		t.Fatalf("%s: %d loads", name, loads)
	}
	var busy [o2.PicW * o2.PicH]bool
	cell := func(ch o2.Char) {
		if ch.X < 0 || ch.X+8 > o2.PicW || ch.Y < 0 || ch.Y+ch.Lines() > o2.PicH || ch.Y&1 != 0 || ch.Lines() < 2 {
			t.Fatalf("%s: a character at %+v", name, ch)
		}
		for row := ch.Y; row < ch.Y+ch.Lines(); row++ {
			for col := ch.X; col < ch.X+8; col++ {
				if busy[row*o2.PicW+col] {
					t.Fatalf("%s: two characters at %d,%d", name, col, row)
				}
				busy[row*o2.PicW+col] = true
			}
		}
	}
	for _, qd := range pic.Quads {
		for _, ch := range qd.At {
			if ch.From != qd.At[3].From || ch.Y != qd.Y {
				t.Fatalf("%s: a quad of uneven characters %+v", name, qd)
			}
			cell(ch)
		}
	}
	for _, ch := range pic.Singles {
		cell(ch)
	}
	if sc.Kind != proto.SkMap {
		for _, ch := range o2.Gauge(0) {
			cell(ch) // (the gauge's place is kept free)
		}
	}
}

// TestVdcTime: the fit is made for every turn of the view, so it may not
// take long.
func TestVdcTime(t *testing.T) {
	cp := project.Presets["o2"]
	var took []time.Duration
	for _, name := range []string{"sio-springs"} {
		c := load(t, name)
		for hi := range c.Holes {
			h := &c.Holes[hi]
			for _, cam := range cameras(h, cp) {
				pic := project.Render(h, cam, cp, h.Tee.Heading(h.Pin))
				start := time.Now()
				project.Fit(pic, cp)
				took = append(took, time.Since(start))
			}
		}
	}
	sort.Slice(took, func(a, b int) bool { return took[a] < took[b] })
	t.Logf("%d fits: median %v, worst %v", len(took), took[len(took)/2], took[len(took)-1])
}

// TestVdcRegs: a character's registers and back.
func TestVdcRegs(t *testing.T) {
	for glyph := uint8(0); glyph < o2.NGlyphs; glyph++ {
		for from := uint8(0); from < 7; from++ {
			for row := 0; row < o2.PicH-14; row += 2 {
				ch := o2.Char{X: int(glyph) * 2, Y: row, Glyph: glyph, From: from, Ink: 8 + glyph%8}
				if got := o2.CharOf(ch.Regs()); got != ch {
					t.Fatalf("%+v came back %+v", ch, got)
				}
			}
		}
	}
}

// TestVdcFaith: over the built-in courses, how much of a picture is shown in
// a colour that is not its class's, and that the green, the water, the
// sand and the fairway are there where they can be seen at all.
func TestVdcFaith(t *testing.T) {
	cp := project.Presets["o2"]
	names := [3]string{"view", "putt", "map"}
	var wrong [3][]float64
	var bands, loads [16]int
	bytes, lost, most := 0, 0, 0
	for _, name := range []string{"sio-springs", "cartridge-creek"} {
		c := load(t, name)
		for hi := range c.Holes {
			h := &c.Holes[hi]
			for ci, cam := range cameras(h, cp) {
				pic := project.Render(h, cam, cp, h.Tee.Heading(h.Pin))
				class := append([]uint8(nil), pic.Pix...)
				fit := project.Fit(pic, cp)
				bytes = max(bytes, len(fit.Scene()))
				bands[len(fit.Vdc.Bands)]++
				num := 0
				for _, band := range fit.Vdc.Bands {
					if band.Load {
						num++
					}
				}
				loads[num]++
				want := &o2.Client.Want[cam.Kind]
				off := 0
				var have, kept [proto.NClasses]int
				for at, ink := range fit.Pix {
					have[class[at]]++
					if ink == want[class[at]] || class[at] >= proto.CLeaf && ink&7 == o2.DimGreen || class[at] == proto.CWater && ink&7 == o2.DimBlue {
						kept[class[at]]++
					} else if class[at] != proto.CTrunk {
						off++
					}
				}
				wrong[cam.Kind] = append(wrong[cam.Kind], 100*float64(off)/float64(len(class)))
				for _, one := range []int{proto.CFairway, proto.CGreen, proto.CSand, proto.CWater} {
					if have[one] >= 100 && kept[one] == 0 {
						lost++
						t.Logf("%s hole %d camera %d: none of %d pixels of class %d", name, hi+1, ci, have[one], one)
						most = max(most, have[one])
					}
				}
			}
		}
	}
	for kind, all := range wrong {
		sort.Float64s(all)
		t.Logf("%s: %d pictures, %.1f%% of a picture off in the middle, %.1f%% at worst", names[kind], len(all), all[len(all)/2], all[len(all)-1])
		if all[len(all)-1] > 20 {
			t.Errorf("%s: %.1f%% of a picture is off", names[kind], all[len(all)-1])
		}
	}
	t.Logf("bands %v, loads %v; the biggest scene %d bytes; %d things lost, the biggest %d pixels", bands, loads, bytes, lost, most)
	if most > 400 {
		t.Errorf("a thing of %d pixels is not shown at all", most)
	}
}
