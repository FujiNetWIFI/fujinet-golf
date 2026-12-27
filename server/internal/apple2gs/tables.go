package apple2gs

import (
	"fujigolf/internal/ibmpc"
	"fujigolf/internal/proto"
)

// The client's tables: what NewShade, GolferPix and NewText make, in the
// form its 65816 code makes them again from (src/apple2gs/engine.s).

// Changing is the first of the slots a picture's palettes differ in, and
// how many: the ground's (or the sky's). The trees', after them, the
// client works out.
const (
	Changing = SkySlot
	Changes  = SkySlots
)

// GroundSteps is the ground's palettes, less one, with a sky and without.
var GroundSteps = [2]int{PicPals - SkyPals - 1, PicPals - 1}

// GroundPals is the ground's slots of each of its palettes, steps + 1 of
// them.
func GroundPals(steps int) (out [][Changes]RGB4) {
	for idx := 0; idx <= steps; idx++ {
		var pal Palette
		ground(&pal, idx*Unit/steps)
		out = append(out, [Changes]RGB4(pal[Changing:Changing+Changes]))
	}
	return out
}

// MapPal is the map's one palette.
func MapPal() Palette {
	return NewShade(-1, proto.SkMap).Pal[0]
}

// SkyPalettes is the sky's slots of its palettes.
func SkyPalettes() (out [SkyPals][Changes]RGB4) {
	for idx := range out {
		for slot := range out[idx] {
			out[idx][slot] = ramp(proto.CSky, (idx*(SkySlots-1)+slot)*Unit/(SkyShades-1))
		}
	}
	return out
}

// SkyLevels is how many steps a row can be down the sky (row * SkyLevels-1
// / (the horizon - 1)).
const SkyLevels = 4 * (SkyShades - 1)

// SkyLevel is the palette of a level on an even or an odd row, and its two
// pixels as a byte.
func SkyLevel(level, row int) (pal, pair uint8) {
	step, part := level>>2, level&3
	pal = uint8(min(step/(SkySlots-1), SkyPals-1))
	for odd := 0; odd < 2; odd++ {
		slot := step - int(pal)*(SkySlots-1)
		if part > skyOrder[odd][row&1] {
			slot++
		}
		pair = pair<<4 | uint8(SkySlot+slot)
	}
	return pal, pair
}

// Order is which of four lines take the next palette.
func Order() [4]int { return order }

// GolferRuns is a pose as the client keeps it (ibmpc.GolferRuns' form): a
// row is the x of its first pixel, a count of runs, the runs: code << 3 |
// length - 1; and the codes: each its two slots as a byte, the one where
// row + x is even high. Code 0 is clear.
func GolferRuns() (poses [ibmpc.Poses][]byte, codes []uint8) {
	codes = []uint8{0}
	code := func(pair uint8) uint8 {
		for idx, have := range codes[1:] {
			if have == pair {
				return uint8(idx + 1)
			}
		}
		codes = append(codes, pair)
		return uint8(len(codes) - 1)
	}
	for pose := range poses {
		val, his := GolferPix(pose)
		wear := golferWear(pose)
		for row := range val {
			first, last := -1, -1
			for col := range val[row] {
				if his[row][col] {
					if first < 0 {
						first = col
					}
					last = col
				}
			}
			if first < 0 {
				poses[pose] = append(poses[pose], 0, 0)
				continue
			}
			var runs []byte
			for col := first; col <= last; {
				at := func(col int) uint8 {
					if !his[row][col] {
						return 0
					}
					return code(wear[row][col])
				}
				cur, long := at(col), 1
				for col+long <= last && long < 8 && at(col+long) == cur {
					long++
				}
				runs = append(runs, cur<<3|uint8(long-1))
				col += long
			}
			poses[pose] = append(poses[pose], uint8(first), uint8(len(runs)))
			poses[pose] = append(poses[pose], runs...)
		}
	}
	return poses, codes
}

// golferWear is the pair of slots each of a pose's pixels is checked from.
func golferWear(pose int) (pair [ibmpc.GolferH][ibmpc.GolferW]uint8) {
	parts := ibmpc.Golfer(pose)
	tones, _ := ibmpc.Mode{Ver: ibmpc.VGA}.GolferPix(pose)
	for row := range pair {
		for col := range pair[row] {
			part := parts[row][col]
			if part == ibmpc.GClear {
				continue
			}
			two := Wear[part][golferTone(part, tones[row][col])]
			pair[row][col] = two[0]<<4 | two[1]
		}
	}
	return pair
}

// TextPals is the slots a text screen's palettes differ in.
var TextPals = [3]int{Paper, Bar, Band}

// Ends is a tree class's far and near colours, each a byte a gun.
func Ends(class uint8) (far, near [3]uint8) {
	from, upto := ibmpc.VGAEnds(class)
	for gun := range far {
		far[gun], near[gun] = uint8(from>>(16-8*gun)), uint8(upto>>(16-8*gun))
	}
	return far, near
}

// Where in bank 1 the client makes the grain, and how long a row of it is:
// a row's 160 bytes from any of 32 places.
const (
	PatBase = 0x0800
	PatLen  = 192
)
