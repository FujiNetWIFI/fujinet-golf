package project

import (
	"math"
	"sort"

	"fujigolf/internal/proto"
)

// The split family (proto.FamSplit): bands down the picture, and in each a
// column, on a four-pixel boundary, with one set of inks to its left and
// another to its right. The client has no sprites: what it draws on the
// picture (the ball, the aim mark, the golfer) takes its colours from the
// band it is in, so the fit gives those bands the inks; and the pin, which
// never moves, is put in the picture here.
//
// A client changes a band's inks by writing registers while the display
// goes by, and no write falls exactly between two rows. So an ink leaves a
// slot only when nothing on its side has shown it for Caps.Rest rows: a
// write made anywhere in those rows changes nothing that can be seen. The
// split moves under the same rule: the columns it crosses show, in those
// rows, only inks that both sides hold in the same slot.

// SplitShape is what the server knows of one split-family client's own
// drawing, by its platform id.
type SplitShape struct {
	// Golfer is the box the golfer is drawn in for a ball at rest on
	// (ballX, ballY) in a view: left, top, width, height.
	Golfer func(ballX, ballY int) (left, top, wide, tall int)
	// Aim is the box of the aim mark at pixel markX on row.
	Aim func(markX, row int) (left, top, wide, tall int)
	// Flag is the flag of a pin `tall` rows high: its rows and its width.
	Flag func(tall int) (rows, wide int)
	// Level is the shade of an ink on a row of a scene (its kind, its
	// horizon or -1, its height): the step of the client's ramp for it.
	Level func(ink uint8, row, horizon, kind, height int) uint8
	// MidFrom and MidTo: a view or a putt has a band that begins on one
	// of these rows (the client does a write of its own in the rows
	// before it); MidTo 0: none is asked for.
	MidFrom, MidTo int
}

// SplitShapes is the shapes by platform id (Caps.Plat).
var SplitShapes = map[int]*SplitShape{}

// SplitBand is one band of a split picture: from Row down, the column
// (in units of proto.SplitGrid pixels) left of which a pixel is a left
// slot's, the slot the margins show, and each side's inks, a slot each:
// the ink in the low four bits, its shade in the high.
type SplitBand struct {
	Row         int
	Split       int
	Margin      uint8
	Left, Right [4]uint8
}

// Writes and Rest are a split family's HELLO bytes 27 and 28; AllWrites
// its bytes 33-34: the most writes all a picture's bands may make after the
// first band's (what the client's table of them holds; 0: any number).
func (c Caps) Writes() int    { return c.Fg & 0xFF }
func (c Caps) Rest() int      { return c.Fg >> 8 }
func (c Caps) AllWrites() int { return c.Fg2 }

// bandWrites is the registers a band writes after the one before it: the
// right's slots, then the left's and the split.
func bandWrites(was, now SplitBand) (right, left int) {
	for slot := 0; slot < 4; slot++ {
		if now.Right[slot] != was.Right[slot] {
			right++
		}
		if now.Left[slot] != was.Left[slot] {
			left++
		}
	}
	if now.Split != was.Split || now.Margin != was.Margin {
		left++
	}
	return right, left
}

// how much an ink's pixels count: the classes' weights, and the pin's. A
// pole's pixel counts as the cup does, for thirty of a pine's: the pin is
// what the golfer plays at, and its white is the ball's and the aim mark's
// too. A flag's counts for six: where a side has no slot for its red it is
// drawn in the pole's white, and a bunker of any size does not go for it
// (at twelve, one in eight of the sand's pixels did).
var inkWeight = func() (v [proto.NInks]float64) {
	copy(v[:], weight[:])
	v[proto.InkWhite], v[proto.InkFlag] = 30, 6
	return v
}()

// how light an ink is, 0 to 100: what a thing drawn without its own ink is
// told from the ground by
var inkTone = [proto.NInks]int{
	proto.CSky: 70, proto.CRough: 45, proto.CFairway: 60, proto.CGreen: 75, proto.CSand: 85,
	proto.CWater: 40, proto.CLeaf: 35, proto.CDark: 20, proto.CTrunk: 30, proto.CCup: 0,
	proto.InkWhite: 100, proto.InkFlag: 50, proto.InkGolfer: 55,
}

// what the margins may show, the quietest first, by ink
var marginRank = func() (v [proto.NInks]int) {
	for ink := range v {
		v[ink] = 99
	}
	for rank, class := range border {
		v[class] = rank
	}
	return v
}()

const (
	wantHard  = 1000.0 // the weight of something the client draws for certain
	wantAim   = 0.02   // ...of the aim mark's white, a column of its row
	wantEdge  = 0.3    // ...of the margins' ink, a row
	wantSwing = 8.0    // ...of the golfer's ink on the right, a row, for when the gauge is up
	wantSpare = 0.001  // ...of an ink that only takes a slot nothing else wants
	// A client that takes the left's registers for a gauge of its own
	// shows the left's pixels in the right's inks while it is up: a pixel
	// changes colour then if its slot holds another ink on the right. What
	// so changes counts against a choice of slot as this much of the same
	// weight lost outright (it is seen for a few seconds a shot, by a
	// golfer who is looking at the gauge).
	shiftCost = 0.3
	shiftRows = 16 // ...over this many rows to come
	// ...and this many times as much where the right's ink is a thing's
	// (white, the flag's, the golfer's): the ground turning white is seen
	// at once. 1: no more than any other. (Measured over the 189 views,
	// 2026-12-25: at 4 a tenth as many such pixels, 133 for 1318, for
	// 0.553% of the picture changed in place of 0.518%, and one view's
	// margins the worse for it.)
	shiftLoud = 1.0
	// what it costs to hold an ink of what the client draws in one slot on
	// the left and another on the right (it draws those again then)
	apartDrawn = 10.0
	sideLeft   = 0
	sideRight  = 1
)

// splitFit is a split fit under way.
type splitFit struct {
	f                    *Fitted
	wide, high, cols     int
	inks, gap, rest, max int
	horizon, kind        int
	shape                *SplitShape
	under                []uint8                  // the classes under the pin
	count                [][][proto.NInks]int     // [row][col]: pixels of each ink
	claim                [][][proto.NInks]float64 // [row][col]: what the client draws
	hard                 [][][proto.NInks]bool    // ...and must have
	bands                []SplitBand
	limit                int // the most bands, the end's among them

	// the rows as they are shown, once their band is made
	state  []splitState                 // the registers a row is shown with
	used   [2][]uint8                   // [side][row]: the slots it shows, a bit each
	drawnW [2][][4][proto.NInks]float64 // [side][row][slot][ink]: the weight of that ink's pixels drawn in the slot
	out    [2][][4]uint8                // [side][row][slot]: not 0: nothing may be drawn in it (a band writes it then)
	slotAt []uint8                      // a pixel's slot
	inkAt  []uint8                      // ...and the ink it is drawn as
}

// marginSlots: the margins show slot 0 or slot 1.
const marginSlots = 2

// nobody, in out: no pixel may be drawn in the slot.
const nobody = 1

func (f *Fitted) fitSplit() {
	cp := f.Caps
	sf := &splitFit{f: f, wide: f.W, high: f.H, cols: f.W / proto.SplitGrid,
		inks: cp.Inks(), gap: cp.Gap(), rest: max(1, cp.Rest()), max: max(2, cp.Writes()),
		horizon: f.Cam.Horizon, kind: f.Cam.Kind, shape: SplitShapes[cp.Plat]}
	if sf.shape == nil {
		sf.shape = &SplitShape{}
	}
	sf.pin()
	sf.wants()
	want := sf.splits()
	// with every band that would help; if those are too many, with fewer
	// made for a shade or a margin's sake; and at the last with no more
	// than there may be, the last one holding to the bottom
	sf.limit = 1 << 20
	fits := func() bool {
		if len(sf.bands)+2 > cp.Bands() { // (the end, and a band finish may make before it)
			return false
		}
		all := 4 // (theirs)
		for num := 1; num < len(sf.bands); num++ {
			right, left := bandWrites(sf.bands[num-1], sf.bands[num])
			all += right + left
		}
		return cp.AllWrites() == 0 || all <= cp.AllWrites()
	}
	for soft := 0; soft <= 3; soft++ {
		sf.run(want, soft)
		if fits() {
			break
		}
	}
	// (still too many: fewer bands, until what they write fits too)
	for most := cp.Bands() - 1; !fits() && most > 3; most-- {
		sf.limit = most
		sf.run(want, 3)
	}
	sf.finish()
}

// level is an ink's shade on a row.
func (sf *splitFit) level(ink uint8, row int) uint8 {
	if sf.shape.Level == nil || ink >= proto.InkNone {
		return 0
	}
	return sf.shape.Level(ink, row, sf.horizon, sf.kind, sf.high) & 15
}

// pin puts the pin in the picture: a pole of white from its foot up, and
// at its top the flag, to the right.
func (sf *splitFit) pin() {
	f := sf.f
	sf.under = append([]uint8(nil), f.Pix...)
	if f.PinH <= 0 {
		return
	}
	rows, wide := max(2, f.PinH/3), max(2, f.PinH/3)
	if sf.shape.Flag != nil {
		rows, wide = sf.shape.Flag(f.PinH)
	}
	top := f.PinY - f.PinH + 1
	dot := func(col, row int, ink uint8) {
		if col >= 0 && col < sf.wide && row >= 0 && row < sf.high {
			f.Pix[row*sf.wide+col] = ink
		}
	}
	for row := 0; row < rows; row++ {
		for col := 1; col <= wide; col++ {
			dot(f.PinX+col, top+row, proto.InkFlag)
		}
	}
	for row := top; row <= f.PinY; row++ {
		dot(f.PinX, row, proto.InkWhite)
	}
}

// wants counts the picture's inks a column of four pixels, and adds what
// the client will draw: the ball at rest and the golfer beside it, for
// certain; the aim mark along its row.
func (sf *splitFit) wants() {
	f := sf.f
	sf.count = make([][][proto.NInks]int, sf.high)
	sf.claim = make([][][proto.NInks]float64, sf.high)
	sf.hard = make([][][proto.NInks]bool, sf.high)
	for row := 0; row < sf.high; row++ {
		sf.count[row] = make([][proto.NInks]int, sf.cols)
		sf.claim[row] = make([][proto.NInks]float64, sf.cols)
		sf.hard[row] = make([][proto.NInks]bool, sf.cols)
		for col := 0; col < sf.wide; col++ {
			sf.count[row][col/proto.SplitGrid][f.Pix[row*sf.wide+col]]++
		}
	}
	box := func(left, top, wide, tall int, ink uint8, heft float64, hard bool) {
		for row := max(top, 0); row < min(top+tall, sf.high); row++ {
			for col := max(left, 0) / proto.SplitGrid; col <= (min(left+wide, sf.wide)-1)/proto.SplitGrid && col < sf.cols; col++ {
				sf.claim[row][col][ink] += heft
				if hard {
					sf.hard[row][col][ink] = true
				}
			}
		}
	}
	if f.BallX >= 0 && f.BallX < sf.wide && f.BallY >= 0 && f.BallY < sf.high {
		box(f.BallX, f.BallY, 2, 1, proto.InkWhite, wantHard, true)
		if sf.kind == proto.SkView && sf.shape.Golfer != nil {
			left, top, wide, tall := sf.shape.Golfer(f.BallX, f.BallY)
			box(left, top, wide, tall, proto.InkGolfer, wantHard, true)
			// ...and the right side has his ink in his rows too, where
			// that costs it little, wherever the split is: a client that
			// takes the left's inks for a gauge of its own while he
			// swings draws him in the right's
			box(sf.wide-1, top, 1, tall, proto.InkGolfer, wantSwing, false)
		}
	}
	if sf.kind != proto.SkMap {
		left, top, wide, tall := 0, f.AimRow, 1, 1
		if sf.shape.Aim != nil {
			left, top, wide, tall = sf.shape.Aim(0, f.AimRow)
		}
		low, high := f.AimLo/proto.AimQuarter+left, f.AimHi/proto.AimQuarter+left+wide
		box(low, top, high-low, tall, proto.InkWhite, wantAim, false)
	}
	// white wherever a slot is spare: the ball flies anywhere; and each
	// side's margin shows something the picture has
	for row := 0; row < sf.high; row++ {
		for col := 0; col < sf.cols; col++ {
			sf.claim[row][col][proto.InkWhite] += wantSpare
		}
	}
}

// sum is a side's want of each ink over rows [from, to) with the split at
// `split`: what its pixels weigh, and what the client draws there.
func (sf *splitFit) sum(side, split, from, to int) (heft [proto.NInks]float64, seen [proto.NInks]bool) {
	low, high := 0, split
	if side == sideRight {
		low, high = split, sf.cols
	}
	for row := from; row < min(to, sf.high); row++ {
		for col := low; col < high; col++ {
			for ink, num := range sf.count[row][col] {
				if num > 0 {
					heft[ink] += float64(num) * inkWeight[ink]
					seen[ink] = true
				}
			}
			for ink, more := range sf.claim[row][col] {
				heft[ink] += more
				if sf.hard[row][col][ink] {
					seen[ink] = true
				}
			}
		}
	}
	return heft, seen
}

// splits chooses each row's split by itself: the column that loses the
// least when each side keeps its heaviest inks, moving as seldom as that
// allows, and no further right than it need be (what is right of the split
// is what a client shows when it has taken the left's inks for something
// of its own).
func (sf *splitFit) splits() []int {
	// what a move of the split costs; what each column it is to the right
	// does; what the weight of the pixels only the left has an ink for does
	const move, lean, only = 6.0, 0.002, 0.02
	loss := make([][]float64, sf.high)
	for row := range loss {
		loss[row] = make([]float64, sf.cols+1)
		keep := sf.inks
		if row < sf.gap {
			keep-- // the first band's slot 0 is not the picture's
		}
		// a side's loss as the split moves right: prefix sums a column
		var left [proto.NInks]float64
		var right [proto.NInks]float64
		for col := 0; col < sf.cols; col++ {
			for ink, num := range sf.count[row][col] {
				right[ink] += float64(num) * inkWeight[ink]
			}
			for ink, more := range sf.claim[row][col] {
				if more >= wantAim {
					right[ink] += more
				}
			}
		}
		drop := func(heft *[proto.NInks]float64) float64 {
			vals := append([]float64(nil), heft[:]...)
			sort.Float64s(vals)
			total := 0.0
			for _, val := range vals[:len(vals)-keep] {
				total += val
			}
			return total
		}
		// the heaviest inks of a side, a bit each
		top := func(heft *[proto.NInks]float64) int {
			var order []int
			for ink, val := range heft {
				if val > 1e-9 {
					order = append(order, ink)
				}
			}
			sort.SliceStable(order, func(one, two int) bool { return heft[order[one]] > heft[order[two]] })
			mask := 0
			for _, ink := range order[:min(keep, len(order))] {
				mask |= 1 << ink
			}
			return mask
		}
		for split := 0; split <= sf.cols; split++ {
			// what the left shows that the right has no ink for: what
			// changes colour while a client has the left's inks for its
			// gauge
			alone := 0.0
			for ink, mask := 0, top(&left)&^top(&right); ink < proto.NInks; ink++ {
				if mask&(1<<ink) != 0 {
					alone += left[ink]
				}
			}
			loss[row][split] = drop(&left) + drop(&right) + lean*float64(split) + only*alone
			if split < sf.cols {
				for ink, num := range sf.count[row][split] {
					left[ink] += float64(num) * inkWeight[ink]
					right[ink] -= float64(num) * inkWeight[ink]
				}
				for ink, more := range sf.claim[row][split] {
					if more >= wantAim {
						left[ink] += more
						right[ink] -= more
					}
				}
			}
		}
	}
	// the cheapest path down the rows
	best := make([][]float64, sf.high)
	from := make([][]int, sf.high)
	for row := 0; row < sf.high; row++ {
		best[row] = make([]float64, sf.cols+1)
		from[row] = make([]int, sf.cols+1)
		least, at := math.MaxFloat64, 0
		if row > 0 {
			for split, val := range best[row-1] {
				if val < least {
					least, at = val, split
				}
			}
		}
		for split := 0; split <= sf.cols; split++ {
			best[row][split], from[row][split] = loss[row][split], split
			if row > 0 {
				stay := best[row-1][split]
				if least+move < stay {
					best[row][split] += least + move
					from[row][split] = at
				} else {
					best[row][split] += stay
				}
			}
		}
	}
	out := make([]int, sf.high)
	least, at := math.MaxFloat64, 0
	for split, val := range best[sf.high-1] {
		if val < least {
			least, at = val, split
		}
	}
	for row := sf.high - 1; row >= 0; row-- {
		out[row] = at
		at = from[row][at]
	}
	return out
}

// state is the registers as a band leaves them.
type splitState struct {
	split  int
	margin uint8
	ink    [2][4]uint8 // [side][slot]: the ink, its shade in the high bits
	// gone: slots whose ink has moved to another (a bit each, a side). A
	// colour is not changed in a slot that is on the screen, so an ink
	// whose shade steps takes a second slot for the new one and is drawn
	// in that from the band down; the first holds the old shade still,
	// with nothing drawn in it, until something takes it.
	gone [2]uint8
}

// slot is the slot an ink is drawn in on a side (-1: none).
func (st *splitState) slot(side int, ink uint8) int {
	for slot, held := range st.ink[side] {
		if held&proto.InkMask == ink && st.gone[side]&(1<<slot) == 0 {
			return slot
		}
	}
	return -1
}

// inks is a side's slots as they are drawn in: those gone hold nothing.
func (st *splitState) inks(side int) (out [4]uint8) {
	for slot := range out {
		out[slot] = st.live(side, slot)
	}
	return out
}

// live is the ink a slot is drawn in (InkNone: nothing).
func (st *splitState) live(side, slot int) uint8 {
	if st.gone[side]&(1<<slot) != 0 {
		return proto.InkNone
	}
	return st.ink[side][slot] & proto.InkMask
}

// run makes the bands. soft says what is given up to make fewer: 1, a
// band is no longer made for a shade alone unless it is two steps out; 2,
// nor for white or the margins; 3, nor for a shade at all.
func (sf *splitFit) run(want []int, soft int) {
	sf.bands = sf.bands[:0]
	sf.state = make([]splitState, sf.high)
	sf.slotAt = make([]uint8, sf.wide*sf.high)
	sf.inkAt = make([]uint8, sf.wide*sf.high)
	for side := 0; side < 2; side++ {
		sf.used[side] = make([]uint8, sf.high)
		sf.drawnW[side] = make([][4][proto.NInks]float64, sf.high)
		sf.out[side] = make([][4]uint8, sf.high)
	}
	st := splitState{split: want[0]}
	for side := range st.ink {
		for slot := range st.ink[side] {
			st.ink[side][slot] = proto.InkNone
		}
	}
	lastRow := sf.high - sf.gap                          // the last row a band may begin on (the end's writes come after it)
	mid := sf.kind == proto.SkMap || sf.shape.MidTo == 0 // the band the client asks for is made (or is not wanted)
	for row := 0; row < sf.high; {
		st = sf.open(st, row, want[row])
		mid = mid || (row >= sf.shape.MidFrom && row <= sf.shape.MidTo)
		next := row + sf.gap
		sf.show(st, row, min(next, sf.high))
		for ; next < sf.high; next++ {
			if next <= lastRow && sf.due(st, next, want[next], soft) {
				break
			}
			if !mid && next >= sf.shape.MidTo-sf.gap && next >= sf.shape.MidFrom {
				break // (none has begun in the client's rows: this one, with nothing to write if need be)
			}
			sf.show(st, next, next+1)
		}
		row = next
	}
}

// show draws rows [from, to) with the registers as st, and keeps what
// each shows: the slots its pixels are drawn in (an ink a side does not
// hold is drawn in another's), and those of what the client draws there
// for certain.
func (sf *splitFit) show(st splitState, from, to int) {
	for row := from; row < to; row++ {
		sf.state[row] = st
		sf.reshow(row)
	}
}

// reshow draws a row again with the registers it has.
func (sf *splitFit) reshow(row int) {
	st := sf.state[row]
	count := sf.classes(row)
	for side := 0; side < 2; side++ {
		sf.used[side][row] = 0
		sf.drawnW[side][row] = [4][proto.NInks]float64{}
		low, high := 0, st.split
		if side == sideRight {
			low, high = st.split, sf.cols
		}
		for col := low * proto.SplitGrid; col < high*proto.SplitGrid; col++ {
			at := row*sf.wide + col
			ink, slot := sf.drawn(row, col, st.inks(side), sf.out[side][row], &count)
			sf.inkAt[at], sf.slotAt[at] = ink, slot
			sf.used[side][row] |= 1 << slot
			sf.drawnW[side][row][slot][sf.f.Pix[at]] += inkWeight[sf.f.Pix[at]]
		}
		for col := low; col < high; col++ {
			for ink, hard := range sf.hard[row][col] {
				if slot := st.slot(side, uint8(ink)); hard && slot >= 0 {
					sf.used[side][row] |= 1 << slot
					sf.drawnW[side][row][slot][ink] += wantHard
				}
			}
		}
	}
}

// classes counts a row's classes (under the pin, where it is).
func (sf *splitFit) classes(row int) (count [proto.NClasses]int) {
	for col := 0; col < sf.wide; col++ {
		count[sf.under[row*sf.wide+col]]++
	}
	return count
}

// drawn is the ink the picture's pixel is drawn as, and the slot, by a
// side whose slots hold inks (those in out left aside: a band's writes to
// them may come while the row goes by): its own ink; else, for the pin's,
// the ground's under
// it; else the nearest class there is; and failing all, anything held. A
// side with nothing to draw in gives its last slot and the ground's class.
func (sf *splitFit) drawn(row, col int, inks, out [4]uint8, count *[proto.NClasses]int) (uint8, uint8) {
	own := sf.f.Pix[row*sf.wide+col]
	kept := 0
	var slotOf [proto.NInks]uint8
	for slot := 0; slot < 4; slot++ {
		ink := inks[slot] & proto.InkMask
		if ink >= proto.InkNone || out[slot] != 0 {
			continue
		}
		kept |= 1 << ink
		slotOf[ink] = uint8(slot)
	}
	if kept&(1<<own) != 0 {
		return own, slotOf[own]
	}
	if own >= proto.NClasses && kept != 0 {
		// the pin without its ink: the flag in white if that is there,
		// else in what is least like the ground behind it
		if own == proto.InkFlag && kept&(1<<proto.InkWhite) != 0 {
			return proto.InkWhite, slotOf[proto.InkWhite]
		}
		back := inkTone[sf.under[row*sf.wide+col]]
		best, most := uint8(0), -1
		for other := uint8(0); other < proto.InkNone; other++ {
			if diff := inkTone[other] - back; kept&(1<<other) != 0 && max(diff, -diff) > most {
				best, most = other, max(diff, -diff)
			}
		}
		return best, slotOf[best]
	}
	ink := stand(sf.under[row*sf.wide+col], kept&(1<<proto.NClasses-1), count)
	if kept&(1<<ink) != 0 {
		return ink, slotOf[ink]
	}
	for other := uint8(0); other < proto.InkNone; other++ {
		if kept&(1<<other) != 0 {
			return other, slotOf[other]
		}
	}
	return sf.under[row*sf.wide+col], 3
}

// rested says whether a side's slot has shown nothing for the rows a write
// to it needs.
func (sf *splitFit) rested(side, slot, row int) bool {
	for back := max(0, row-sf.rest); back < row; back++ {
		if sf.used[side][back]&(1<<slot) != 0 {
			return false
		}
	}
	return true
}

// blocked is what a side's slot shows in the rows a write to it needs
// that is not ink's own pixels: what is given up if the slot is written
// all the same.
func (sf *splitFit) blocked(side, slot, row int, ink uint8) float64 {
	total := 0.0
	for back := max(0, row-sf.rest); back < row; back++ {
		for other, heft := range sf.drawnW[side][back][slot] {
			if uint8(other) != ink {
				total += heft
			}
		}
	}
	return total
}

// unlike is how badly an ink is stood in for by another: nothing for the
// first of the classes it may be drawn as, a little more for each after,
// and most for one it never would be.
func unlike(ink, other uint8) float64 {
	if ink < proto.NClasses {
		for rank, class := range near[ink] {
			if class == other {
				return 0.3 + 0.15*float64(rank)
			}
		}
	}
	return 1
}

// nextUse is the first row at or after `row` where a side shows an ink
// with the split at `split` (the picture's height: never).
func (sf *splitFit) nextUse(side, split int, ink uint8, row int) int {
	low, high := 0, split
	if side == sideRight {
		low, high = split, sf.cols
	}
	for ; row < sf.high; row++ {
		for col := low; col < high; col++ {
			if sf.count[row][col][ink] > 0 || sf.hard[row][col][ink] {
				return row
			}
		}
	}
	return sf.high
}

// quiet is the ink the margins should show over rows [from, to): the
// quietest the picture has there.
func (sf *splitFit) quiet(from, to int) uint8 {
	best, rank := uint8(proto.InkNone), 99
	for row := from; row < min(to, sf.high); row++ {
		for col := 0; col < sf.cols; col++ {
			for ink, num := range sf.count[row][col] {
				if num > 0 && marginRank[ink] < rank {
					best, rank = uint8(ink), marginRank[ink]
				}
			}
		}
	}
	return best
}

// plan is what a band at a row would write.
type splitPlan struct {
	st     splitState
	writes int
	forced bool // a slot is written that the rows before still show
}

// put writes an ink to a side's slot: a write, unless the register holds
// just that already (a slot gone, taken up again as it was).
func (plan *splitPlan) put(side, slot int, ink uint8) {
	if plan.st.ink[side][slot] != ink {
		plan.st.ink[side][slot] = ink
		plan.writes++
	}
	plan.st.gone[side] &^= 1 << slot
}

// load brings into st the inks a band at row needs, as far as the slots
// that may be written and the writes allow, with the split at `split`
// (the caller has checked it may go there). A slot is free to take a new
// ink when nothing has shown it for the rows of rest. When none is, the
// one that shows least in those rows is taken all the same, if what it
// shows there weighs less than what the new ink brings: those pixels are
// then drawn in another slot's ink (open sees to it), and it is they that
// are lost, not the new ink's rows.
func (sf *splitFit) load(st splitState, row, split int, budget int, asking bool) splitPlan {
	plan := splitPlan{st: st}
	if split != st.split {
		plan.st.split = split
		plan.writes++
	}
	end := row + sf.gap
	if len(sf.bands) >= sf.limit-2 {
		end = sf.high // the last band: it holds to the bottom
	}
	quiet := sf.quiet(row, end)
	// what each side wants: its heaviest inks over the band's first rows
	var heft, later [2][proto.NInks]float64
	var here [2][proto.NInks]bool
	var wants [2]int // a bit an ink
	var total [proto.NInks]float64
	for side := 0; side < 2; side++ {
		heft[side], _ = sf.sum(side, split, row, end)
		_, here[side] = sf.sum(side, split, row, row+1)
		later[side], _ = sf.sum(side, split, row+1, end)
		if quiet < proto.InkNone {
			heft[side][quiet] += wantEdge * float64(end-row) // the margin's
		}
		keep := sf.inks
		if row == 0 {
			keep--
		}
		var need []uint8
		for ink := range heft[side] {
			if heft[side][ink] > 0 && ink != proto.InkNone {
				need = append(need, uint8(ink))
			}
		}
		sort.SliceStable(need, func(one, two int) bool { return heft[side][need[one]] > heft[side][need[two]] })
		if len(need) > keep {
			need = need[:keep]
		}
		for _, ink := range need {
			if plan.st.slot(side, ink) < 0 {
				wants[side] |= 1 << ink
				total[ink] += heft[side][ink]
			}
		}
	}
	var order []uint8
	for ink := range total {
		if total[ink] > 0 {
			order = append(order, uint8(ink))
		}
	}
	sort.SliceStable(order, func(one, two int) bool { return total[order[one]] > total[order[two]] })
	// A slot costs what it shows in the rows of rest that is not the new
	// ink's own (those pixels are drawn in another's ink if it is taken),
	// and what its ink would have shown from here on. An ink has the same
	// slot on both sides: where the split moves, and where a client shows
	// the left's pixels in the right's inks, nothing changes colour.
	var taken [2]int // slots written in this band: not to be written twice
	cost := func(side, slot int, ink uint8) (float64, int) {
		old := plan.st.live(side, slot)
		if (row == 0 && slot == 0) || taken[side]&(1<<slot) != 0 {
			return math.MaxFloat64, 0
		}
		if old >= proto.InkNone {
			return 0, sf.high + 1 // (an empty slot: the first to go)
		}
		return sf.blocked(side, slot, row, ink) + heft[side][old], sf.nextUse(side, split, old, row)
	}
	// shifts is the weight of the left's pixels in a slot that change
	// colour while the right's inks are shown for the left's: those of the
	// class the left holds there, where the right holds another (less
	// where it is one the class is drawn as anyway).
	var ahead [proto.NInks]float64
	if sf.kind != proto.SkMap {
		ahead, _ = sf.sum(sideLeft, split, row, row+shiftRows)
	}
	shifts := func(left, right uint8) float64 {
		if left >= proto.NClasses || left == right {
			return 0
		}
		if right >= proto.NClasses && right != proto.InkNone {
			// (white, the flag's or the golfer's colour where the ground
			// was: seen at once)
			return ahead[left] * shiftLoud
		}
		return ahead[left] * unlike(left, right)
	}
	// open says whether a side's slot can take an ink it does not need,
	// only to hold the same as the other side's: nothing shows it, and
	// what it holds is not wanted.
	open := func(side, slot int) bool {
		old := plan.st.live(side, slot)
		// (less than a pixel's worth: white kept for the ball in flight)
		return !(row == 0 && slot == 0) && taken[side]&(1<<slot) == 0 && sf.rested(side, slot, row) &&
			(old >= proto.InkNone || heft[side][old] < 0.5)
	}
	take := func(sides []int, ink uint8) bool {
		gain, seen, wait := 0.0, false, 0.0
		for _, side := range sides {
			gain += heft[side][ink]
			seen = seen || here[side][ink]
			wait += later[side][ink]
		}
		spare := gain < wantAim/2 // (white for the ball in flight: only into slots that are free a while)
		// The slot: the one that costs least; of those, one the other
		// side can hold the ink in too (the two sides' registers are
		// kept alike wherever a side has no need of its own: what is
		// alike shows the same on either side of the split, wherever it
		// goes, and when a client takes the left's for its gauge); of
		// those, for an ink only the left has, the one where the right
		// has what it would be drawn as, were it not held; and of those,
		// the one whose own ink is wanted latest.
		pick, least, far := -1, math.MaxFloat64, -1
		for slot := 0; slot < 4; slot++ {
			sum, use := 0.0, 1<<20
			for _, side := range sides {
				one, next := cost(side, slot, ink)
				// (white kept for the ball in flight: not in slot 0, whose
				// ink the margins show while a client's gauge is up)
				if one == math.MaxFloat64 || (spare && (slot == 0 || one > 0 || next < min(row+8, sf.high))) {
					sum = math.MaxFloat64
					break
				}
				// (what the client draws, the other side holding it in
				// another slot: the split cannot cross it)
				if other := plan.st.slot(1-side, ink); other >= 0 && other != slot && ink >= proto.NClasses {
					one += apartDrawn
				}
				sum += one
				use = min(use, next)
			}
			if sum == math.MaxFloat64 {
				continue
			}
			// the slot's inks as they would be, the other side taking the
			// ink too where it has the slot to spare
			after := [2]uint8{plan.st.live(sideLeft, slot), plan.st.live(sideRight, slot)}
			before := after
			for _, side := range sides {
				after[side] = ink
			}
			if len(sides) == 1 && plan.st.slot(1-sides[0], ink) < 0 && open(1-sides[0], slot) && !spare {
				after[1-sides[0]] = ink
			}
			sum += shiftCost * (shifts(after[sideLeft], after[sideRight]) - shifts(before[sideLeft], before[sideRight]))
			// (a class the left has in another slot than the right would
			// have it in: its pixels on the left)
			if other := plan.st.slot(sideLeft, ink); len(sides) == 1 && sides[0] == sideRight && other >= 0 && other != slot {
				sum += shiftCost * shifts(ink, plan.st.live(sideRight, other))
			}
			// The margins show slot 0 or slot 1: the inks they should
			// show go there (the sky, the rough, whatever is quietest
			// now), and the others elsewhere, for less than a pixel's
			// weight either way.
			if edge := ink == quiet || ink == proto.CSky || ink == proto.CRough; edge != (slot < marginSlots) {
				if spare {
					continue
				}
				sum += 0.4
			}
			if sum < least || (sum == least && use > far) {
				pick, least, far = slot, sum, use
			}
		}
		if pick < 0 || least >= gain || plan.writes+len(sides) > budget {
			return false
		}
		// A slot that costs something is not taken for an ink the band's
		// first row does not show yet: a band on the row that does may
		// get it for less. (When this band is being made anyway, it is
		// taken if waiting for the next would lose more.)
		if least > 0 && !seen && (asking || least >= wait) {
			return false
		}
		for _, side := range sides {
			if !sf.rested(side, pick, row) {
				plan.forced = true
			}
			plan.put(side, pick, ink|sf.level(ink, row)<<4)
			taken[side] |= 1 << pick
		}
		// ...and the other side holds it too, if it has that slot to spare
		if other := 1 - sides[0]; len(sides) == 1 && plan.st.slot(other, ink) < 0 && open(other, pick) && plan.writes < budget && !spare {
			plan.put(other, pick, ink|sf.level(ink, row)<<4)
			taken[other] |= 1 << pick
		}
		return true
	}
	for _, ink := range order {
		var sides []int
		for side := sideRight; side >= sideLeft; side-- {
			if wants[side]&(1<<ink) != 0 {
				sides = append(sides, side)
			}
		}
		// both sides into one slot if that can be had; else the side that
		// wants it more, then the other if the same slot is still open
		if len(sides) == 2 && !take(sides, ink) {
			if heft[sides[0]][ink] < heft[sides[1]][ink] {
				sides[0], sides[1] = sides[1], sides[0]
			}
			take(sides[:1], ink)
			take(sides[1:], ink)
		} else if len(sides) == 1 {
			take(sides, ink)
		}
	}
	// The shades of what stays, and the margins' ink into a slot they can
	// show. A slot that the rows of rest do not show is written where it
	// is. One they do show is not (its colour would change wherever in
	// those rows the write came): the ink takes another slot for its new
	// shade, if one is to be had for nothing, and is drawn in that from
	// the band down; the first is then gone. Of the slots to be had, one
	// the other side holds the same ink in is the first choice, then one
	// it holds nothing in, then one it can take the ink in too. Where
	// there is none the old shade stays until a later band has one.
	for slot := 0; slot < 4; slot++ {
		for side := sideRight; side >= sideLeft; side-- {
			ink := plan.st.live(side, slot)
			if ink >= proto.InkNone || taken[side]&(1<<slot) != 0 || plan.writes >= budget {
				continue
			}
			_, seen := sf.sum(side, split, row, end)
			if !(seen[ink] || ink == quiet) {
				continue
			}
			lvl := sf.level(ink, row)
			shade := lvl != plan.st.ink[side][slot]>>4
			edge := ink == quiet && slot >= marginSlots
			if !shade && !edge {
				continue
			}
			if shade && !edge && sf.rested(side, slot, row) {
				plan.put(side, slot, ink|lvl<<4)
				taken[side] |= 1 << slot
				continue
			}
			other := 1 - side
			pick, best := -1, 99
			for to := 0; to < 4; to++ {
				if to == slot || !open(side, to) {
					continue
				}
				rank := 0
				switch across := plan.st.live(other, to); {
				case across == ink:
				case across >= proto.InkNone:
					rank = 1
				case open(other, to) && plan.writes+2 <= budget:
					rank = 2
				default:
					continue
				}
				if (ink == quiet) != (to < marginSlots) {
					if edge && !shade {
						continue // (only a slot the margins can show is worth the move)
					}
					rank += 4
				}
				if rank < best {
					pick, best = to, rank
				}
			}
			if pick < 0 {
				continue
			}
			if best&3 == 2 { // (the other side has the slot to spare: it holds the ink too)
				if had := plan.st.slot(other, ink); had >= 0 {
					if !sf.rested(other, had, row) || plan.writes+2 > budget {
						best = 0
					} else {
						plan.st.gone[other] |= 1 << had
					}
				}
				if best&3 == 2 {
					plan.put(other, pick, ink|lvl<<4)
					taken[other] |= 1 << pick
				}
			}
			plan.put(side, pick, ink|lvl<<4)
			taken[side] |= 1<<pick | 1<<slot
			plan.st.gone[side] |= 1 << slot
		}
	}
	// the margins: the slot whose inks, left and right, are the quiet one
	// (a side with no columns takes it into that slot: nothing shows it)
	if quiet < proto.InkNone {
		bad := func(side, slot int) int {
			ink := plan.st.live(side, slot)
			switch {
			case ink == quiet:
				return 0
			case ink < proto.NClasses:
				return 1 + marginRank[ink]
			case ink == proto.InkNone:
				return 50
			}
			return 100
		}
		empty := [2]bool{split == 0, split >= sf.cols}
		// (slot 0 or slot 1, no other: a client's gauge keeps the left's
		// two black while it is up, and the margins go on as they were)
		pick, least := int(plan.st.margin), 1<<20
		for slot := 0; slot < marginSlots; slot++ {
			// (the first band's slot 0 holds nothing: black beside the
			// picture's first rows, where slot 1 has a thing's ink, the
			// white of a green's pin)
			sum := 0
			for side := 0; side < 2; side++ {
				if !empty[side] {
					sum += bad(side, slot)
				}
			}
			if slot == int(plan.st.margin) {
				sum-- // (as it was, if nothing is better)
			}
			if sum < least {
				pick, least = slot, sum
			}
		}
		changed := plan.st.split != st.split
		for side := 0; side < 2; side++ {
			if empty[side] && plan.st.live(side, pick) != quiet && plan.writes+1 < budget && sf.rested(side, pick, row) {
				if held := plan.st.slot(side, quiet); held >= 0 {
					plan.st.gone[side] |= 1 << held // (one slot a side for an ink)
				}
				plan.put(side, pick, quiet|sf.level(quiet, row)<<4)
			}
		}
		if uint8(pick) != plan.st.margin && (changed || plan.writes < budget) {
			if !changed {
				plan.writes++
			}
			plan.st.margin = uint8(pick)
		}
	}
	return plan
}

// crossable says whether the split may go from `old` to `split` at a band
// on `row` that leaves the registers as `after`: in the rows a write may
// land in, the columns it crosses are drawn only in slots both sides will
// hold the same ink in.
func (sf *splitFit) crossable(after splitState, old, split, row int) bool {
	if row == 0 || old == split {
		return true
	}
	low, high := min(old, split), max(old, split)
	for back := max(0, row-sf.rest); back < row; back++ {
		for col := low * proto.SplitGrid; col < high*proto.SplitGrid; col++ {
			slot := int(sf.slotAt[back*sf.wide+col])
			if after.ink[sideLeft][slot] != after.ink[sideRight][slot] {
				return false // (not the same colour on both sides)
			}
		}
	}
	return true
}

// choose is the plan for a band at row: with the split where the rows
// want it if it may go there, else where it is.
func (sf *splitFit) choose(st splitState, row, want, budget int, asking bool) splitPlan {
	if want != st.split {
		// (not along with a slot taken while it shows: the pixels that
		// moves are not yet where they will be)
		if plan := sf.load(st, row, want, budget, asking); !plan.forced && sf.crossable(plan.st, st.split, want, row) {
			return plan
		}
		if row == 0 {
			return sf.load(st, row, want, budget, asking)
		}
	}
	return sf.load(st, row, st.split, budget, asking)
}

// open makes the band at row. Where it writes a slot that the rows of
// rest before it show, those rows are drawn again without that slot.
func (sf *splitFit) open(st splitState, row, want int) splitState {
	budget := sf.max
	if row == 0 {
		budget = 99
	}
	next := sf.choose(st, row, want, budget, false).st
	if row == 0 {
		next.split = want
	}
	for back := max(0, row-sf.rest); back < row; back++ {
		again := false
		for side := 0; side < 2; side++ {
			for slot := 0; slot < 4; slot++ {
				if st.ink[side][slot] != next.ink[side][slot] {
					sf.out[side][back][slot] = nobody
					again = true
				}
			}
		}
		if again {
			sf.reshow(back)
		}
	}
	sf.bands = append(sf.bands, SplitBand{Row: row, Split: next.split, Margin: next.margin, Left: next.ink[sideLeft], Right: next.ink[sideRight]})
	return next
}

// due says whether a band should begin on row: something there is shown
// that the registers do not hold and could, the split should move and may,
// or (soft allowing) a shade is out or the margins are.
func (sf *splitFit) due(st splitState, row, want, soft int) bool {
	if len(sf.bands) >= sf.limit-1 {
		return false
	}
	plan := sf.choose(st, row, want, sf.max, true)
	if plan.st.split != st.split {
		return true
	}
	for side := 0; side < 2; side++ {
		_, seen := sf.sum(side, st.split, row, row+1)
		for ink := uint8(0); ink < proto.InkNone; ink++ {
			was, now := st.slot(side, ink), plan.st.slot(side, ink)
			switch {
			case now < 0 || (was >= 0 && st.ink[side][was] == plan.st.ink[side][now]):
			case was < 0 && seen[ink]: // an ink the row shows
				return true
			case was < 0 && soft < 2: // white for the ball; the margin's ink
				return true
			case was >= 0 && soft < 3: // a shade
				step := int(plan.st.ink[side][now]>>4) - int(st.ink[side][was]>>4)
				if soft == 0 || step > 1 || step < -1 {
					return true
				}
			}
		}
	}
	return plan.st.margin != st.margin && soft < 2
}

// finish writes the bands' end and keeps the picture as the display will
// show it. The end frees slot 0 on both sides for the rows under the
// picture, as the first band left it to the rows above. An ink that slot
// still shows in the picture's last rows is first given a second slot, by
// the last band or one made for it, and is drawn in that from there down;
// if no slot can be had for less than those rows of it are worth, they
// are drawn in another ink.
func (sf *splitFit) finish() {
	f := sf.f
	from := sf.high - sf.rest // the rows the end's writes may come in
	for side := 0; side < 2; side++ {
		st := sf.state[sf.high-1]
		ink := st.live(side, 0)
		if ink >= proto.InkNone || sf.rested(side, 0, sf.high) {
			continue
		}
		worth := 0.0
		for row := from; row < sf.high; row++ {
			worth += sf.drawnW[side][row][0][ink]
		}
		// the band that moves it: the last, if it begins no later than
		// those rows; else a new one on their first, if there is room
		last := sf.bands[len(sf.bands)-1]
		row, fresh := last.Row, false
		if last.Row > from {
			row = -1
		} else if from-last.Row >= sf.gap {
			row, fresh = from, true
		}
		pick, least := -1, worth
		for slot := 1; slot < 4 && row >= 0; slot++ {
			old := st.live(side, slot)
			cost := sf.blocked(side, slot, row, ink)
			for under := row; under < sf.high && old < proto.InkNone; under++ {
				cost += sf.drawnW[side][under][slot][old]
			}
			for under := row; under < sf.high; under++ { // (and what stands in for others there)
				for other, heft := range sf.drawnW[side][under][slot] {
					if uint8(other) != old && uint8(other) != ink {
						cost += heft
					}
				}
			}
			if cost < least {
				pick, least = slot, cost
			}
		}
		if pick >= 0 && !fresh {
			right, left := bandWrites(sf.bands[max(len(sf.bands)-2, 0)], last)
			if len(sf.bands) > 1 && right+left >= sf.max {
				pick = -1
			}
		}
		if pick < 0 {
			for back := from; back < sf.high; back++ {
				sf.out[side][back][0] = nobody
				sf.reshow(back)
			}
			continue
		}
		st.ink[side][pick] = ink | sf.level(ink, row)<<4
		st.gone[side] = st.gone[side]&^(1<<pick) | 1
		band := SplitBand{Row: row, Split: st.split, Margin: st.margin, Left: st.ink[sideLeft], Right: st.ink[sideRight]}
		if fresh {
			sf.bands = append(sf.bands, band)
		} else {
			sf.bands[len(sf.bands)-1] = band
		}
		for back := max(0, row-sf.rest); back < row; back++ {
			sf.out[side][back][pick] = nobody
			sf.reshow(back)
		}
		for under := row; under < sf.high; under++ {
			sf.state[under] = st
			sf.reshow(under)
		}
	}
	st := sf.state[sf.high-1]
	end := SplitBand{Row: sf.high, Split: st.split, Margin: st.margin, Left: st.ink[sideLeft], Right: st.ink[sideRight]}
	end.Left[0], end.Right[0] = proto.InkNone, proto.InkNone
	sf.bands = append(sf.bands, end)
	f.Split = append([]SplitBand(nil), sf.bands...)
	f.True = append([]uint8(nil), f.Pix...)
	f.Slot = sf.slotAt
	copy(f.Pix, sf.inkAt)
}
