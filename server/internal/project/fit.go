package project

import (
	"math/bits"
	"sort"

	"fujigolf/internal/o2"
	"fujigolf/internal/proto"
)

// weight is how much a class's pixels count when something must give: the
// things a golfer plays by outweigh the scenery.
var weight = [proto.NClasses]float64{
	proto.CSky: 2, proto.CRough: 1.5, proto.CFairway: 2, proto.CGreen: 4, proto.CSand: 3,
	proto.CWater: 3, proto.CLeaf: 1.5, proto.CDark: 1, proto.CTrunk: 0.8, proto.CCup: 30,
}

// near lists, for each class, what it may be drawn as when it cannot be
// kept: the likeliest first.
var near = [proto.NClasses][]uint8{
	proto.CSky:     {proto.CWater, proto.CSand, proto.CFairway},
	proto.CRough:   {proto.CLeaf, proto.CDark, proto.CFairway, proto.CGreen},
	proto.CFairway: {proto.CGreen, proto.CRough, proto.CLeaf, proto.CSand},
	proto.CGreen:   {proto.CFairway, proto.CRough, proto.CLeaf, proto.CSand},
	proto.CSand:    {proto.CFairway, proto.CGreen, proto.CSky, proto.CRough},
	proto.CWater:   {proto.CSky, proto.CDark, proto.CRough},
	proto.CLeaf:    {proto.CDark, proto.CRough, proto.CFairway, proto.CGreen},
	proto.CDark:    {proto.CLeaf, proto.CTrunk, proto.CRough, proto.CWater},
	proto.CTrunk:   {proto.CDark, proto.CLeaf, proto.CRough, proto.CCup},
	proto.CCup:     {proto.CDark, proto.CTrunk, proto.CWater, proto.CRough},
}

// border lists the classes a display's border may show, the quietest first.
var border = []uint8{proto.CSky, proto.CRough, proto.CDark, proto.CLeaf, proto.CFairway, proto.CGreen,
	proto.CWater, proto.CSand, proto.CTrunk, proto.CCup}

// stand is what class c is drawn as when only the classes in kept (a bit
// each) can be: itself, else its nearest, else whatever is commonest.
func stand(c uint8, kept int, count *[proto.NClasses]int) uint8 {
	if kept&(1<<c) != 0 {
		return c
	}
	for _, n := range near[c] {
		if kept&(1<<n) != 0 {
			return n
		}
	}
	best, bn := uint8(0), -1
	for k := 0; k < proto.NClasses; k++ {
		if kept&(1<<k) != 0 && count[k] > bn {
			best, bn = uint8(k), count[k]
		}
	}
	return best
}

// Fitted is a picture a client's display can show.
type Fitted struct {
	*Picture
	Caps Caps

	// FamLine: the bands; Slot holds a slot number a pixel
	Bands []Band
	Slot  []uint8

	// FamCard: the patterns and the cells
	Cards []uint64 // a pattern: bit (cw*ch-1) is the top left pixel
	Cells []Cell

	// FamSplit: the bands, the last of them the picture's end (its Row is
	// the picture's height); Slot holds a slot number a pixel, and Pix an
	// ink (a class, or the pin's white or its flag's)
	Split []SplitBand
	True  []uint8 // ...and the picture before it was fitted, the pin in it

	// FamVdc: what the chip is given; Pix holds one of its sixteen colours
	// a pixel
	Vdc *o2.Picture
	// FamTile: the palettes; Slot holds a slot number a pixel
	Tiles *Tiles
}

// Band says which class each ink slot holds from row Row down.
type Band struct {
	Row  int
	Inks []uint8
}

// Cell is one card: all Bg (Card 0), or pattern Card-1 with its set bits Fg.
type Cell struct {
	Card   int
	Fg, Bg uint8
}

// Fit makes pic obey cp's display family. The picture's classes are
// changed in place where the display cannot show them.
func Fit(pic *Picture, cp Caps) *Fitted {
	f := &Fitted{Picture: pic, Caps: cp}
	if cp.Edge() {
		pic.edge()
	}
	switch cp.Family {
	case proto.FamLine:
		if cp.TwoInk() && pic.Cam != nil && pic.Cam.Kind == proto.SkMap {
			f.mapRows()
		}
		f.fitLines()
	case proto.FamCell:
		f.fitCells(cp.CellW(), cp.CellH(), 0, 0)
	case proto.FamCard:
		f.fitCards()
	case proto.FamPal:
		f.fitPal()
	case proto.FamSplit:
		f.fitSplit()
	case proto.FamVdc:
		f.fitVdc()
	case proto.FamTile:
		f.fitTiles()
	}
	return f
}

// fitLines allots the ink slots row by row. A change of inks is a page
// fault: the slot given up is the one whose class is next wanted latest.
// Where a stretch of rows wants more classes than there are slots, the
// lightest give way to their nearest.
func (f *Fitted) fitLines() {
	k, gap, most := f.Caps.Inks(), f.Caps.Gap(), f.Caps.Bands()
	w, h := f.W, f.H
	count := make([][proto.NClasses]int, h)
	for y := 0; y < h; y++ {
		for _, c := range f.Pix[y*w : y*w+w] {
			count[y][c]++
		}
	}
	// next[y][c]: the first row at or after y with class c (h: none)
	next := make([][proto.NClasses]int, h+1)
	for c := range next[h] {
		next[h][c] = h
	}
	for y := h - 1; y >= 0; y-- {
		next[y] = next[y+1]
		for c, n := range count[y] {
			if n > 0 {
				next[y][c] = y
			}
		}
	}
	slots := make([]uint8, k)
	have := 0 // the classes in the slots, a bit each
	used := 0 // slots filled so far
	f.Slot = make([]uint8, w*h)
	bandOf := make([]int, h)

	for y := 0; y < h; {
		// the classes wanted over the rows this band cannot change in
		end := min(h, y+gap)
		if len(f.Bands) == most-1 || most == 1 {
			end = h // the last band: it holds to the bottom
		}
		var sum [proto.NClasses]float64
		for r := y; r < end; r++ {
			for c, n := range count[r] {
				sum[c] += float64(n) * weight[c]
			}
		}
		var want []uint8
		for c, s := range sum {
			if s > 0 {
				want = append(want, uint8(c))
			}
		}
		sort.SliceStable(want, func(a, b int) bool { return sum[want[a]] > sum[want[b]] })
		if len(want) > k {
			want = want[:k]
		}
		need := 0
		for _, c := range want {
			need |= 1 << c
		}
		// bring in what is wanted and not held
		for _, c := range want {
			if have&(1<<c) != 0 {
				continue
			}
			s := used
			if used < k {
				used++
			} else {
				// give up the slot whose class is wanted latest (never one wanted now)
				s = -1
				far := -1
				for i, old := range slots {
					if need&(1<<old) != 0 {
						continue
					}
					if n := next[end][old]; n > far {
						s, far = i, n
					}
				}
				have &^= 1 << slots[s]
			}
			slots[s] = c
			have |= 1 << c
		}
		f.Bands = append(f.Bands, Band{Row: y, Inks: append([]uint8(nil), slots...)})
		// the band runs until a row wants a class it does not hold
		r := y
		for ; r < end; r++ {
			bandOf[r] = len(f.Bands) - 1
		}
		for ; r < h; r++ {
			miss := false
			for c, n := range count[r] {
				if n > 0 && have&(1<<c) == 0 {
					miss = true
				}
			}
			if miss && len(f.Bands) < most {
				break
			}
			bandOf[r] = len(f.Bands) - 1
		}
		y = r
	}
	// Slot 0 is the display's background, which on most machines also
	// paints the border: in each band it holds the quietest class the
	// band's rows show (sky, else rough, ...), so the border does not
	// flicker through sand and water down the screen.
	for bi := range f.Bands {
		var seen [proto.NClasses]bool
		for y := 0; y < h; y++ {
			if bandOf[y] != bi {
				continue
			}
			for c, n := range count[y] {
				if n > 0 {
					seen[c] = true
				}
			}
		}
		inks := f.Bands[bi].Inks
		best, rank := -1, len(border)
		for i, c := range inks {
			for r, bc := range border {
				if bc == c && seen[c] && r < rank {
					best, rank = i, r
				}
			}
		}
		if best > 0 {
			inks[0], inks[best] = inks[best], inks[0]
		}
	}
	// draw each row in its band's inks
	for y := 0; y < h; y++ {
		b := f.Bands[bandOf[y]]
		kept := 0
		var slotOf [proto.NClasses]uint8
		for i := len(b.Inks) - 1; i >= 0; i-- {
			kept |= 1 << b.Inks[i]
			slotOf[b.Inks[i]] = uint8(i)
		}
		for x := 0; x < w; x++ {
			c := stand(f.Pix[y*w+x], kept, &count[y])
			f.Pix[y*w+x] = c
			f.Slot[y*w+x] = slotOf[c]
		}
	}
}

// mapRows makes a map fit two inks a row before the inks are allotted. A
// row keeps the ground the map is drawn on (the rough) and one thing more.
// Where a row holds two or more things, the fairway and a hazard beside it,
// they take the rows in turn, so each still shows, hatched, and neither is
// cut through; what a row does not keep is drawn as the rough. Trees keep a
// row only when nothing else wants it.
func (f *Fitted) mapRows() {
	wide, high := f.W, f.H
	turn := 0
	for line := 0; line < high; line++ {
		row := f.Pix[line*wide : line*wide+wide]
		var count [proto.NClasses]int
		for _, class := range row {
			count[class]++
		}
		back := uint8(proto.CRough)
		if count[back] == 0 {
			for class, pixels := range count {
				if pixels > count[back] {
					back = uint8(class)
				}
			}
		}
		// what wants the row, the heaviest first: the ground's classes, else the trees'
		var want []uint8
		for _, tree := range [2]bool{false, true} {
			for class, pixels := range count {
				isTree := class == proto.CLeaf || class == proto.CDark || class == proto.CTrunk
				if pixels > 0 && uint8(class) != back && isTree == tree {
					want = append(want, uint8(class))
				}
			}
			if len(want) > 0 {
				break
			}
		}
		if len(want) == 0 {
			continue
		}
		sort.SliceStable(want, func(one, two int) bool {
			return float64(count[want[one]])*weight[want[one]] > float64(count[want[two]])*weight[want[two]]
		})
		// the first shared row goes to the lightest (a bunker one row high
		// still shows), the next to the one before it, and round
		keep := want[0]
		if len(want) > 1 {
			keep = want[len(want)-1-turn%len(want)]
			turn++
		} else {
			turn = 0
		}
		for col, class := range row {
			if class != back && class != keep {
				row[col] = back
			}
		}
	}
}

// fitCells leaves at most two classes in each cell of cw x ch pixels. A
// minor class with `few` pixels or fewer is dropped; with fg set (a bit a
// class), one of the two must be in fg.
func (f *Fitted) fitCells(cw, ch, few, fg int) {
	for cy := 0; cy < f.H; cy += ch {
		for cx := 0; cx < f.W; cx += cw {
			var count [proto.NClasses]int
			for y := cy; y < cy+ch; y++ {
				for x := cx; x < cx+cw; x++ {
					count[f.Pix[y*f.W+x]]++
				}
			}
			a, b := -1, -1 // the heaviest two
			for c, n := range count {
				if n == 0 {
					continue
				}
				s := float64(n) * weight[c]
				switch {
				case a < 0 || s > float64(count[a])*weight[a]:
					a, b = c, a
				case b < 0 || s > float64(count[b])*weight[b]:
					b = c
				}
			}
			if b >= 0 && min(count[a], count[b]) <= few {
				if count[b] > count[a] {
					a = b
				}
				b = -1
			}
			if b >= 0 && fg != 0 && fg&(1<<a) == 0 && fg&(1<<b) == 0 {
				// neither can be a card's foreground: one of them becomes
				// the nearest class that can, whichever has one nearer (the
				// lesser of the two when it is a tie)
				if count[b] > count[a] {
					a, b = b, a
				}
				other, sub, rank := -1, -1, 99
				for _, c := range [2]int{b, a} {
					for i, n := range near[c] {
						if fg&(1<<n) != 0 && i < rank {
							other, sub, rank = c, int(n), i
							break
						}
					}
				}
				if sub < 0 {
					b = -1
				} else {
					for y := cy; y < cy+ch; y++ {
						for x := cx; x < cx+cw; x++ {
							if int(f.Pix[y*f.W+x]) == other {
								f.Pix[y*f.W+x] = uint8(sub)
							}
						}
					}
					count[sub] += count[other]
					count[other] = 0
					if other == a {
						a = b
					}
					b = sub
				}
			}
			kept := 1 << a
			if b >= 0 {
				kept |= 1 << b
			}
			for y := cy; y < cy+ch; y++ {
				for x := cx; x < cx+cw; x++ {
					f.Pix[y*f.W+x] = stand(f.Pix[y*f.W+x], kept, &count)
				}
			}
		}
	}
}

// fitPairs is fitCells for a display whose cards are one of a few classes
// (the ink: Caps.Fg) on one of a few others (the paper: Caps.Fg2), and
// nothing else: the H19's block characters, which are white on black. The
// classes of a mask look alike on such a display, so they are weighed as
// one. A cell whose heaviest two are the ink and the paper keeps both, and
// whatever else is in it becomes the nearer of them; any other cell is all
// its heaviest class.
func (f *Fitted) fitPairs(cw, ch int) {
	ink, paper := f.Caps.Fg, f.Caps.Paper()
	for cellTop := 0; cellTop < f.H; cellTop += ch {
		for cellLeft := 0; cellLeft < f.W; cellLeft += cw {
			var count [proto.NClasses]int
			for row := cellTop; row < cellTop+ch; row++ {
				for col := cellLeft; col < cellLeft+cw; col++ {
					count[f.Pix[row*f.W+col]]++
				}
			}
			// the ink's weight and its heaviest class, the paper's, and
			// the heaviest class that is neither
			var sum [2]float64
			best := [3]int{-1, -1, -1}
			var top [3]float64
			seen := 0
			for class, num := range count {
				if num == 0 {
					continue
				}
				seen++
				heft, kind := float64(num)*weight[class], 2
				switch {
				case ink&(1<<class) != 0:
					kind = 0
					sum[0] += heft
				case paper&(1<<class) != 0:
					kind = 1
					sum[1] += heft
				}
				if best[kind] < 0 || heft > top[kind] {
					best[kind], top[kind] = class, heft
				}
			}
			if seen < 2 {
				continue
			}
			if best[0] >= 0 && best[1] >= 0 && top[2] <= min(sum[0], sum[1]) {
				kept := 1<<best[0] | 1<<best[1]
				for row := cellTop; row < cellTop+ch; row++ {
					for col := cellLeft; col < cellLeft+cw; col++ {
						class := f.Pix[row*f.W+col]
						switch {
						case ink&(1<<class) != 0:
							class = uint8(best[0])
						case paper&(1<<class) != 0:
							class = uint8(best[1])
						default:
							class = stand(class, kept, &count)
						}
						f.Pix[row*f.W+col] = class
					}
				}
				continue
			}
			all := best[2]
			if all < 0 || sum[0] > top[2] || sum[1] > top[2] {
				all = best[0]
				if best[0] < 0 || (best[1] >= 0 && sum[1] > sum[0]) {
					all = best[1]
				}
			}
			for row := cellTop; row < cellTop+ch; row++ {
				for col := cellLeft; col < cellLeft+cw; col++ {
					f.Pix[row*f.W+col] = uint8(all)
				}
			}
		}
	}
}

// fitCards makes the picture out of cards: every cell one class, or one of
// a few two-class patterns. Patterns are shared wherever two cells have the
// same one; when there are still too many, the two most alike become one,
// the rarer redrawn as the commoner, until the budget is met.
func (f *Fitted) fitCards() {
	cw, ch := f.Caps.CellW(), f.Caps.CellH()
	fg := f.Caps.Fg
	if f.Caps.Paper() != 0 {
		f.fitPairs(cw, ch)
	} else {
		few := 2
		if cw*ch <= 8 {
			few = 0 // (a cell of a few pixels: each is a good part of it)
		}
		f.fitCells(cw, ch, few, fg)
	}
	cols, rows := f.W/cw, f.H/ch
	f.Cells = make([]Cell, cols*rows)
	full := uint64(1)<<(cw*ch) - 1
	if cw*ch == 64 {
		full = ^uint64(0)
	}
	type pat struct {
		bits  uint64
		cells []int
	}
	index := map[uint64]int{}
	var pats []*pat
	raw := make([]uint64, cols*rows)
	for i := range f.Cells {
		cx, cy := i%cols*cw, i/cols*ch
		a := f.Pix[cy*f.W+cx]
		b := a
		for y := cy; y < cy+ch; y++ {
			for x := cx; x < cx+cw; x++ {
				if c := f.Pix[y*f.W+x]; c != a {
					b = c
				}
			}
		}
		if a == b {
			f.Cells[i] = Cell{Bg: a}
			continue
		}
		// which of the two is the foreground: the one the client allows,
		// else the one that makes the pattern's first pixel clear (so a
		// pattern and its negative are one card)
		fgc, bgc := b, a
		switch {
		case fg != 0 && fg&(1<<a) != 0 && fg&(1<<b) == 0:
			fgc, bgc = a, b
		case fg != 0 && fg&(1<<b) != 0 && fg&(1<<a) == 0:
		}
		var m uint64
		for y := cy; y < cy+ch; y++ {
			for x := cx; x < cx+cw; x++ {
				m <<= 1
				if f.Pix[y*f.W+x] == fgc {
					m |= 1
				}
			}
		}
		free := fg == 0 || (fg&(1<<a) != 0 && fg&(1<<b) != 0)
		if free && bits.OnesCount64(m) > cw*ch/2 {
			m, fgc, bgc = ^m&full, bgc, fgc
		}
		f.Cells[i] = Cell{Card: 1, Fg: fgc, Bg: bgc}
		raw[i] = m
		k, ok := index[m]
		if !ok {
			k = len(pats)
			index[m] = k
			pats = append(pats, &pat{bits: m})
		}
		pats[k].cells = append(pats[k].cells, i)
	}
	// too many: merge the closest pair, the rarer into the commoner
	for live := len(pats); live > f.Caps.Cards(); live-- {
		bi, bj, best := -1, -1, 1<<30
		for i, p := range pats {
			if p == nil {
				continue
			}
			for j := i + 1; j < len(pats); j++ {
				q := pats[j]
				if q == nil {
					continue
				}
				d := bits.OnesCount64(p.bits^q.bits) * min(len(p.cells), len(q.cells))
				if d < best {
					bi, bj, best = i, j, d
				}
			}
		}
		if len(pats[bi].cells) < len(pats[bj].cells) {
			bi, bj = bj, bi
		}
		pats[bi].cells = append(pats[bi].cells, pats[bj].cells...)
		pats[bj] = nil
	}
	for _, p := range pats {
		if p == nil {
			continue
		}
		f.Cards = append(f.Cards, p.bits)
		for _, i := range p.cells {
			f.Cells[i].Card = len(f.Cards)
		}
	}
	// the picture as the cards draw it
	for i, c := range f.Cells {
		if c.Card == 0 {
			continue
		}
		m := f.Cards[c.Card-1]
		cx, cy := i%cols*cw, i/cols*ch
		for y := 0; y < ch; y++ {
			for x := 0; x < cw; x++ {
				v := c.Bg
				if m>>(cw*ch-1-(y*cw+x))&1 != 0 {
					v = c.Fg
				}
				f.Pix[(cy+y)*f.W+cx+x] = v
			}
		}
	}
}
