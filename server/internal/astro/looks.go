package astro

import (
	"math"

	"fujigolf/internal/proto"
)

// The client's colours: each class's ramp of the 256, made from VGA's
// (Target). A class keeps one hue of a few chosen for it, so that no two
// classes come out the same colour, and its ramp is that hue's
// luminances. (Two other ways were tried and shown beside this one: the
// one hue nearest a class's whole ramp, which put the rough, the leaves
// and the pines all on teal; and the nearest colour at every step,
// whatever its hue, which made the far ground grey, for the palette has
// no pale colour that is not one.)
var Client = makeLook("apart", math.Inf(1), &apartHues)

// The hues a class may take: the greens go round
// from the yellow side (the green itself) through the rough and the
// fairway to the blue side (the trees), the sand is the lightest of the
// oranges (there is no pale colour that is not a grey), the water stands
// off the sky.
var apartHues = [proto.NClasses][]int{
	proto.CSky: {30}, proto.CRough: {17, 18}, proto.CFairway: {19, 20, 21}, proto.CGreen: {16},
	proto.CSand: {11, 12, 13}, proto.CWater: {27, 28}, proto.CLeaf: {22, 23}, proto.CDark: {24, 25},
	proto.CTrunk: {13, 14},
}

// makeLook chooses every class's ramp: for each, the path through the
// palette, a colour a step, that is nearest VGA's ramp in all, where a
// change of hue between two steps costs `turn`, luminance never goes back
// on itself, and (hues not nil) only a class's own hues are used.
func makeLook(name string, turn float64, hues *[proto.NClasses][]int) *Look {
	lk := &Look{Name: name}
	for class := uint8(0); class < proto.NClasses; class++ {
		if shadeKind[class] == shadeFlat {
			continue // (the cup: black)
		}
		var own []int
		if hues != nil {
			own = hues[class]
		}
		lk.Ramp[class] = rampFor(class, turn, own)
	}
	lk.Flag = 0x4B
	// the Intellivision's seats: red, yellow, blue, light blue, orange,
	// purple, cyan, pink
	lk.Seat = [proto.Seats]uint8{0x53, 0x7E, 0xEA, 0xFE, 0x65, 0x2B, 0xD6, 0x45}
	lk.Zone = [3]uint8{0x52, 0xAC, 0xEC}
	lk.index()
	return lk
}

func rampFor(class uint8, turn float64, hues []int) [Steps]uint8 {
	allowed := func(colour int) bool {
		if hues == nil {
			return true
		}
		for _, hue := range hues {
			if colour>>3 == hue {
				return true
			}
		}
		return false
	}
	var want [Steps]Lab
	for step := range want {
		want[step] = ToLab(Target(class, step))
	}
	// lighter or darker down the ramp
	rising := want[Steps-1].L > want[0].L
	const none = math.MaxFloat64
	var cost [Steps][256]float64
	var from [Steps][256]int
	for step := 0; step < Steps; step++ {
		for colour := 0; colour < 256; colour++ {
			if !allowed(colour) {
				cost[step][colour] = none
				continue
			}
			here := Diff(want[step], paletteLab[colour])
			if step == 0 {
				cost[0][colour] = here
				continue
			}
			best, at := none, -1
			for prev := 0; prev < 256; prev++ {
				if cost[step-1][prev] == none {
					continue
				}
				// luminance goes one way
				if rising && paletteLab[colour].L < paletteLab[prev].L-1e-9 || !rising && paletteLab[colour].L > paletteLab[prev].L+1e-9 {
					continue
				}
				val := cost[step-1][prev]
				if prev>>3 != colour>>3 {
					if math.IsInf(turn, 1) {
						continue
					}
					val += turn
				}
				if val < best {
					best, at = val, prev
				}
			}
			if at < 0 {
				cost[step][colour] = none
				continue
			}
			cost[step][colour], from[step][colour] = best+here, at
		}
	}
	end, least := 0, none
	for colour, val := range cost[Steps-1] {
		if val < least {
			end, least = colour, val
		}
	}
	var ramp [Steps]uint8
	for step := Steps - 1; step >= 0; step-- {
		ramp[step] = uint8(end)
		end = from[step][end]
	}
	return ramp
}
