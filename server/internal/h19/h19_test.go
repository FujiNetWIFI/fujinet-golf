package h19_test

import (
	"math/rand/v2"
	"testing"

	"fujigolf/courses"
	"fujigolf/internal/course"
	"fujigolf/internal/h19"
	"fujigolf/internal/look"
	"fujigolf/internal/project"
	"fujigolf/internal/proto"
	"fujigolf/internal/view"
)

// tube is an H19 as far as the client uses one, written from the
// terminal's manual and not from term.go: what the bytes Term sends do to
// a real screen. It fails the test on anything the client must never send.
type tube struct {
	t        *testing.T
	cells    [h19.Rows][h19.Cols]h19.Cell
	row, col int // (col is 80 after the last column is written)
	rev      bool
	text     bool // graphics mode is off
}

func newTube(t *testing.T) *tube {
	crt := &tube{t: t}
	for row := range crt.cells {
		for col := range crt.cells[row] {
			crt.cells[row][col] = h19.Blank
		}
	}
	return crt
}

func (crt *tube) feed(out []byte) {
	for idx := 0; idx < len(out); idx++ {
		octet := out[idx]
		switch {
		case octet == 0x1B:
			idx++
			switch out[idx] {
			case 'E':
				if crt.row == h19.LastRow {
					crt.t.Fatal("ESC E on the 25th line wipes only that line")
				}
				for line := 0; line < h19.LastRow; line++ {
					for spot := range crt.cells[line] {
						crt.cells[line][spot] = h19.Blank
					}
				}
				crt.row, crt.col = 0, 0
			case 'H':
				crt.row, crt.col = 0, 0
			case 'K':
				for spot := min(crt.col, h19.Cols-1); spot < h19.Cols; spot++ {
					crt.cells[crt.row][spot] = h19.Blank
				}
			case 'Y':
				crt.row, crt.col = int(out[idx+1])-' ', int(out[idx+2])-' '
				idx += 2
				if crt.row < 0 || crt.row >= h19.Rows || crt.col < 0 || crt.col >= h19.Cols {
					crt.t.Fatalf("ESC Y to %d,%d", crt.row, crt.col)
				}
			case 'G':
				crt.text = true
			case 'F':
				crt.text = false
			case 'p':
				crt.rev = true
			case 'q':
				crt.rev = false
			default:
				crt.t.Fatalf("ESC %c", out[idx])
			}
		case octet == '\b':
			if crt.col > 0 {
				crt.col = min(crt.col, h19.Cols-1) - 1
			}
		case octet == '\r':
			crt.col = 0
		case octet == '\n':
			if crt.row >= h19.MsgRow {
				crt.t.Fatalf("a line feed on row %d", crt.row)
			}
			crt.row++
		case octet >= ' ' && octet < 0x7F:
			if crt.col >= h19.Cols { // (wrap is off: the last column again)
				crt.col = h19.Cols - 1
			}
			cell := h19.Cell(octet)
			if crt.text { // (only the caret is ever sent so)
				if octet != '^' {
					crt.t.Fatalf("%q out of graphics mode", octet)
				}
				cell = h19.Caret
			}
			if crt.rev {
				cell |= h19.Rev
			}
			crt.cells[crt.row][crt.col] = cell
			crt.col++
		default:
			crt.t.Fatalf("byte %#x", octet)
		}
	}
}

// show sends scr through term to tb and holds all three to each other.
func show(t *testing.T, term *h19.Term, crt *tube, scr *h19.Screen, what string) int {
	before := len(term.Out)
	term.Show(scr)
	crt.feed(term.Out[before:])
	if crt.cells != scr.Want {
		for line := range scr.Want {
			for spot := range scr.Want[line] {
				if crt.cells[line][spot] != scr.Want[line][spot] {
					t.Fatalf("%s: row %d column %d shows %#x, wanted %#x", what, line, spot, crt.cells[line][spot], scr.Want[line][spot])
				}
			}
		}
	}
	if term.Have != scr.Want {
		t.Fatalf("%s: the terminal as kept is not the screen", what)
	}
	if term.Row != crt.row || term.Col != min(crt.col, h19.Cols-1) || term.Rev != crt.rev {
		t.Fatalf("%s: cursor kept at %d,%d rev %v, the tube's is %d,%d rev %v", what, term.Row, term.Col, term.Rev, crt.row, crt.col, crt.rev)
	}
	return len(term.Out) - before
}

// TestTerm: screens of anything, one after another: what Term sends makes
// a terminal show each, and never costs more than sending the whole screen
// would.
func TestTerm(t *testing.T) {
	rng := rand.New(rand.NewPCG(19, 89))
	glyphs := []h19.Cell{h19.Blank, h19.Blank, h19.Blank, h19.Solid, h19.Check, h19.Dash, 'A', 'n' | h19.Rev, h19.Sand, h19.Caret, h19.Caret | h19.Rev}
	term, crt := h19.NewTerm(), newTube(t)
	for round := 0; round < 400; round++ {
		scr := h19.NewScreen()
		switch round % 4 {
		case 0: // noise
			for num := rng.IntN(600); num > 0; num-- {
				scr.Want[rng.IntN(h19.Rows)][rng.IntN(h19.Cols)] = glyphs[rng.IntN(len(glyphs))]
			}
		case 1: // runs
			for num := rng.IntN(40); num > 0; num-- {
				row, col, glyph := rng.IntN(h19.Rows), rng.IntN(h19.Cols), glyphs[rng.IntN(len(glyphs))]
				for wide := rng.IntN(30); wide > 0 && col < h19.Cols; wide, col = wide-1, col+1 {
					scr.Want[row][col] = glyph
				}
			}
		case 2: // the last screen with a few cells changed
			scr.Want = term.Have
			for num := rng.IntN(12); num > 0; num-- {
				scr.Want[rng.IntN(h19.Rows)][rng.IntN(h19.Cols)] = glyphs[rng.IntN(len(glyphs))]
			}
		case 3: // full
			for row := range scr.Want {
				for col := range scr.Want[row] {
					scr.Want[row][col] = glyphs[3+rng.IntN(len(glyphs)-3)]
				}
			}
		}
		if round%7 == 6 {
			before := len(term.Out)
			term.Clear()
			crt.feed(term.Out[before:])
		}
		cost := show(t, term, crt, scr, "random")
		if most := h19.Rows * (4 + 7*h19.Cols); cost > most { // (a caret is five bytes, a video switch two)
			t.Fatalf("round %d: %d bytes", round, cost)
		}
	}
	if term.Moved+term.Switched+term.Wiped >= len(term.Out) {
		t.Errorf("of %d bytes, %d moved, %d switched, %d wiped", len(term.Out), term.Moved, term.Switched, term.Wiped)
	}
}

func cameras(hole *course.Hole, caps project.Caps) []*project.Camera {
	mid := hole.Tee.Add(hole.Pin.Sub(hole.Tee).Mul(0.6))
	short := hole.Pin.Add(course.Dir(hole.Pin.Heading(hole.Tee)).Mul(40))
	return []*project.Camera{
		project.View(caps, hole.Tee, hole.Tee.Heading(hole.Pin)),
		project.View(caps, mid, mid.Heading(hole.Pin)+0.3),
		project.View(caps, short, short.Heading(hole.Pin)),
		project.View(caps, hole.Pin, 2.5),
		project.Putt(caps, hole.Pin.Add(course.Pt{X: 6, Y: -3}), hole.Pin),
		project.Putt(caps, hole.Pin.Add(course.Pt{X: -0.4, Y: 0.5}), hole.Pin),
		project.Map(caps, hole),
	}
}

// TestPictures: every view of the built-in courses, in every look, as the
// bytes the client is sent: its cells are the picture's 64 by 22, a pattern
// is an ink on a paper and nothing else, the characters are ones the
// terminal has, and what Term sends shows them, each view after the one
// before it. A view of the client's own look never costs more than a
// second and a half of a 9600 baud line.
func TestPictures(t *testing.T) {
	for idx := range h19.Looks {
		style := &h19.Looks[idx]
		caps := project.H19Caps(style)
		if err := caps.Check(); err != nil {
			t.Fatal(err)
		}
		if caps.Fg == 0 || caps.Fg2 == 0 || caps.Fg&caps.Fg2 != 0 || caps.HelloLen() != proto.HelloLenPal {
			t.Fatalf("%s: ink %#x, paper %#x, a HELLO of %d", style.Name, caps.Fg, caps.Fg2, caps.HelloLen())
		}
		views, most, patterns := 0, 0, 0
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
				term, crt := h19.NewTerm(), newTube(t)
				for _, cam := range cameras(hole, caps) {
					fit := project.Fit(project.Render(hole, cam, caps, hole.Tee.Heading(hole.Pin)), caps)
					scene, err := view.Decode(fit.Scene(), caps)
					if err != nil {
						t.Fatal(err)
					}
					if len(scene.Cells) != h19.PicCols*h19.PicRows || len(scene.Pats) > 2*14 {
						t.Fatalf("%s hole %d: %d cells, %d pattern bytes", name, num+1, len(scene.Cells), len(scene.Pats))
					}
					for _, cell := range scene.Cells {
						if cell.Card == 0 {
							continue
						}
						patterns++
						if caps.Fg&(1<<cell.Fg) == 0 || caps.Fg2&(1<<cell.Bg) == 0 {
							t.Fatalf("%s hole %d: a pattern of class %d on class %d", name, num+1, cell.Fg, cell.Bg)
						}
					}
					scr := h19.NewScreen()
					look.H19Picture(scr, style, scene)
					for row := range scr.Want {
						for col := range scr.Want[row] {
							if code := scr.Want[row][col] &^ h19.Rev; code < ' ' || code > '~' {
								t.Fatalf("%s hole %d: cell %d,%d is %#x", name, num+1, row, col, scr.Want[row][col])
							}
							if (row < h19.PicRow || row >= h19.PicRow+h19.PicRows || col < h19.PicCol || col >= h19.PicCol+h19.PicCols) && scr.Want[row][col] != h19.Blank {
								t.Fatalf("%s hole %d: the picture wrote cell %d,%d", name, num+1, row, col)
							}
						}
					}
					cost := show(t, term, crt, scr, name)
					most = max(most, cost)
					views++
				}
			}
		}
		t.Logf("%-8s %d views, %d patterns, at most %d bytes to the terminal (%.2f s at 9600 baud)", style.Name, views, patterns, most, h19.Seconds(most, 9600))
		if idx == 0 && most > 1440 {
			t.Errorf("%s: a view of %d bytes", style.Name, most)
		}
	}
}

// TestThings: the gauge stays in its three columns and the picture's rows,
// its ticks never share a cell, and the golfer, the pin and the ball stay
// in the picture wherever they are put.
func TestThings(t *testing.T) {
	for level := 0; level <= h19.GaugeTop; level++ {
		for _, mark := range []int{h19.NoMark, -h19.GaugeLine, -1, 0, level, h19.GaugeTop - 1} {
			scr := h19.NewScreen()
			scr.Gauge(level, mark)
			ticks := 0
			for row := range scr.Want {
				for col := range scr.Want[row] {
					in := row >= h19.PicRow && row < h19.PicRow+h19.PicRows && col >= h19.GaugeCol && col < h19.GaugeCol+3
					if !in && scr.Want[row][col] != h19.Blank {
						t.Fatalf("level %d: the gauge wrote cell %d,%d", level, row, col)
					}
					if in && col == h19.GaugeCol+2 && scr.Want[row][col] != h19.Blank {
						ticks++
					}
				}
			}
			if ticks != 11 {
				t.Fatalf("level %d: %d ticks", level, ticks)
			}
		}
	}
	if h19.GaugeCol < h19.PanelCol || h19.GaugeCol+3 > h19.PanelCol+h19.PanelCols {
		t.Error("the gauge is not in the panel")
	}
	if h19.GaugeFull*h19.GaugeUnit != 90 || h19.GaugeTop*h19.GaugeUnit != 99 || h19.GaugeLine*h19.GaugeUnit != 30 {
		t.Error("the gauge's steps are not the game's units")
	}
	for xpos := -4; xpos < h19.PicW+4; xpos += 3 {
		for ypos := -4; ypos < h19.PicH+4; ypos += 3 {
			scr := h19.NewScreen()
			scr.Pin(xpos, ypos, 9)
			scr.Ball(xpos, ypos, 1+xpos&1)
			scr.Aim(xpos*4, ypos)
			for pose := range h19.Golfer {
				scr.Man(pose, xpos, ypos)
			}
			for row := range scr.Want {
				for col := range scr.Want[row] {
					if (row < h19.PicRow || row >= h19.PicRow+h19.PicRows || col < h19.PicCol || col >= h19.PicCol+h19.PicCols) && scr.Want[row][col] != h19.Blank {
						t.Fatalf("things at %d,%d wrote cell %d,%d", xpos, ypos, row, col)
					}
				}
			}
		}
	}
}
