package project

import (
	"sort"

	"fujigolf/internal/proto"
)

// The tile family (the NES): the picture is a bitmap of two bits a pixel,
// and each block of CellW x CellH pixels takes its colours from one of a few
// palettes of three classes. A fourth class, the shared one, is in every
// palette. The server chooses the shared class, the palettes and each
// block's palette for every picture.

// TileInks is a palette's own classes: a pixel's slot 1 to 3 (0: the shared one).
const TileInks = 3

// Tiles is what a tile picture is drawn in.
type Tiles struct {
	Shared   uint8
	Palettes [][TileInks]uint8
	Pick     []uint8 // a palette a block, row by row
}

// Class is what a slot of a block shows.
func (ts *Tiles) Class(block int, slot uint8) uint8 {
	if slot == 0 {
		return ts.Shared
	}
	return ts.Palettes[ts.Pick[block]][slot-1]
}

func (c Caps) Palettes() int { return c.P3 }

// amiss is how wrong class c looks in a palette that holds the classes of
// kept: 0 when it is one of them, more the farther its stand-in is.
func amiss(c uint8, kept int) float64 {
	if kept&(1<<c) != 0 {
		return 0
	}
	for rank, sub := range near[c] {
		if kept&(1<<sub) != 0 {
			return 0.5 + 0.35*float64(rank)
		}
	}
	return 2.5
}

func (f *Fitted) fitTiles() {
	cw, ch := f.Caps.CellW(), f.Caps.CellH()
	across, down := f.W/cw, f.H/ch
	blocks := across * down
	// the cup is black, and so is the dark: where the dark is what every
	// palette shares, the cup is drawn as it
	if f.Caps.Fg == 1<<proto.CDark {
		for idx, class := range f.Pix {
			if class == proto.CCup {
				f.Pix[idx] = proto.CDark
			}
		}
	}
	count := make([][proto.NClasses]int, blocks)
	var total [proto.NClasses]int
	for idx, class := range f.Pix {
		count[idx/f.W/ch*across+idx%f.W/cw][class]++
		total[class]++
	}
	// a green, a bunker or a pond that is small in the picture counts for
	// more a pixel: it is what the golfer looks for
	heft := weight
	for _, class := range []uint8{proto.CGreen, proto.CSand, proto.CWater} {
		if total[class] > 0 {
			heft[class] *= 1 + min(12, 1500/float64(total[class]))
		}
	}
	var seen []uint8
	for class, num := range total {
		if num > 0 {
			seen = append(seen, uint8(class))
		}
	}
	best := -1.0
	var out Tiles
	for shared := uint8(0); shared < proto.NClasses; shared++ {
		if f.Caps.Fg != 0 && f.Caps.Fg&(1<<shared) == 0 || f.Caps.Fg == 0 && total[shared] == 0 {
			continue
		}
		sets, cost := tileSets(seen, shared, count, &heft)
		picks, loss := tileSearch(cost, blocks, f.Caps.Palettes())
		if best >= 0 && loss >= best {
			continue
		}
		best = loss
		out = Tiles{Shared: shared, Pick: make([]uint8, blocks)}
		for _, pick := range picks {
			out.Palettes = append(out.Palettes, sets[pick])
		}
		for block := range out.Pick {
			for num, pick := range picks {
				if cost[pick][block] < cost[picks[out.Pick[block]]][block] {
					out.Pick[block] = uint8(num)
				}
			}
		}
	}
	out.align(total)
	out.calm(count, &heft)
	f.Tiles = &out
	f.Slot = make([]uint8, len(f.Pix))
	for idx, class := range f.Pix {
		block := idx/f.W/ch*across + idx%f.W/cw
		inks := out.Palettes[out.Pick[block]]
		kept := 1 << out.Shared
		for _, ink := range inks {
			kept |= 1 << ink
		}
		class = stand(class, kept, &count[block])
		f.Pix[idx] = class
		if class != out.Shared {
			for slot, ink := range inks {
				if ink == class {
					f.Slot[idx] = uint8(slot + 1)
					break
				}
			}
		}
	}
}

// tileSets is every palette there could be, of the classes seen, and what
// each block would lose in each.
func tileSets(seen []uint8, shared uint8, count [][proto.NClasses]int, heft *[proto.NClasses]float64) (sets [][TileInks]uint8, cost [][]float64) {
	var own []uint8
	for _, class := range seen {
		if class != shared {
			own = append(own, class)
		}
	}
	for len(own) < TileInks { // (a picture of next to nothing)
		own = append(own, shared)
	}
	for one := range own {
		for two := one + 1; two < len(own); two++ {
			for three := two + 1; three < len(own); three++ {
				set := [TileInks]uint8{own[one], own[two], own[three]}
				kept := 1<<shared | 1<<set[0] | 1<<set[1] | 1<<set[2]
				var each [proto.NClasses]float64
				for class := range each {
					each[class] = heft[class] * amiss(uint8(class), kept)
				}
				line := make([]float64, len(count))
				for block := range count {
					for class, num := range count[block] {
						line[block] += float64(num) * each[class]
					}
				}
				sets, cost = append(sets, set), append(cost, line)
			}
		}
	}
	return
}

// tileSearch picks the few palettes that lose least: one after another, each
// the best with those before it, then any one or two of them changed for
// others as long as that helps.
func tileSearch(cost [][]float64, blocks, most int) ([]int, float64) {
	low := func(but ...int) func(picks []int) []float64 {
		return func(picks []int) []float64 {
			line := make([]float64, blocks)
			for block := range line {
				line[block] = 1e12
				for num, pick := range picks {
					skip := false
					for _, one := range but {
						skip = skip || one == num
					}
					if !skip {
						line[block] = min(line[block], cost[pick][block])
					}
				}
			}
			return line
		}
	}
	with := func(line []float64, picks ...int) (sum float64) {
		for block, least := range line {
			for _, pick := range picks {
				least = min(least, cost[pick][block])
			}
			sum += least
		}
		return
	}
	var picks []int
	best := 1e18
	for len(picks) < most {
		line, add := low()(picks), 0
		best = 1e18
		for pick := range cost {
			if sum := with(line, pick); sum < best {
				best, add = sum, pick
			}
		}
		picks = append(picks, add)
	}
	for better := true; better && best > 0; {
		better = false
		for one := 0; one < most; one++ {
			for two := one + 1; two < most; two++ {
				line := low(one, two)(picks)
				for left := range cost {
					half := make([]float64, blocks)
					for block := range half {
						half[block] = min(line[block], cost[left][block])
					}
					for right := left; right < len(cost); right++ {
						if sum := with(half, right); sum < best-1e-6 {
							best, better = sum, true
							picks[one], picks[two] = left, right
						}
					}
				}
			}
		}
	}
	return picks, best
}

// align orders each palette's classes so that a class has the same slot in
// all of them wherever it can: the rows' runs then go on from block to block.
func (ts *Tiles) align(total [proto.NClasses]int) {
	orders := [][3]int{{0, 1, 2}, {0, 2, 1}, {1, 0, 2}, {1, 2, 0}, {2, 0, 1}, {2, 1, 0}}
	for pass := 0; pass < 3; pass++ {
		for num := range ts.Palettes {
			was, best := ts.Palettes[num], -1
			for _, order := range orders {
				try := [3]uint8{was[order[0]], was[order[1]], was[order[2]]}
				score := 0
				for other, inks := range ts.Palettes {
					for slot := range try {
						if other != num && inks[slot] == try[slot] {
							score += total[try[slot]]
						}
					}
				}
				if score > best {
					best, ts.Palettes[num] = score, try
				}
			}
		}
	}
}

// calm gives a block that several palettes show as well the one the block
// before it has, else the one used most.
func (ts *Tiles) calm(count [][proto.NClasses]int, heft *[proto.NClasses]float64) {
	var used [16]int
	for _, pick := range ts.Pick {
		used[pick]++
	}
	loss := func(block, num int) (sum float64) {
		kept := 1 << ts.Shared
		for _, ink := range ts.Palettes[num] {
			kept |= 1 << ink
		}
		for class, many := range count[block] {
			if many > 0 {
				sum += float64(many) * heft[class] * amiss(uint8(class), kept)
			}
		}
		return
	}
	order := make([]int, len(ts.Palettes))
	for num := range order {
		order[num] = num
	}
	sort.SliceStable(order, func(one, two int) bool { return used[order[one]] > used[order[two]] })
	for block := range ts.Pick {
		now := loss(block, int(ts.Pick[block]))
		if block > 0 && loss(block, int(ts.Pick[block-1])) <= now {
			ts.Pick[block] = ts.Pick[block-1]
			continue
		}
		for _, num := range order {
			if loss(block, num) <= now {
				ts.Pick[block] = uint8(num)
				break
			}
		}
	}
}
