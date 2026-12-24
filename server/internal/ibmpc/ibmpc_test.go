package ibmpc

import (
	"testing"

	"fujigolf/internal/proto"
)

func flat(c uint8) []uint8 {
	pix := make([]uint8, W*H)
	for i := range pix {
		pix[i] = c
	}
	return pix
}

// TestFillBytes: a picture of one class is its fill's bytes, every byte of
// a row the same: the client fills a run with one byte (CGA) or two (the
// sixteen), whatever the run's place.
func TestFillBytes(t *testing.T) {
	for _, set := range CGASets {
		m := Mode{Ver: CGA, Set: set}
		for c := uint8(0); c < proto.NClasses; c++ {
			b := CGA.Pack(m.Picture(flat(c), 57, proto.SkView))
			for i, v := range b {
				if want := set.CGAByte(c, i/CGA.RowBytes()); v != want {
					t.Fatalf("%s class %d byte %d: %02x, the fill's is %02x", set.Name, c, i, v, want)
				}
			}
		}
		for _, v := range set.Colours() {
			if v > 15 {
				t.Fatalf("%s: colour %d", set.Name, v)
			}
		}
	}
	for _, fills := range []*[proto.NClasses]Grid{&JRFills, &JRSolid} {
		m := Mode{Ver: JR, Fills: fills}
		for c := uint8(0); c < proto.NClasses; c++ {
			b := JR.Pack(m.Picture(flat(c), 57, proto.SkView))
			for i, v := range b {
				if want := JRBytes(fills, c, i/JR.RowBytes())[i%JR.RowBytes()&1]; v != want {
					t.Fatalf("class %d byte %d: %02x, the fill's is %02x", c, i, v, want)
				}
			}
		}
	}
}

// TestPack: the leftmost pixel is the high bits; the screen's lines are
// where the hardware puts them.
func TestPack(t *testing.T) {
	if b := CGA.Pack([]uint8{1, 2, 3, 0}); len(b) != 1 || b[0] != 0x6C {
		t.Fatalf("CGA: %x", b)
	}
	if b := JR.Pack([]uint8{0xA, 0x5}); len(b) != 1 || b[0] != 0xA5 {
		t.Fatalf("the sixteen: %x", b)
	}
	for _, c := range []struct {
		v    Ver
		y, o int
	}{{CGA, 0, 0}, {CGA, 1, 0x2000}, {CGA, 2, 80}, {CGA, 199, 0x2000 + 99*80},
		{JR, 1, 0x2000}, {JR, 3, 0x6000}, {JR, 4, 160}, {JR, 199, 0x6000 + 49*160}, {VGA, 199, 199 * 320}} {
		if got := c.v.LineOffset(c.y); got != c.o {
			t.Fatalf("%v line %d at %x, want %x", c.v, c.y, got, c.o)
		}
	}
}

// TestVGA: every pixel of a class is in that class's part of the DAC,
// whatever the horizon; the sky lightens down to the horizon and the
// ground darkens down from it; the map is one step with its grain.
func TestVGA(t *testing.T) {
	for _, hz := range []int{-1, 0, 1, 2, 57, 100, H - 2, H - 1} {
		for _, kind := range []int{proto.SkView, proto.SkPutt, proto.SkMap} {
			r := NewVGARows(hz, kind)
			for c := uint8(0); c < proto.NClasses; c++ {
				lo, n := int(VGAStart[c]), RampLen
				switch VGAKind[c] {
				case vFlat:
					n = 1
				case vSky:
					n = SkyShades
				}
				for y := 0; y < H; y++ {
					for x := 0; x < W; x++ {
						if v := int(r.Colour(c, x, y)); v < lo || v >= lo+n {
							t.Fatalf("horizon %d kind %d class %d at %d,%d: colour %d, not in %d-%d", hz, kind, c, x, y, v, lo, lo+n-1)
						}
					}
				}
			}
		}
	}
	r := NewVGARows(57, proto.SkView)
	for y := 1; y < H; y++ {
		if y < 57 && r.Sky[y][0]+1 < r.Sky[y-1][0] {
			t.Fatalf("the sky darkens at row %d", y)
		}
		if y > 57 && r.Ground[y][0]+1 < r.Ground[y-1][0] {
			t.Fatalf("the ground lightens at row %d", y)
		}
	}
	if r.Sky[0][0] != 0 || r.Sky[56][0] != SkyShades-1 || r.Ground[57][0] != 0 || r.Ground[H-1][0] != RampTop {
		t.Fatalf("the ramps' ends: sky %d-%d, ground %d-%d", r.Sky[0][0], r.Sky[56][0], r.Ground[57][0], r.Ground[H-1][0])
	}
	var thin, thick int
	for i := range Noise[0] {
		thin += int(Noise[0][i])
		thick += int(Noise[1][i])
	}
	if thin < 6 || thin > 20 || thick < 24 || thick > 40 {
		t.Fatalf("the grain: %d and %d of 64", thin, thick)
	}
	for i, c := range DAC {
		for _, g := range c {
			if g > 63 {
				t.Fatalf("DAC %d: %v", i, c)
			}
		}
	}
}

// TestGolfer: every pose has every part of him, stays in his box, and
// leaves the ball's place clear.
func TestGolfer(t *testing.T) {
	for p := 0; p < Poses; p++ {
		g := Golfer(p)
		var seen [GRegions]int
		for y := range g {
			for x := range g[y] {
				seen[g[y][x]]++
			}
		}
		for r := GEdge; r < GRegions; r++ {
			if seen[r] == 0 {
				t.Fatalf("pose %d has no part %d", p, r)
			}
		}
		for dx := 0; dx < BallW(2); dx++ {
			if x := GolferDX + dx; x < GolferW && g[GolferDY][x] != GClear {
				t.Fatalf("pose %d covers the ball at %d", p, x)
			}
		}
		for _, m := range []Mode{{Ver: CGA, Set: CGASets[0]}, {Ver: JR}, {Ver: VGA}} {
			val, on := m.GolferPix(p)
			// the client's form of him draws the same pixels, and is small
			runs := m.GolferRuns(p)
			if v2, on2 := m.GolferFromRuns(runs); v2 != val || on2 != on {
				t.Fatalf("%v pose %d: its runs draw another picture", m.Ver, p)
			}
			if len(runs) > 900 || len(m.Codes()) > 32 {
				t.Fatalf("%v pose %d: %d bytes of runs, %d codes", m.Ver, p, len(runs), len(m.Codes()))
			}
			for y := range val {
				for x := range val[y] {
					if on[y][x] != (g[y][x] != GClear) || int(val[y][x]) >= len(m.Palette()) {
						t.Fatalf("%v pose %d at %d,%d: value %d", m.Ver, p, x, y, val[y][x])
					}
				}
			}
		}
	}
}

// TestGauge: the rows the game's rule gives: the line, the ticks, the
// zones; filled, a tick is a gap.
func TestGauge(t *testing.T) {
	if z, k := GaugeAt(0, 0); z != ZoneSwing || k != GaugeLine {
		t.Fatalf("the line: %d %d", z, k)
	}
	if z, k := GaugeAt(-3, 50); z != ZoneUnder || k != GaugeHatchA {
		t.Fatalf("under the line: %d %d", z, k)
	}
	if z, k := GaugeAt(BarG+3, 0); z != ZoneOver || k != GaugeHatchA {
		t.Fatalf("over: %d %d", z, k)
	}
	if z, k := GaugeAt(BarG+3, BarMax); z != ZoneOver || k != GaugeFill {
		t.Fatalf("over, filled: %d %d", z, k)
	}
	if _, k := GaugeAt(28, 0); k != GaugeTick {
		t.Fatalf("10%%: %d", k)
	}
	if _, k := GaugeAt(28, 40); k != GaugeEmpty {
		t.Fatalf("10%%, filled: %d", k)
	}
	if _, k := GaugeAt(30, 40); k != GaugeFill {
		t.Fatalf("a filled row: %d", k)
	}
	m := Mode{Ver: JR}
	row := m.GaugeRow(ZoneSwing, GaugeFill)
	if row[0] != JRThings.Rail || row[GaugeW-1] != JRThings.Rail || row[5] != JRThings.Zone[ZoneSwing] {
		t.Fatalf("a filled row: %v", row)
	}
}
