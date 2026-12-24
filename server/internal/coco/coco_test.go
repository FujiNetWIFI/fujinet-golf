package coco

import (
	"testing"

	"fujigolf/internal/proto"
)

// TestPage2: a page of one class is that class's fill, row by row; a byte
// two classes share has each one's pixels; on the map a crown is dark.
func TestPage2(t *testing.T) {
	const w, h = 16, 8
	pix := make([]uint8, w*h)
	for c := uint8(0); c < proto.NClasses; c++ {
		for i := range pix {
			pix[i] = c
		}
		for i, b := range Page2(&PMode3, pix, w, h, false) {
			if want := PMode3[c][i/(w/4)&3]; b != want {
				t.Fatalf("class %d byte %d: %02x, the fill's is %02x", c, i, b, want)
			}
		}
	}
	for i := range pix { // the rough's first three pixels of a row, then sand
		pix[i] = proto.CSand
		if i%w < 3 {
			pix[i] = proto.CRough
		}
	}
	page := Page2(&PMode3, pix, w, h, false)
	for y := 0; y < h; y++ {
		want := PMode3[proto.CRough][y&3]&0xFC | PMode3[proto.CSand][y&3]&0x03
		if page[y*w/4] != want {
			t.Fatalf("row %d: %02x, want %02x", y, page[y*w/4], want)
		}
	}
	for i := range pix {
		pix[i] = proto.CLeaf
	}
	if got := Page2(&PMode3, pix, w, h, true)[0]; got != PMode3[proto.CDark][0] {
		t.Fatalf("a crown on the map is %02x", got)
	}
}

// TestFills2: the ground's classes differ from one another on every row,
// so a strip one row high shows what it is wherever it lands.
func TestFills2(t *testing.T) {
	ground := []uint8{proto.CRough, proto.CFairway, proto.CGreen, proto.CSand, proto.CWater}
	for i, a := range ground {
		for _, b := range ground[i+1:] {
			for y := 0; y < 4; y++ {
				if PMode3[a][y] == PMode3[b][y] {
					t.Errorf("classes %d and %d are the same on row %d", a, b, y)
				}
			}
		}
	}
}

// TestPixels: what Put writes, Get reads, and nothing beside it moves.
func TestPixels(t *testing.T) {
	two := make([]byte, 2*Cols2)
	for x := 0; x < W2; x++ {
		Put2(two, Cols2, x, 1, uint8(x%4))
	}
	for x := 0; x < W2; x++ {
		if Get2(two, Cols2, x, 1) != uint8(x%4) || Get2(two, Cols2, x, 0) != 0 {
			t.Fatalf("PMODE 3 pixel %d", x)
		}
	}
	if two[Cols2] != 0x1B { // green, yellow, blue, red: the leftmost in the high bits
		t.Fatalf("the first byte is %02x", two[Cols2])
	}
	three := make([]byte, 2*Cols3)
	for x := 0; x < W3; x++ {
		Put3(three, Cols3, x, 1, uint8(x%16))
	}
	for x := 0; x < W3; x++ {
		if Get3(three, Cols3, x, 1) != uint8(x%16) || Get3(three, Cols3, x, 0) != 0 {
			t.Fatalf("GIME pixel %d", x)
		}
	}
	if three[Cols3] != 0x01 {
		t.Fatalf("the first byte is %02x", three[Cols3])
	}
	Put2(two, Cols2, W2, 0, 3) // off the row: nothing
	Put3(three, Cols3, -1, 0, 3)
}

// TestPage3: a class is its slot, both pixels of every byte.
func TestPage3(t *testing.T) {
	pix := []uint8{proto.CSky, proto.CWater, proto.CSand, proto.CSand}
	page := Page3(pix, 4, 1, false)
	if page[0] != P3Sky<<4|P3Water || page[1] != P3Sand<<4|P3Sand {
		t.Fatalf("page % x", page)
	}
}

// TestCodes: an RGB monitor shows the palette as it was asked for (every
// colour of it is one the GIME has), and the codes are six bits.
func TestCodes(t *testing.T) {
	for i, c := range Codes3(false) {
		if got := Shown(c, false); got != rgbOf(Palette3[i]) {
			t.Errorf("slot %d: wanted %06x, an RGB monitor shows %v", i, Palette3[i], got)
		}
	}
	for i, c := range Codes3(true) {
		if c > 63 {
			t.Errorf("slot %d: code %d", i, c)
		}
	}
	if Code(0x55AAFF, false) != 0x1D { // R1 G2 B3: the bits R1 G1 B1 R0 G0 B0
		t.Fatalf("the sky's code is %02x", Code(0x55AAFF, false))
	}
}

// TestText: a letter of the CoCo 1/2 is one byte a row, of the CoCo 3 four.
func TestText(t *testing.T) {
	two := make([]byte, Cols2*Rows2)
	Text2(two, 1, 2, "I", Yellow, Blue)
	for r := 0; r < 8; r++ {
		m := Glyph2('I', r)
		for x := 0; x < 4; x++ {
			want := uint8(Blue)
			if m>>(3-x)&1 != 0 {
				want = Yellow
			}
			if got := Get2(two, Cols2, 8+x, 8+r); got != want {
				t.Fatalf("CoCo 1/2 row %d pixel %d: %d", r, x, got)
			}
		}
	}
	if Glyph2('a', 0) != Glyph2('A', 0) || Glyph2(0x7F, 0) != 0 {
		t.Fatal("the CoCo 1/2's letters are capitals only")
	}
	three := make([]byte, Cols3*Rows3)
	Text3(three, 0, 1, "A", P3White, P3Black)
	n := 0
	for r := 0; r < 8; r++ {
		for x := 0; x < 8; x++ {
			if Get3(three, Cols3, 8+x, r) == P3White {
				n++
			}
		}
	}
	if n == 0 || Get3(three, Cols3, 0, 0) != 0 {
		t.Fatalf("CoCo 3: %d pixels of the letter", n)
	}
}
