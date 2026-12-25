package a78

// What the client is given of the model, in MARIA's own numbers
// (server/cmd/a78gen writes it, src/atari7800 uses it).

import "fujigolf/internal/proto"

// Slot is a color's number in a byte of 160B: its palette, then 1 to 3. The
// picture has colors 1 and 3 of palettes 0 to 3, the words color 2 of each,
// the objects all of palettes 4 to 7 (their half's 0 to 3 in a byte).
func PicSlot(ink uint8) uint8 {
	if ink == Back {
		return 0
	}
	return (ink-1)*2 + 1
}

func ThingSlot(ink uint8) uint8 {
	if ink == Clear {
		return 0
	}
	return (ink-1)/3<<2 | ((ink-1)%3 + 1)
}

// Pair is a byte of two pixels.
func Pair(left, right uint8) uint8 {
	return left&3<<6 | right&3<<4 | left>>2<<2 | right>>2
}

// Hue is a color as a console shows it: a PAL one's hues are one on.
func Hue(color uint8, pal bool) uint8 {
	switch {
	case !pal || color < 0x10:
		return color
	case color >= 0xF0: // (the last is the first again, which is PAL's second)
		return color - 0xD0
	}
	return color + 0x10
}

// WordInk is color 2 of palettes 0 to 3: the rows of words' four inks.
var WordInk = [4]uint8{0x0F, 0x1D, 0xAC, 0xC9}

// Regs is MARIA's 24 colors as a picture of that kind begins, palette 0's
// three first, shirts and all.
func Regs(kind, seat int, pal bool) (out [24]uint8) {
	top := Palette(kind)[0]
	for ink := uint8(1); ink < Inks; ink++ {
		slot := PicSlot(ink)
		out[slot>>2*3+slot&3-1] = Hue(top[ink], pal)
	}
	for num, ink := range WordInk {
		out[num*3+1] = Hue(ink, pal)
	}
	front := Front
	front[Shirt], front[ShirtDim] = Shirts[seat][0], Shirts[seat][1]
	for ink := 1; ink < len(front); ink++ {
		out[12+ink-1] = Hue(front[ink], pal)
	}
	return
}

// Writes is what the interrupts between a view's zones store.
type Write struct {
	Zone int
	Reg  uint8 // MARIA's register
	Ink  uint8
}

func Changes() (out []Write) {
	for _, step := range Steps {
		if step.Zone == 0 || Palette(proto.SkView)[step.Zone][step.Ink] == Palette(proto.SkView)[step.Zone-1][step.Ink] {
			continue
		}
		slot := PicSlot(step.Ink)
		out = append(out, Write{int(step.Zone), 0x20 + slot>>2*4 + slot&3, step.Ink})
	}
	return
}

// Strips packs the things' art, eight lines high, a byte column after
// another: 256 columns at most.
type Strips struct {
	Cols [][Zone]uint8 // line 0 the top
	Man  int           // each pose's five strips of eight columns
	Ball [3]Strip
	Shad [3]Strip
	Aim  Strip
	Mark Strip
	Pole Strip
	Pins []Strip // 2 to 7 rows high whole, then by the flag's size, 2 to 6
}

type Strip struct{ Col, Wide int }

func (strips *Strips) add(art [][]uint8) Strip {
	wide := 0
	for _, line := range art {
		wide = max(wide, (len(line)+1)/2)
	}
	out := Strip{len(strips.Cols), wide}
	for col := 0; col < wide; col++ {
		var data [Zone]uint8
		for row, line := range art {
			var two [2]uint8
			for side := range two {
				if col*2+side < len(line) {
					two[side] = ThingSlot(line[col*2+side])
				}
			}
			data[row] = Pair(two[0], two[1])
		}
		strips.Cols = append(strips.Cols, data)
	}
	return out
}

// PinArt says which of Pins a pin so high has.
func PinArt(high int) int {
	if high < 8 {
		return max(high, 2) - 2
	}
	return 6 + min(6, max(2, high/3)) - 2
}

func MakeStrips() *Strips {
	strips := &Strips{}
	for pose := 0; pose < GolferPoses; pose++ {
		fig := Pose(pose)
		for from := 0; from < GolferH; from += Zone {
			var art [][]uint8
			for row := from; row < from+Zone; row++ {
				art = append(art, fig[row][:])
			}
			strips.add(art)
		}
	}
	for size := range strips.Ball {
		strips.Ball[size] = strips.add(balls[size])
		strips.Shad[size] = strips.add(shades[size])
	}
	strips.Aim, strips.Mark = strips.add(aimArt), strips.add(markArt)
	var pole [][]uint8
	for row := 0; row < Zone; row++ {
		pole = append(pole, []uint8{White, Black})
	}
	strips.Pole = strips.add(pole)
	for _, high := range []int{2, 3, 4, 5, 6, 7, 8, 9, 12, 15, 18} {
		scr := NewScreen()
		scr.Pin(0, 100, high)
		strips.Pins = append(strips.Pins, strips.add(scr.Objects[0].Art[:min(high, Zone)]))
	}
	return strips
}

// GaugeKinds is the gauge's different rows as three bytes each, and which of
// them each of its rows is (the top first), empty and filled.
func GaugeKinds() (kinds [][3]uint8, empty, full []uint8) {
	find := func(row []uint8) uint8 {
		var data [3]uint8
		for col := range data {
			data[col] = Pair(ThingSlot(row[col*2]), ThingSlot(row[col*2+1]))
		}
		for num, kind := range kinds {
			if kind == data {
				return uint8(num)
			}
		}
		kinds = append(kinds, data)
		return uint8(len(kinds) - 1)
	}
	for rise := GaugeMax; rise >= -GaugeLow; rise-- {
		empty = append(empty, find(GaugeRow(rise, 0)))
		full = append(full, find(GaugeRow(rise, GaugeMax)))
	}
	return
}
