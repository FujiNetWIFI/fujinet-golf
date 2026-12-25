package astro

import "math"

// Palette is the Astrocade's 256 colours as MAME shows them (and the
// FujiNet Go desktop, whose core is MAME's): a colour byte is a hue in its
// high five bits and one of eight luminances in its low three. Hue 0 is the
// greys; the other 31 go round the colour circle.
var Palette = func() (all [256]uint32) {
	for value := range all {
		all[value] = paletteRGB(value)
	}
	return all
}()

func paletteRGB(value int) uint32 {
	hue, luma := value>>3, 2*(value&7)
	angle := float64(hue) / 32 * 2 * math.Pi
	var redDiff, blueDiff float32
	if hue != 0 {
		redDiff, blueDiff = float32(0.75*math.Sin(angle)), float32(1.15*math.Cos(angle))
	}
	level := float32(luma) / 15
	clamp := func(v float32) uint32 {
		n := int(v * 255)
		return uint32(max(0, min(255, n)))
	}
	red := clamp(redDiff + level)
	green := clamp((level - 0.299*(redDiff+level) - 0.114*(blueDiff+level)) / 0.587)
	blue := clamp(blueDiff + level)
	return red<<16 | green<<8 | blue
}

// Lab is a colour in OKLab: L the lightness, A and B the two colour axes.
// Distances in it are close to how different two colours look.
type Lab struct{ L, A, B float64 }

// ToLab converts 8-bit sRGB.
func ToLab(rgb uint32) Lab {
	lin := func(v uint32) float64 {
		c := float64(v&255) / 255
		if c <= 0.04045 {
			return c / 12.92
		}
		return math.Pow((c+0.055)/1.055, 2.4)
	}
	red, green, blue := lin(rgb>>16), lin(rgb>>8), lin(rgb)
	long := math.Cbrt(0.4122214708*red + 0.5363325363*green + 0.0514459929*blue)
	mid := math.Cbrt(0.2119034982*red + 0.6806995451*green + 0.1073969566*blue)
	short := math.Cbrt(0.0883024619*red + 0.2817188376*green + 0.6299787005*blue)
	return Lab{
		L: 0.2104542553*long + 0.7936177850*mid - 0.0040720468*short,
		A: 1.9779984951*long - 2.4285922050*mid + 0.4505937099*short,
		B: 0.0259040371*long + 0.7827717662*mid - 0.8086757660*short,
	}
}

// Diff is how different two colours look, in hundredths of OKLab's unit:
// about 2 is the least anyone sees side by side.
func Diff(one, two Lab) float64 {
	return 100 * math.Sqrt((one.L-two.L)*(one.L-two.L)+(one.A-two.A)*(one.A-two.A)+(one.B-two.B)*(one.B-two.B))
}

var paletteLab = func() (all [256]Lab) {
	for value, rgb := range Palette {
		all[value] = ToLab(rgb)
	}
	return all
}()

// Nearest is the palette's colour that looks most like rgb.
func Nearest(rgb uint32) uint8 {
	want := ToLab(rgb)
	best, least := 0, math.MaxFloat64
	for value := range paletteLab {
		if diff := Diff(want, paletteLab[value]); diff < least {
			best, least = value, diff
		}
	}
	return uint8(best)
}
