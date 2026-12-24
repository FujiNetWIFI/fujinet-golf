package h19

// Term is the terminal as the client keeps it: what every cell shows,
// where the cursor is and whether reverse video is on. Show sends what it
// takes to make it show a screen, by the client's rules (src/h89/h19.c and
// h19row.asm follow this file line for line): Out is those bytes, and its
// length is what the picture costs.
//
// The rules. Rows go top to bottom; in a row only the cells that differ
// are sent. The cursor gets to a cell the cheapest of these ways: it is
// there; up to three cells to the right, by sending the cells between
// again; up to three to the left, by backspaces; the row below (never from
// row 23, where a line feed would scroll), by a line feed, with a carriage
// return for column 0, or two cells either way as above; else by ESC Y.
// Reverse video is switched (ESC p, ESC q) only when a cell needs the
// other, and is left as it is between rows. From a cell that differs to
// the row's end, when the cells to go blank are three or more than the
// cells that are already right, ESC K wipes the lot and what was right is
// sent again.
type Term struct {
	Have     [Rows][Cols]Cell
	Row, Col int
	Rev      bool
	Out      []byte
	// of Out: the bytes that moved the cursor, switched the video, wiped
	Moved, Switched, Wiped int
}

const (
	esc  = 0x1B
	near = 3 // cells to the side the cursor goes without ESC Y
	wipe = 3 // cells to go blank, over those already right, that make ESC K worth it
)

// NewTerm is the terminal after the client's start-up: blank, the cursor
// home, normal video.
func NewTerm() *Term {
	term := &Term{}
	for row := range term.Have {
		for col := range term.Have[row] {
			term.Have[row][col] = Blank
		}
	}
	return term
}

func (term *Term) put(raw ...byte) { term.Out = append(term.Out, raw...) }

// Clear is ESC E: rows 0-23 blank and the cursor home. On the 25th line it
// would wipe only that line, so the cursor leaves it first (ESC H).
func (term *Term) Clear() {
	if term.Row == LastRow {
		term.put(esc, 'H')
	}
	term.put(esc, 'E')
	for row := 0; row < LastRow; row++ {
		for col := range term.Have[row] {
			term.Have[row][col] = Blank
		}
	}
	term.Row, term.Col = 0, 0
}

// Show sends what makes the terminal show s.
func (term *Term) Show(scr *Screen) {
	for row := 0; row < Rows; row++ {
		term.ShowRow(row, &scr.Want[row])
	}
}

// ShowRow is one row of Show.
func (term *Term) ShowRow(row int, want *[Cols]Cell) {
	// from the first cell that differs on: how many cells show something
	// and are to be blank (stale), and how many show what they are to (kept)
	first, stale, kept := -1, 0, 0
	for col := 0; col < Cols; col++ {
		have, goal := term.Have[row][col], want[col]
		if first < 0 && have != goal {
			first = col
		}
		if first >= 0 {
			switch {
			case have != Blank && goal == Blank:
				stale++
			case have == goal && goal != Blank:
				kept++
			}
		}
	}
	if first < 0 {
		return
	}
	for col := first; col < Cols; col++ {
		have, goal := term.Have[row][col], want[col]
		if have == goal {
			if goal != Blank {
				kept--
			}
			continue
		}
		term.move(row, col)
		if stale > kept+wipe-1 {
			// ESC K, and then what was right is sent again
			term.put(esc, 'K')
			term.Wiped += 2
			for spot := col; spot < Cols; spot++ {
				term.Have[row][spot] = Blank
			}
			stale, kept = 0, 0
			if goal == Blank {
				continue
			}
		}
		if have != Blank && goal == Blank {
			stale--
		}
		term.cell(goal)
	}
}

// cell sends one cell where the cursor is.
func (term *Term) cell(goal Cell) {
	if rev := goal&Rev != 0; rev != term.Rev {
		term.Rev = rev
		term.Switched += 2
		if rev {
			term.put(esc, 'p')
		} else {
			term.put(esc, 'q')
		}
	}
	if goal&0x7F == Caret {
		term.put(esc, 'G', '^', esc, 'F')
	} else {
		term.put(goal & 0x7F)
	}
	term.Have[term.Row][term.Col] = goal
	if term.Col < Cols-1 { // (at the last column the cursor stays)
		term.Col++
	}
}

// again sends the cells of row r from the cursor up to column c as they
// are, which takes the cursor there; it does nothing, and says so, when one
// of them is in the other video.
func (term *Term) again(row, col int) bool {
	for spot := term.Col; spot < col; spot++ {
		if (term.Have[row][spot]&Rev != 0) != term.Rev || term.Have[row][spot]&0x7F == Caret {
			return false
		}
	}
	for spot := term.Col; spot < col; spot++ {
		term.put(term.Have[row][spot] & 0x7F)
	}
	term.Col = col
	return true
}

// move takes the cursor to row r, column c.
func (term *Term) move(row, col int) {
	before := len(term.Out)
	defer func() { term.Moved += len(term.Out) - before }()
	side := func(most int) bool { // across the row the cursor is on
		gap := col - term.Col
		switch {
		case gap == 0:
			return true
		case gap > 0 && gap <= most:
			return term.again(term.Row, col)
		case gap < 0 && -gap <= most:
			for ; gap < 0; gap++ {
				term.put('\b')
			}
			term.Col = col
			return true
		}
		return false
	}
	if row == term.Row && side(near) {
		return
	}
	if row == term.Row+1 && term.Row < MsgRow {
		gap := col - term.Col
		switch {
		case gap >= -(near-1) && gap <= near-1:
			// (a cell between that is in the other video: ESC Y after all)
			if gap > 0 {
				for spot := term.Col; spot < col; spot++ {
					if (term.Have[row][spot]&Rev != 0) != term.Rev || term.Have[row][spot]&0x7F == Caret {
						goto direct
					}
				}
			}
			term.put('\n')
			term.Row = row
			side(near - 1)
			return
		case col == 0:
			term.put('\r', '\n')
			term.Row, term.Col = row, 0
			return
		}
	}
direct:
	term.put(esc, 'Y', byte(' '+row), byte(' '+col))
	term.Row, term.Col = row, col
}

// Seconds is how long n bytes take on a line of that speed: ten bits each.
func Seconds(count, baud int) float64 { return float64(count) * 10 / float64(baud) }
