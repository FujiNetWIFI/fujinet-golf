package vcs_test

import (
	"testing"

	"fujigolf/courses"
	"fujigolf/internal/course"
	"fujigolf/internal/look"
	"fujigolf/internal/project"
	"fujigolf/internal/proto"
	"fujigolf/internal/vcs"
	"fujigolf/internal/view"
)

func cameras(hole *course.Hole, caps project.Caps) []*project.Camera {
	mid := hole.Tee.Add(hole.Pin.Sub(hole.Tee).Mul(0.6))
	near := hole.Pin.Add(course.Dir(hole.Pin.Heading(hole.Tee)).Mul(40))
	return []*project.Camera{
		project.View(caps, hole.Tee, hole.Tee.Heading(hole.Pin)),
		project.View(caps, mid, mid.Heading(hole.Pin)+0.3),
		project.View(caps, near, near.Heading(hole.Pin)),
		project.View(caps, hole.Pin, 2.5),
		project.Putt(caps, hole.Pin.Add(course.Dir(hole.Pin.Heading(hole.Tee)).Mul(6)), hole.Pin),
		project.Putt(caps, hole.Pin.Add(course.Pt{X: -0.4, Y: 0.5}), hole.Pin),
		project.Map(caps, hole),
	}
}

// TestPixel: the forty pixels of a row are forty different bits of its six
// playfield bytes, PF0's in its high four, and the pole's bit is none of
// them.
func TestPixel(t *testing.T) {
	seen := map[[2]int]bool{}
	for col := 0; col < vcs.PicW; col++ {
		reg, bit := vcs.Pixel(col)
		if reg < vcs.RowLeft0 || reg > vcs.RowRight2 || bit == 0 || bit&(bit-1) != 0 {
			t.Fatalf("pixel %d: byte %d bit %02X", col, reg, bit)
		}
		if (reg == vcs.RowLeft0 || reg == vcs.RowRight0) && bit < 0x10 {
			t.Errorf("pixel %d is PF0's bit %02X, which the TIA does not show", col, bit)
		}
		spot := [2]int{reg, int(bit)}
		if seen[spot] {
			t.Errorf("pixel %d shares byte %d bit %02X", col, reg, bit)
		}
		seen[spot] = true
	}
	// the orders: PF0 its bit 4 first, PF1 its bit 7, PF2 its bit 0
	for _, want := range []struct {
		col, reg int
		bit      byte
	}{{0, vcs.RowLeft0, 0x10}, {3, vcs.RowLeft0, 0x80}, {4, vcs.RowLeft1, 0x80}, {11, vcs.RowLeft1, 0x01},
		{12, vcs.RowLeft2, 0x01}, {19, vcs.RowLeft2, 0x80}, {20, vcs.RowRight0, 0x10}, {39, vcs.RowRight2, 0x80}} {
		if reg, bit := vcs.Pixel(want.col); reg != want.reg || bit != want.bit {
			t.Errorf("pixel %d: byte %d bit %02X", want.col, reg, bit)
		}
	}
}

// TestPlanes: the eighty rows lie in the planes' three pages, each page's
// rows ending at its last byte, clear of the client's own bytes.
func TestPlanes(t *testing.T) {
	used := map[int]bool{}
	for row := 0; row < vcs.PicH; row++ {
		first := vcs.RowAt(row)
		for off := 0; off < vcs.RowBytes; off++ {
			spot := first + off
			if spot < 0 || spot >= vcs.PlaneLen || used[spot] {
				t.Fatalf("row %d byte %d at %d", row, off, spot)
			}
			if spot < vcs.StateLen || (spot >= vcs.StateLow && spot < vcs.StateLow+vcs.StateLen) {
				t.Fatalf("row %d is in the client's own bytes (%d)", row, spot)
			}
			used[spot] = true
		}
	}
	for _, last := range []int{vcs.ZoneMid - 1, vcs.ZoneLow - 1, vcs.PicH - 1} {
		if end := vcs.RowAt(last) + vcs.RowBytes; end%256 != 0 {
			t.Errorf("row %d ends at %d, not at a page's end", last, end)
		}
	}
}

// TestPictures: every view of the built-in courses, as the bytes the
// client is sent, becomes rows that paint the picture the server fitted,
// class for class in the classes' colours. And the things the kernel has in
// fixed places are there: the ball at rest on its row and column, the pin's
// flag above the third zone, where its player is the golfer's.
func TestPictures(t *testing.T) {
	caps := project.Presets["vcs"]
	views, bytes := 0, 0
	for _, name := range courses.Order {
		raw, err := courses.FS.ReadFile(name)
		if err != nil {
			t.Fatal(err)
		}
		crs, err := course.Parse(raw)
		if err != nil {
			t.Fatal(err)
		}
		for num := range crs.Holes {
			hole := &crs.Holes[num]
			for _, cam := range cameras(hole, caps) {
				fit := project.Fit(project.Render(hole, cam, caps, hole.Tee.Heading(hole.Pin)), caps)
				sent := fit.Scene()
				scene, err := view.Decode(sent, caps)
				if err != nil {
					t.Fatal(err)
				}
				scr, err := look.VcsScreen(scene, vcs.NTSC)
				if err != nil {
					t.Fatalf("%s hole %d: %v", name, num+1, err)
				}
				for spot, class := range scene.Pix {
					row, col := spot/vcs.PicW, spot%vcs.PicW
					got := scr.Rows[row][vcs.RowBack]
					if vcs.Lit(&scr.Rows[row], col) {
						got = scr.Rows[row][vcs.RowInk]
					}
					if got != vcs.Code(vcs.NTSC, vcs.Class[class]) {
						t.Fatalf("%s hole %d: pixel %d,%d is colour %02X, class %d", name, num+1, col, row, got, class)
					}
				}
				if scene.BallX >= 0 && (scene.BallY != vcs.RestRow || scene.BallX < 19 || scene.BallX > 20) {
					t.Fatalf("%s hole %d: the ball at rest is on %d,%d", name, num+1, scene.BallX, scene.BallY)
				}
				if scene.PinH > 0 {
					top, _, flagRows := vcs.PinShape(scene.PinY, scene.PinH)
					if top < 0 || top+flagRows > vcs.ZoneLow {
						t.Fatalf("%s hole %d: the flag is on rows %d-%d", name, num+1, top, top+flagRows-1)
					}
					for row := 0; row < vcs.PicH; row++ {
						if pole := scr.Rows[row][vcs.RowLeft0]&vcs.PoleBit != 0; pole != (row >= top && row <= scene.PinY) {
							t.Fatalf("%s hole %d: the pole's bit on row %d", name, num+1, row)
						}
					}
				}
				views++
				bytes = max(bytes, len(sent))
			}
		}
	}
	t.Logf("%d views, a scene at most %d bytes", views, bytes)
}

// TestGauge: the gauge stays in the upper two zones and off the seam's
// row, a height further up is never a row further down, the tenths of the
// power are rows of their own, and the row after its last shows nothing
// whatever the level.
func TestGauge(t *testing.T) {
	if vcs.GaugeTop < 0 || vcs.GaugeEnd >= vcs.ZoneLow-1 {
		t.Fatalf("the gauge is rows %d-%d", vcs.GaugeTop, vcs.GaugeEnd)
	}
	for height := -vcs.GaugeLow + 1; height <= vcs.GaugeMax; height++ {
		if vcs.GaugeRow(height) > vcs.GaugeRow(height-1) {
			t.Errorf("height %d is under height %d", height, height-1)
		}
	}
	rows := map[int]bool{vcs.GaugeRow(0): true, vcs.GaugeRow(vcs.GaugeFull): true}
	for _, tick := range vcs.GaugeTicks {
		if rows[vcs.GaugeRow(tick)] {
			t.Errorf("the tick at %d shares its row", tick)
		}
		rows[vcs.GaugeRow(tick)] = true
	}
	for level := 0; level <= vcs.GaugeMax; level++ {
		for row := vcs.GaugeEnd + 1; row < vcs.ZoneLow; row++ {
			if bits := vcs.GaugeByte(row, level); bits != 0 {
				t.Fatalf("level %d: row %d shows %02X", level, row, bits)
			}
		}
		for row := 0; row < vcs.GaugeTop; row++ {
			if bits := vcs.GaugeByte(row, level); bits != 0 {
				t.Fatalf("level %d: row %d shows %02X", level, row, bits)
			}
		}
		for row := vcs.GaugeLine; row <= vcs.GaugeEnd; row++ {
			if bits := vcs.GaugeByte(row, level); bits != 0xFF {
				t.Fatalf("level %d: row %d under the line shows %02X", level, row, bits)
			}
		}
	}
}

// TestGolfer: he stands in the third zone, clear of the row his players
// are set down on, and the ball at rest is his right half's last pixels.
func TestGolfer(t *testing.T) {
	if vcs.GolferTop <= vcs.ZoneLow-1 || vcs.GolferTop+vcs.GolferRows > vcs.PicH {
		t.Fatalf("the golfer is rows %d-%d", vcs.GolferTop, vcs.GolferTop+vcs.GolferRows-1)
	}
	if vcs.RestLeft != vcs.GolferLeft+14 {
		t.Errorf("the ball at rest is on clock %d", vcs.RestLeft)
	}
	// the ball in flight starts where the ball at rest is
	if left := vcs.FlightLeft(vcs.PicW/2<<8, 2); left != vcs.RestLeft {
		t.Errorf("the ball in flight starts on clock %d, the ball at rest is on %d", left, vcs.RestLeft)
	}
}

// TestWords: a row of words is thirty-six letters, and its ink is one the
// kernel takes.
func TestWords(t *testing.T) {
	scr := vcs.NewScreen(vcs.NTSC)
	scr.Header(18, 5, 25, 3, 45)
	scr.WordsMine(vcs.ClubText("1W", 250, false), 512, false, "FAIRWAY")
	for seat := 0; seat < proto.Seats; seat++ {
		scr.WordsOther(seat, "ABCDEFGH", 512, false, "FAIRWAY")
		if words := scr.Words[vcs.RowWords]; words.Ink == 0 || words.Ink == words.Back {
			t.Errorf("seat %d: ink %02X on %02X", seat, words.Ink, words.Back)
		}
	}
	if len(scr.Words[0].Text) != vcs.WordCols || vcs.WordRows != 2 {
		t.Errorf("%d columns, %d rows", len(scr.Words[0].Text), vcs.WordRows)
	}
}
