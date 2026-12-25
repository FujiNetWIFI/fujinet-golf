package o2

// The swing gauge stands upright at the picture's left, made of the
// characters a view leaves free, one over another: a red one over 100%,
// green ones from the line up to it, a blue one under the line. The red and
// the blue are always whole. A green one is whole when the gauge is filled
// past it, cut to the level when the level is in it, and until then only a
// dash that marks a power.
//
// While the gauge shows, the grid's first column is off beside it, so that
// it stands on the background, which is always one of the dim colours.
//
// The gauge itself is every client's (src/tms9918/view.h): GaugeFull from
// the line to 100%, GaugeMax to its top, GaugeLow under the line. Here a
// step of it is two lines.
const (
	GaugeFull = 90
	GaugeMax  = 99
	GaugeLow  = 30

	GaugeGreens = 3 // the green characters
	GaugeChars  = 12 - MaxSingles
	GaugeLeft   = 4  // the picture's column it begins in
	GaugeLine   = 96 // the picture's row the line is on

	charLines  = 14
	gaugeBody  = GaugeGreens * charLines
	gaugeOver  = 6 // lines of red
	gaugeUnder = charLines

	GaugeTop = GaugeLine - gaugeBody - gaugeOver // the gauge's first row
	GaugeEnd = GaugeLine + gaugeUnder - 1        // ...and its last
)

// The gauge must fit in what the views leave it.
var _ = [1]struct{}{}[GaugeChars-GaugeGreens-2]

// GaugeRow is the picture's row a height of the gauge is drawn on: heights
// over the line (to GaugeMax), or under it (negative, to -GaugeLow).
func GaugeRow(height int) int {
	switch {
	case height > GaugeFull:
		return GaugeLine - gaugeBody - (min(height, GaugeMax)-GaugeFull)*gaugeOver/(GaugeMax-GaugeFull)
	case height >= 0:
		return GaugeLine - (height*gaugeBody+GaugeFull/2)/GaugeFull
	}
	return GaugeLine + (min(-height, GaugeLow)*gaugeUnder+GaugeLow/2)/GaugeLow
}

// GaugeTicks is the height of the dash each green character is until it is
// filled: 5%, 25% and 70% of the power (90 times the square root).
var GaugeTicks = [GaugeGreens]int{20, 45, 75}

// Gauge is the gauge's characters filled to level, from the bottom up: the
// blue, the greens, the red.
func Gauge(level int) [GaugeChars]Char {
	var out [GaugeChars]Char
	out[0] = Char{X: GaugeLeft, Y: GaugeLine, Glyph: GBlock, Ink: Blue}
	top := GaugeRow(min(max(level, 0), GaugeFull)) &^ 1
	for num := 0; num < GaugeGreens; num++ {
		foot := GaugeLine - num*charLines // the row under it
		ch := Char{X: GaugeLeft, Glyph: GDash, From: 3, Ink: Green}
		if top < foot {
			head := max(top, foot-charLines)
			ch.Glyph, ch.From, ch.Y = GBlock, uint8(7-(foot-head)/2), head
		} else {
			ch.Y = max(GaugeRow(GaugeTicks[num])&^1, foot-charLines)
			ch.From = uint8(max(3, 7-(foot-ch.Y)/2)) // (its dash is the first row it shows)
			if ch.From > 3 {
				ch.From, ch.Y = 3, foot-8
			}
		}
		out[1+num] = ch
	}
	out[GaugeChars-1] = Char{X: GaugeLeft, Y: GaugeTop, Glyph: GBlock, From: 7 - gaugeOver/2, Ink: Red}
	return out
}

// Gutter is the picture's bands with the grid's first column off where the
// gauge stands.
func Gutter(bands []Band) []Band {
	out := append([]Band(nil), bands...)
	for num := range out {
		out[num].Cols[0] &^= GutterBits
	}
	return out
}

// GutterBits is the grid's rows the gauge stands in.
const GutterBits = 1<<(GaugeEnd/GridH+1) - 1<<(GaugeTop/GridH)
