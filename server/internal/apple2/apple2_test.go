package apple2

import (
	"testing"

	"fujigolf/internal/proto"
)

// TestHGRPage: a page of one class is that class's fill bytes; a byte two
// classes share has each one's dots and the palette bit of either.
func TestHGRPage(t *testing.T) {
	const w, h = 28, 8
	pix := make([]uint8, w*h)
	for c := uint8(0); c < proto.NClasses; c++ {
		for i := range pix {
			pix[i] = c
		}
		page := HGRPage(&HGR, pix, w, h, false)
		for i, b := range page {
			if want := HGRByte(&HGR, c, i/4, i%4); b != want {
				t.Fatalf("class %d byte %d: %02x, the fill's is %02x", c, i, b, want)
			}
		}
	}
	// sky's first three dots, then sand: sky's palette bit, each one's dots
	for i := range pix {
		pix[i] = proto.CSand
		if i%w < 3 {
			pix[i] = proto.CSky
		}
	}
	page := HGRPage(&HGR, pix, w, h, false)
	for y := 0; y < h; y++ {
		want := HGRByte(&HGR, proto.CSky, y, 0)&0x87 | HGRByte(&HGR, proto.CSand, y, 0)&0x78
		if page[y*4] != want {
			t.Fatalf("row %d: %02x, want %02x", y, page[y*4], want)
		}
	}
	// the fills repeat every four rows and eight bytes: the client's table
	for c := uint8(0); c < proto.NClasses; c++ {
		for y := 0; y < 4; y++ {
			for col := 0; col < 8; col++ {
				if HGRByte(&HGR, c, y, col) != HGRByte(&HGR, c, y+4, col+8) {
					t.Fatalf("class %d does not repeat at row %d byte %d", c, y, col)
				}
			}
		}
	}
	// on the map the trees are all dark
	for i := range pix {
		pix[i] = proto.CLeaf
	}
	if got := HGRPage(&HGR, pix, w, h, true)[0]; got != HGRByte(&HGR, proto.CDark, 0, 0) {
		t.Fatalf("a leaf on the map is %02x", got)
	}
}

// TestHalves: a class with colour is in one half, the outline's black in
// both; on a screen of one colour every class is in both.
func TestHalves(t *testing.T) {
	a, b := HGRMasks(&HGR)
	all := 1<<proto.NClasses - 1
	if a|b != all || a&b&(1<<proto.CCup) == 0 || a&(1<<proto.CSky) != 0 || b&(1<<proto.CFairway) != 0 {
		t.Fatalf("halves %b and %b", a, b)
	}
	if a, b := HGRMasks(&HGRMono); a != all || b != all {
		t.Fatalf("one-colour halves %b and %b", a, b)
	}
}

// TestColours: a hi-res dot alone is violet, green, blue or orange by its
// column and its byte's palette bit, and two side by side are white; a
// double hi-res pixel is the colour plotted.
func TestColours(t *testing.T) {
	for _, k := range []struct {
		b    byte
		x    int
		want uint8
	}{{0x01, 1, Violet}, {0x02, 3, Green}, {0x81, 2, MediumBlue}, {0x82, 4, Orange}, {0x03, 1, White}, {0x83, 2, White}} {
		s := HGRSignal([]byte{k.b, 0}, 2, 1)
		if got := s.window(k.x-1, 0); got != k.want {
			t.Errorf("byte %02x: colour %d at %d, want %d", k.b, got, k.x, k.want)
		}
	}
	aux, main := make([]byte, 80), make([]byte, 80)
	for x := 0; x < 140; x++ {
		DHGRPlot(aux, main, 40, x, 1, uint8(x&15))
	}
	s := DHGRSignal(aux, main, 40, 2)
	for x := 0; x < 140; x++ {
		if got := s.window(4*x, 1); got != uint8(x&15) {
			t.Fatalf("pixel %d is colour %d", x, got)
		}
	}
	for i, b := range aux {
		if (b|main[i])&0x80 != 0 || (i < 40 && b|main[i] != 0) {
			t.Fatalf("byte %d: %02x %02x", i, b, main[i])
		}
	}
}

// TestText: a letter keeps a dot clear at each side of its cell and a row
// under it, and the double hi-res letters are the same dots doubled.
func TestText(t *testing.T) {
	for ch := byte(0x20); ch < 0x60; ch++ {
		for r := 0; r < 8; r++ {
			if g := Glyph(ch, r); g&0xC1 != 0 || (r == 7 && g != 0) {
				t.Fatalf("%q row %d: %02x", ch, r, g)
			}
		}
	}
	if Glyph('a', 0) != Glyph('A', 0) || Glyph('A', 0) == 0 || Glyph(0x7F, 0) != 0 {
		t.Fatal("letters")
	}
	aux, main := make([]byte, 40*16), make([]byte, 40*16)
	DHGRText(aux, main, 40, 1, " HOLE 2")
	a := DHGRSignal(aux, main, 40, 16)
	b := &Signal{W: 560, H: 16, On: make([]bool, 560*16)}
	b.Text(1, " HOLE 2")
	lit := 0
	for i := range a.On {
		if a.On[i] != b.On[i] {
			t.Fatalf("dot %d,%d differs", i%560, i/560)
		}
		if a.On[i] {
			lit++
		}
	}
	if lit == 0 {
		t.Fatal("no letters")
	}
}
