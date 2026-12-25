package project

import (
	"math"
	"sort"

	"fujigolf/internal/o2"
	"fujigolf/internal/proto"
)

// The Intel 8244's fitter (FamVdc): a picture out of a background and a
// grid whose colours change down the screen, and characters of a ROM font
// (package o2 says what the chip can do). It is done in three steps, twice
// over: the grid and its colours for the whole picture; then the characters
// one at a time, each the one that mends the most, wherever that is; then
// each of them taken up again and put down where it now does the most good.
// The second time round the grid is not asked for what a character covers.
//
// Everything is weighed by what it looks like: a pixel costs how far the
// colour it is shown in is from the one its class ought to have, and more
// where it would pass for a hazard that is not there.

// VdcSingles is how many characters a scene of a kind may have: a map has no
// gauge to leave room for.
func (c Caps) VdcSingles(kind int) int {
	if kind == proto.SkMap {
		return c.Fg
	}
	return c.P1
}

// VdcQuads and VdcBands: the most quads, and changes down the screen.
func (c Caps) VdcQuads() int { return c.P2 }
func (c Caps) VdcBands() int { return c.P3 }

const (
	vdcRows  = o2.PicH / 2 // the fitter's rows are two lines: a character's dot
	vdcBlock = o2.GridH / 2
	vdcEdge  = 8.0  // pixels of margin that count, each side
	vdcInk   = 5.0  // what a change of colours must save
	vdcLoad  = 12.0 // ...and a load of the grid
	vdcChar  = 7.0  // ...and a character
)

// vdcWeight is how much a class's pixels count.
var vdcWeight = [proto.NClasses]float64{
	proto.CSky: 1, proto.CRough: 1, proto.CFairway: 1.2, proto.CGreen: 3, proto.CSand: 3,
	proto.CWater: 2.5, proto.CLeaf: 1, proto.CDark: 0.8, proto.CTrunk: 0.3, proto.CCup: 1,
}

// vdcAlso is what else a class may be shown as, at a small cost: the bright
// one of a dim colour is all a character can be.
var vdcAlso = [proto.NClasses][16]float64{
	proto.CWater: {o2.Blue: 0.2, o2.DimBlue: 0.2},
	proto.CLeaf:  {o2.Green: 0.25, o2.DimGreen: 0.25},
	proto.CDark:  {o2.Green: 0.25, o2.DimGreen: 0.25},
}

// lab is a palette colour in OKLab, where a distance is a difference seen.
func lab(rgb uint32) [3]float64 {
	line := func(val uint32) float64 {
		part := float64(val&255) / 255
		if part <= 0.04045 {
			return part / 12.92
		}
		return math.Pow((part+0.055)/1.055, 2.4)
	}
	red, grn, blu := line(rgb>>16), line(rgb>>8), line(rgb)
	one := math.Cbrt(0.4122214708*red + 0.5363325363*grn + 0.0514459929*blu)
	two := math.Cbrt(0.2119034982*red + 0.6806995451*grn + 0.1073969566*blu)
	three := math.Cbrt(0.0883024619*red + 0.2817188376*grn + 0.6299787005*blu)
	return [3]float64{
		0.2104542553*one + 0.7936177850*two - 0.0040720468*three,
		1.9779984951*one - 2.4285922050*two + 0.4505937099*three,
		0.0259040371*one + 0.7827717662*two - 0.8086757660*three,
	}
}

// vdcCosts is what a pixel of each class costs in each colour; trap how
// much more where it would pass for a hazard.
func vdcCosts(want *[proto.NClasses]uint8, trap float64) (cost [proto.NClasses][16]float64) {
	var spot [16][3]float64
	for ink, rgb := range o2.Palette {
		spot[ink] = lab(rgb)
	}
	hazard := map[uint8]float64{}
	for _, class := range []uint8{proto.CGreen, proto.CSand, proto.CWater} {
		hazard[want[class]] = vdcWeight[class]
	}
	hazard[o2.Grey] = 1 // (a map's trees)
	for class := range cost {
		for ink := range cost[class] {
			if uint8(ink) == want[class] {
				continue
			}
			if also := vdcAlso[class][ink]; also > 0 {
				cost[class][ink] = also * vdcWeight[class]
				continue
			}
			own, got := spot[want[class]], spot[ink]
			far := math.Sqrt((own[0]-got[0])*(own[0]-got[0]) + (own[1]-got[1])*(own[1]-got[1]) + (own[2]-got[2])*(own[2]-got[2]))
			cost[class][ink] = vdcWeight[class]*math.Min(1, 0.15+far/0.3) + trap*hazard[uint8(ink)]
		}
	}
	return cost
}

// vdcFit is a fit in the making.
type vdcFit struct {
	kind  int
	caps  Caps
	want  *[proto.NClasses]uint8
	cost  [proto.NClasses][16]float64
	class []uint8 // the picture wanted, a class a pixel
	hide  []bool  // pixels a character covers: the grid may show anything there
	bands []o2.Band
	quads []o2.Quad
	ones  []o2.Char

	ground []uint8 // the background and the grid, an ink a pixel
	shown  []uint8 // ...with the characters
	busy   []int16 // how many characters' cells a pixel is in
	price  [16][]float64
	now    []float64 // what each pixel costs as it is shown
	gain   []*vdcGain
}

// fitVdc fits the picture to the chip.
func (f *Fitted) fitVdc() {
	fit := &vdcFit{kind: f.Cam.Kind, caps: f.Caps, class: append([]uint8(nil), f.Pix...)}
	fit.want = &o2.Client.Want[fit.kind]
	trap := 0.6
	if fit.kind == proto.SkMap { // (a creek is thinner than a character)
		trap = 0.25
	}
	fit.cost = vdcCosts(fit.want, trap)
	for ink := range fit.price {
		fit.price[ink] = make([]float64, len(fit.class))
		for at, class := range fit.class {
			fit.price[ink][at] = fit.cost[class][ink]
		}
	}
	fit.hide = make([]bool, len(fit.class))
	best, least := o2.Picture{}, math.Inf(1)
	for round := 0; round < 2; round++ {
		fit.grid()
		fit.chars()
		total := 0.0
		for _, val := range fit.now {
			total += val
		}
		if total < least {
			least = total
			best = o2.Picture{Bands: append([]o2.Band(nil), fit.bands...), Singles: append([]o2.Char(nil), fit.ones...),
				Quads: append([]o2.Quad(nil), fit.quads...)}
		}
		for at := range fit.hide {
			fit.hide[at] = fit.shown[at] != fit.ground[at]
		}
	}
	f.Vdc = &best
	f.Pix = best.Pixels()
}

// ---- the grid ----

// vdcPair is a background and a grid colour.
type vdcPair struct{ back, grid uint8 }

// vdcRun is a stretch of rows in one pair of colours.
type vdcRun struct {
	row  int
	pair vdcPair
}

// vdcPart is a stretch of rows with one pattern of the ten columns.
type vdcPart struct {
	from, to int // its rows, the seam's among them
	load     bool
	cols     uint16
	runs     []vdcRun // the first at from
}

// grid finds the bands: for each of the grid's own rows the best way to cut
// it into parts, every part a pattern of the ten columns. A pattern may
// change for nothing where the grid's own rows meet, since a load holds all
// eight of them; anywhere else it takes another load, and a seam. Where
// there are more changes than the client can make, each must save more.
func (fit *vdcFit) grid() {
	var cell [vdcRows][o2.Cols + 1][16]float64
	var have [vdcRows][proto.NClasses]int
	for row := 0; row < vdcRows; row++ {
		for col := 0; col < o2.Cols; col++ {
			var count [proto.NClasses]int
			for line := 2 * row; line < 2*row+2; line++ {
				for at := line*o2.PicW + col*o2.ColW; at < line*o2.PicW+(col+1)*o2.ColW; at++ {
					if !fit.hide[at] {
						count[fit.class[at]]++
					}
				}
			}
			for class, num := range count {
				have[row][class] += num
				if num > 0 {
					for ink := range cell[row][col] {
						cell[row][col][ink] += float64(num) * fit.cost[class][ink]
					}
				}
			}
		}
	}
	// the screen's margins show the background: they should go with the
	// picture's edges
	for row := 0; row < vdcRows; row++ {
		for line := 2 * row; line < 2*row+2; line++ {
			for _, at := range []int{line * o2.PicW, line*o2.PicW + o2.PicW - 1} {
				for ink := range cell[row][o2.Cols] {
					cell[row][o2.Cols][ink] += vdcEdge * fit.cost[fit.class[at]][ink]
				}
			}
		}
	}
	for scale := 1.0; ; scale *= 1.5 {
		parts := fit.cut(&cell, &have, vdcInk*scale, vdcLoad*scale)
		fit.bands = vdcBands(parts)
		loads := 0
		for _, band := range fit.bands {
			if band.Load {
				loads++
			}
		}
		if loads <= o2.MaxLoads && len(fit.bands) <= fit.caps.VdcBands() {
			break
		}
	}
	pic := o2.Picture{Bands: fit.bands}
	fit.ground = pic.Ground()
}

func (fit *vdcFit) cut(cell *[vdcRows][o2.Cols + 1][16]float64, have *[vdcRows][proto.NClasses]int, inkPrice, loadPrice float64) []vdcPart {
	var parts []vdcPart
	pair, clear := vdcPair{}, 0 // the colours so far, and the first row that may change again
	for top := 0; top < vdcRows; top += vdcBlock {
		// the colours worth trying here
		var sum [proto.NClasses]int
		for row := top; row < top+vdcBlock; row++ {
			for class, num := range have[row] {
				sum[class] += num
			}
		}
		backs, grids := map[uint8]bool{o2.DimGreen: true}, map[uint8]bool{o2.DimGreen: true}
		if top > 0 {
			backs[pair.back], grids[pair.grid] = true, true
		}
		for class, num := range sum {
			if num > 0 {
				if ink := fit.want[class]; ink < 8 {
					backs[ink] = true
				}
				grids[fit.want[class]] = true
			}
		}
		var pairs []vdcPair
		for back := uint8(0); back < 8; back++ {
			for grid := uint8(0); grid < 16; grid++ {
				if backs[back] && grids[grid] {
					pairs = append(pairs, vdcPair{back, grid})
				}
			}
		}
		solver := &vdcSolver{cell: cell, pairs: pairs, inkPrice: inkPrice}
		best, least := []vdcPart(nil), math.Inf(1)
		bestPair, bestClear := pair, clear
		try := func(cuts ...int) {
			total, now, free := 0.0, pair, clear
			var got []vdcPart
			from := top
			for num := 0; num <= len(cuts); num++ {
				to := top + vdcBlock
				if num < len(cuts) {
					to = cuts[num]
				}
				if num > 0 && from < free {
					return
				}
				part, cost, last, next := solver.part(from, to, num > 0, now, free, top == 0 && num == 0)
				if num > 0 {
					cost += loadPrice
				}
				total += cost
				if total >= least {
					return
				}
				got = append(got, part)
				now, free, from = last, next, to
			}
			best, least, bestPair, bestClear = got, total, now, free
		}
		try()
		const seam = o2.Seam/2 + 1                              // a part's fewest rows
		latest := min(top+vdcBlock-seam, vdcRows-o2.AfterGrd/2) // (the picture's end is a change too)
		for one := top + 1; one <= latest; one++ {
			try(one)
		}
		for one := top + 1; one <= latest-seam; one++ {
			for two := one + seam; two <= latest; two++ {
				try(one, two)
			}
		}
		parts = append(parts, best...)
		pair, clear = bestPair, bestClear
	}
	return parts
}

// (after a load's seam the rows between two changes are the usual ones)
var _ = [1]struct{}{}[o2.AfterGrd-o2.Seam-o2.AfterInk]

// vdcSolver finds one part's pattern and its colours.
type vdcSolver struct {
	cell     *[vdcRows][o2.Cols + 1][16]float64
	pairs    []vdcPair
	inkPrice float64
}

// part is rows from..to as one pattern. load: they begin with a load, its
// seam all background. now: the colours before it; free: the first row that
// may change them. first: the picture's top, where a change costs nothing.
// It returns the part, what it costs, its last colours, and the first row
// after it that may change.
func (sol *vdcSolver) part(from, to int, load bool, now vdcPair, free int, first bool) (vdcPart, float64, vdcPair, int) {
	body := from
	if load {
		body += o2.Seam / 2
	}
	sum := func(col int, ink uint8, start, end int) float64 {
		total := 0.0
		for row := start; row < end; row++ {
			total += sol.cell[row][col][ink]
		}
		return total
	}
	// the patterns to begin with: the best two colours for all its rows
	type seed struct {
		cost float64
		cols uint16
	}
	var seeds []seed
	var flat [16][o2.Cols + 1]float64
	var known [16]bool
	total := func(ink uint8) *[o2.Cols + 1]float64 {
		if !known[ink] {
			known[ink] = true
			for col := range flat[ink] {
				flat[ink][col] = sum(col, ink, body, to)
			}
		}
		return &flat[ink]
	}
	for _, pair := range sol.pairs {
		var got seed
		back, grid := total(pair.back), total(pair.grid)
		for col := range back {
			if grid[col] < back[col] && col < o2.Cols {
				got.cols |= 1 << col
				got.cost += grid[col]
			} else {
				got.cost += back[col]
			}
		}
		seeds = append(seeds, got)
	}
	sort.SliceStable(seeds, func(a, b int) bool { return seeds[a].cost < seeds[b].cost })
	best, least := vdcPart{}, math.Inf(1)
	bestPair, bestFree := now, free
	tried := map[uint16]bool{}
	for num := 0; num < len(seeds) && num < 3; num++ {
		cols := seeds[num].cols
		for again := 0; again < 4 && !tried[cols]; again++ {
			tried[cols] = true
			runs, cost, next := sol.runs(from, body, to, cols, load, now, free, first)
			if cost < least {
				least = cost
				best = vdcPart{from: from, to: to, load: load, cols: cols, runs: runs}
				bestPair, bestFree = runs[len(runs)-1].pair, next
			}
			cols = 0
			for col := 0; col < o2.Cols; col++ {
				back, grid := 0.0, 0.0
				for idx, run := range runs {
					start, end := max(run.row, body), to
					if idx+1 < len(runs) {
						end = runs[idx+1].row
					}
					back += sum(col, run.pair.back, start, end)
					grid += sum(col, run.pair.grid, start, end)
				}
				if grid < back {
					cols |= 1 << col
				}
			}
		}
	}
	return best, least, bestPair, bestFree
}

// runs is the cheapest colours, row by row, for a pattern.
func (sol *vdcSolver) runs(from, body, to int, cols uint16, load bool, now vdcPair, free int, first bool) ([]vdcRun, float64, int) {
	const ages = o2.AfterInk / 2 // rows since the last change: 0, 1 ... enough
	num := len(sol.pairs)
	high := to - body
	cost := make([]float64, (high+1)*num*ages)
	came := make([]int32, (high+1)*num*ages)
	at := func(row, pair, age int) int { return ((row-body)*num+pair)*ages + age }
	rowCost := func(row, pair int) float64 {
		total := 0.0
		for col := 0; col <= o2.Cols; col++ { // (the last one the margins)
			ink := sol.pairs[pair].back
			if cols>>col&1 != 0 {
				ink = sol.pairs[pair].grid
			}
			total += sol.cell[row][col][ink]
		}
		return total
	}
	for pair, inks := range sol.pairs {
		for age := 0; age < ages; age++ {
			cost[at(body, pair, age)] = math.Inf(1)
		}
		start, age := 0.0, 0
		switch {
		case load:
			for row := from; row < body; row++ {
				for col := 0; col <= o2.Cols; col++ {
					start += sol.cell[row][col][inks.back]
				}
			}
		case first:
			age = ages - 1
		case inks == now:
			age = ages - 1
			if from < free { // (some rows yet before it may change)
				age = max(0, ages-(free-from))
			}
		case from < free:
			start = math.Inf(1)
		default:
			start = sol.inkPrice
		}
		cost[at(body, pair, age)] = start + rowCost(body, pair)
		came[at(body, pair, age)] = -1
	}
	for row := body + 1; row < to; row++ {
		change, by := math.Inf(1), -1
		for pair := range sol.pairs {
			if row > vdcRows-o2.AfterInk/2 { // (the picture's end is a change too)
				break
			}
			if val := cost[at(row-1, pair, ages-1)]; val < change {
				change, by = val, at(row-1, pair, ages-1)
			}
		}
		for pair := range sol.pairs {
			here := rowCost(row, pair)
			cost[at(row, pair, 0)], came[at(row, pair, 0)] = change+sol.inkPrice+here, int32(by)
			for age := 1; age < ages; age++ {
				from := at(row-1, pair, age-1)
				val := cost[from]
				if age == ages-1 && cost[at(row-1, pair, age)] < val {
					from = at(row-1, pair, age)
					val = cost[from]
				}
				cost[at(row, pair, age)], came[at(row, pair, age)] = val+here, int32(from)
			}
		}
	}
	end, least := -1, math.Inf(1)
	for idx := at(to-1, 0, 0); idx < at(to-1, 0, 0)+num*ages; idx++ {
		if cost[idx] < least {
			end, least = idx, cost[idx]
		}
	}
	if end < 0 { // (cannot be: keeping the colours is always allowed)
		return []vdcRun{{from, now}}, math.Inf(1), free
	}
	next := to - 1 - end%ages + ages
	var runs []vdcRun
	for idx, row := end, to-1; idx >= 0; idx, row = int(came[idx]), row-1 {
		pair := sol.pairs[idx/ages%num]
		if len(runs) > 0 && runs[0].pair == pair {
			runs[0].row = row
		} else {
			runs = append([]vdcRun{{row, pair}}, runs...)
		}
	}
	runs[0].row = from
	return runs, least, next
}

// vdcStep is a run as a band may be made of it.
type vdcStep struct {
	row            int
	pair           vdcPair
	load           bool
	useBack, useGr bool // whether anything shows the colour
	part           int
}

// vdcBands is the parts as the client is sent them. A change of a colour
// that nothing shows need not be made there, nor at all: the runs are tried
// as they are, with such a colour as it was, and with it the next one's
// already, and the fewest bands that are far enough apart are taken.
func vdcBands(parts []vdcPart) []o2.Band {
	var steps []vdcStep
	for num, part := range parts {
		for idx, run := range part.runs {
			load := part.load && idx == 0
			steps = append(steps, vdcStep{row: run.row, pair: run.pair, load: load, part: num,
				useBack: part.cols != 1<<o2.Cols-1 || load, useGr: part.cols != 0})
		}
	}
	kept := append([]vdcStep(nil), steps...)
	for num := 1; num < len(kept); num++ {
		if !kept[num].useBack {
			kept[num].pair.back = kept[num-1].pair.back
		}
		if !kept[num].useGr {
			kept[num].pair.grid = kept[num-1].pair.grid
		}
	}
	early := append([]vdcStep(nil), steps...)
	for num := len(early) - 2; num >= 0; num-- {
		if !early[num].useBack {
			early[num].pair.back = early[num+1].pair.back
		}
		if !early[num].useGr {
			early[num].pair.grid = early[num+1].pair.grid
		}
	}
	best := vdcMake(parts, steps)
	for _, other := range [][]vdcStep{kept, early} {
		if bands := vdcMake(parts, other); len(bands) < len(best) && vdcApart(bands) {
			best = bands
		}
	}
	return best
}

// vdcApart says whether the bands are as far apart as they must be, and the
// last from the picture's end.
func vdcApart(bands []o2.Band) bool {
	for num := 1; num < len(bands); num++ {
		need, next := o2.AfterInk, o2.PicH
		if bands[num].Load {
			need = o2.AfterGrd
		}
		if num+1 < len(bands) {
			next = bands[num+1].Row
		}
		if next-bands[num].Row < need {
			return false
		}
	}
	return true
}

func vdcMake(parts []vdcPart, steps []vdcStep) []o2.Band {
	var bands []o2.Band
	loadOf := make([]int, len(parts)) // the band whose load holds a part's pattern
	last := 0
	for num, one := range steps {
		if num == 0 || one.load || one.pair != steps[num-1].pair {
			if num == 0 || one.load {
				last = len(bands)
			}
			bands = append(bands, o2.Band{Row: 2 * one.row, Back: one.pair.back, Grid: one.pair.grid, Load: num == 0 || one.load})
		}
		if num == 0 || one.part != steps[num-1].part {
			loadOf[one.part] = last
		}
	}
	for num, part := range parts {
		for col := 0; col < o2.Cols; col++ {
			if part.cols>>col&1 != 0 {
				bands[loadOf[num]].Cols[col] |= 1 << (part.from / vdcBlock)
			}
		}
	}
	return bands
}

// ---- the characters ----

// vdcShape is a glyph, or the lower part of one, that a character may be.
type vdcShape struct {
	glyph, from uint8
	rows        [][2]int8 // each row's dots: the first and the one after the last
}

var vdcShapes = func() (out []vdcShape) {
	add := func(glyph uint8, froms ...uint8) {
		bits := o2.Glyph(glyph)
		for _, from := range froms {
			shape := vdcShape{glyph: glyph, from: from}
			for row := from; row < 7; row++ {
				one := [2]int8{8, 0}
				for dot := int8(0); dot < 8; dot++ {
					if bits[row]>>(7-dot)&1 != 0 {
						one[0], one[1] = min(one[0], dot), dot+1
					}
				}
				if one[0] == 8 {
					one[0] = 0
				}
				shape.rows = append(shape.rows, one)
			}
			out = append(out, shape)
		}
	}
	add(o2.GBlock, 0, 1, 2, 3, 4, 5, 6)
	add(o2.GTree, 0)
	add(o2.GRise, 0, 2, 4)
	add(o2.GFall, 0, 2, 4)
	add(o2.GDisc, 2)
	add(o2.GPeak, 3)
	return out
}()

// vdcGain is what a shape in an ink would save at every place: a cell of the
// picture for each row (two lines) and pixel.
type vdcGain struct {
	shape int
	ink   uint8
	save  []float64
	best  float64
	at    int
	stale bool
}

const (
	vdcAcross = o2.PicW - 7 // places across for a character
	vdcNever  = -1e9
)

// chars puts the characters down.
func (fit *vdcFit) chars() {
	fit.shown = append([]uint8(nil), fit.ground...)
	fit.now = make([]float64, len(fit.shown))
	fit.busy = make([]int16, len(fit.shown))
	for at, ink := range fit.shown {
		fit.now[at] = fit.price[ink][at]
	}
	if fit.kind != proto.SkMap { // the gauge's own characters stand here
		for row := o2.GaugeTop; row <= o2.GaugeEnd; row++ {
			for col := o2.GaugeLeft - 1; col < o2.GaugeLeft+9; col++ {
				fit.busy[row*o2.PicW+col]++
			}
		}
	}
	fit.quads, fit.ones = nil, nil
	used := [16]bool{}
	for _, class := range fit.class {
		ink := fit.want[class]
		used[ink] = true
		for also := range vdcAlso[class] {
			used[also] = used[also] || vdcAlso[class][also] > 0
		}
	}
	fit.gain = nil
	for ink := uint8(8); ink < 16; ink++ {
		if used[ink] {
			for shape := range vdcShapes {
				fit.gain = append(fit.gain, &vdcGain{shape: shape, ink: ink, save: make([]float64, vdcRows*vdcAcross)})
			}
		}
	}
	fit.measure(0, 0, o2.PicW, vdcRows)
	for num := 0; num < fit.caps.VdcQuads(); num++ {
		if !fit.putQuad() {
			break
		}
	}
	for num := 0; num < fit.caps.VdcSingles(fit.kind); num++ {
		if !fit.putOne() {
			break
		}
	}
	for again := 0; again < 2; again++ {
		for num := len(fit.quads); num > 0; num-- {
			first := fit.quads[0]
			fit.quads = fit.quads[1:]
			for _, ch := range first.At {
				fit.lift(ch)
			}
			fit.putQuad()
		}
		for num := len(fit.ones); num > 0; num-- {
			first := fit.ones[0]
			fit.ones = fit.ones[1:]
			fit.lift(first)
			fit.putOne()
		}
	}
}

// measure works out afresh what every shape saves at every place that
// touches the pixels from (left, top) wide by high (rows of two lines).
func (fit *vdcFit) measure(left, top, wide, high int) {
	rowFrom, rowTo := max(0, top-6), min(vdcRows, top+high)
	colFrom, colTo := max(0, left-7), min(vdcAcross, left+wide)
	var ink uint8 = 255
	sums := make([]float64, vdcRows*(o2.PicW+1))
	for _, gain := range fit.gain {
		if gain.ink != ink { // the savings along each row, added up
			ink = gain.ink
			for row := rowFrom; row < min(vdcRows, rowTo+6); row++ {
				run := 0.0
				for col := 0; col < o2.PicW; col++ {
					sums[row*(o2.PicW+1)+col] = run
					for line := 2 * row; line < 2*row+2; line++ {
						at := line*o2.PicW + col
						if fit.busy[at] != 0 {
							run += vdcNever
						} else {
							run += fit.now[at] - fit.price[ink][at]
						}
					}
				}
				sums[row*(o2.PicW+1)+o2.PicW] = run
			}
		}
		shape := &vdcShapes[gain.shape]
		if row, col := gain.at/vdcAcross, gain.at%vdcAcross; row >= rowFrom && row < rowTo && col >= colFrom && col < colTo {
			gain.stale = true // (its best place is among them)
		}
		for row := rowFrom; row < rowTo; row++ {
			for col := colFrom; col < colTo; col++ {
				if row+len(shape.rows) > vdcRows {
					gain.save[row*vdcAcross+col] = vdcNever
					continue
				}
				total := 0.0
				for down, dots := range shape.rows {
					base := (row+down)*(o2.PicW+1) + col
					total += sums[base+int(dots[1])] - sums[base+int(dots[0])]
					// (the whole cell must be clear of other characters)
					if sums[base+8]-sums[base] < vdcNever/2 {
						total = vdcNever
						break
					}
				}
				gain.save[row*vdcAcross+col] = total
				if total > gain.best {
					gain.best, gain.at = total, row*vdcAcross+col
				}
			}
		}
	}
}

func (fit *vdcFit) cells(ch o2.Char, step int16) (row int) {
	row = ch.Y / 2
	for line := ch.Y; line < ch.Y+ch.Lines(); line++ {
		for col := ch.X; col < ch.X+8; col++ {
			fit.busy[line*o2.PicW+col] += step
		}
	}
	return row
}

func (fit *vdcFit) put(ch o2.Char) {
	fit.cells(ch, 1)
	ch.Draw(fit.shown)
	fit.touch(ch)
}

func (fit *vdcFit) lift(ch o2.Char) {
	fit.cells(ch, -1)
	for line := ch.Y; line < ch.Y+ch.Lines(); line++ {
		copy(fit.shown[line*o2.PicW+ch.X:line*o2.PicW+ch.X+8], fit.ground[line*o2.PicW+ch.X:])
	}
	fit.touch(ch)
}

func (fit *vdcFit) touch(ch o2.Char) {
	for line := ch.Y; line < ch.Y+ch.Lines(); line++ {
		for at := line*o2.PicW + ch.X; at < line*o2.PicW+ch.X+8; at++ {
			fit.now[at] = fit.price[fit.shown[at]][at]
		}
	}
	fit.measure(ch.X, ch.Y/2, 8, ch.Lines()/2)
}

// putOne puts the single character down that saves the most.
func (fit *vdcFit) putOne() bool {
	var best *vdcGain
	for _, gain := range fit.gain {
		if gain.stale {
			gain.best, gain.at, gain.stale = vdcNever, 0, false
			for at, save := range gain.save {
				if save > gain.best {
					gain.best, gain.at = save, at
				}
			}
		}
		if best == nil || gain.best > best.best {
			best = gain
		}
	}
	if best == nil || best.best < vdcChar {
		return false
	}
	shape := vdcShapes[best.shape]
	ch := o2.Char{X: best.at % vdcAcross, Y: best.at / vdcAcross * 2, Glyph: shape.glyph, From: shape.from, Ink: best.ink}
	fit.put(ch)
	fit.ones = append(fit.ones, ch)
	return true
}

// putQuad puts the four characters of a quad down where they save the most.
// The chip draws all four as tall as the last, so they start in the same row
// of their glyphs.
func (fit *vdcFit) putQuad() bool {
	bestSave, bestAt, bestFrom := 2*vdcChar, -1, uint8(0)
	const blank = -1
	var pick [vdcRows * vdcAcross]int16
	var most [vdcRows * vdcAcross]float64
	var chosen [4]int16
	for _, from := range []uint8{0, 2, 4} {
		high := 7 - int(from)
		for at := range pick {
			pick[at], most[at] = blank, 0
		}
		any := false
		for num, gain := range fit.gain {
			if vdcShapes[gain.shape].from != from {
				continue
			}
			any = true
			for at, save := range gain.save {
				if save > most[at] {
					most[at], pick[at] = save, int16(num)
				} else if save < vdcNever/2 {
					most[at] = vdcNever // (another character is here: not even a blank)
				}
			}
		}
		if !any {
			continue
		}
		for row := 0; row+high <= vdcRows; row++ {
			for col := 0; col+48 < vdcAcross; col++ {
				at := row*vdcAcross + col
				total := most[at] + most[at+16] + most[at+32] + most[at+48]
				if total > bestSave {
					bestSave, bestAt, bestFrom = total, at, from
					chosen = [4]int16{pick[at], pick[at+16], pick[at+32], pick[at+48]}
				}
			}
		}
	}
	if bestAt < 0 {
		return false
	}
	qd := o2.Quad{X: bestAt % vdcAcross, Y: bestAt / vdcAcross * 2}
	for num := range qd.At {
		ch := o2.Char{X: qd.X + 16*num, Y: qd.Y, Glyph: o2.GBlank, From: bestFrom, Ink: 8}
		if chosen[num] != blank {
			gain := fit.gain[chosen[num]]
			ch.Glyph, ch.Ink = vdcShapes[gain.shape].glyph, gain.ink
		}
		qd.At[num] = ch
	}
	for _, ch := range qd.At {
		fit.put(ch)
	}
	fit.quads = append(fit.quads, qd)
	return true
}
