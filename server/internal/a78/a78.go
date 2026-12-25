// Package a78 is the Atari 7800 client's screen, kept where the server's
// tools can use it: each class's colors, what stands and moves on the
// picture, the swing gauge, the golfer and the words. refview's pictures
// are drawn with it and the client's tables are written from it, so
// the reference and the machine show the same.
//
// The picture is MARIA's 160B: 160 by 144, four bits a pixel, eight colors
// and the background, in zones of eight lines whose colors an interrupt may
// change. What moves is objects of the same mode in the other four
// palettes' twelve colors. The words are 320A.
package a78

import (
	"image"
	"image/color"

	"fujigolf/internal/proto"
)

// The screen: a row of words, the picture, six rows of words.
const (
	Wide    = 320 // the words' dots; a pixel of the picture is two
	High    = 204
	PicW    = 160
	PicH    = 144
	PicY    = 8
	Zone    = 8
	Zones   = PicH / Zone
	HudTop  = PicY + PicH + 4 // the first line of words under the picture
	HudRows = 6
	Budget  = 426 // the cycles MARIA may take in a line
	Writes  = 3   // the colors an interrupt may change between two zones
)

// The picture's colors: Back is the background's, the others are colors 1 and
// 3 of palettes 0 to 3 (whose color 2 is the words').
const (
	Back = iota
	Sky
	Rough
	Fairway
	Green
	Sand
	Water
	Leaf
	Trunk
	Inks
)

// Ink is each class's color.
var Ink = [proto.NClasses]uint8{
	proto.CSky: Sky, proto.CRough: Rough, proto.CFairway: Fairway, proto.CGreen: Green, proto.CSand: Sand,
	proto.CWater: Water, proto.CLeaf: Leaf, proto.CDark: Back, proto.CTrunk: Trunk, proto.CCup: Back,
}

// flat is the colors with no shading, MARIA's numbers: a putt's and the
// map's.
var flat = [Inks]uint8{
	Back: 0x00, Sky: 0x9B, Rough: 0xC3, Fairway: 0xD7, Green: 0xDB, Sand: 0x1D, Water: 0x84, Leaf: 0xC1, Trunk: 0xF4,
}

// Steps is where a view's colors change, from that zone on: the sky and the
// ground are graded.
type Step struct{ Zone, Ink, Color uint8 }

var Steps = []Step{
	{0, Sky, 0x96}, {1, Sky, 0x97}, {2, Sky, 0x98}, {3, Sky, 0x99}, {4, Sky, 0x9A}, {5, Sky, 0x9C},
	{6, Rough, 0xC5}, {7, Fairway, 0xD9}, {8, Water, 0x86},
	{9, Rough, 0xC4}, {10, Fairway, 0xD8}, {11, Water, 0x85}, {11, Sand, 0x1D},
	{12, Rough, 0xC3}, {13, Fairway, 0xD7}, {14, Water, 0x84}, {14, Sand, 0x1C},
	{15, Rough, 0xC2}, {17, Fairway, 0xD6},
}

// Palette is the colors of each zone. Those of the first zones a
// color has not reached yet are its first ones.
func Palette(kind int) (out [Zones][Inks]uint8) {
	now := flat
	if kind == proto.SkView {
		for idx := len(Steps) - 1; idx >= 0; idx-- {
			now[Steps[idx].Ink] = Steps[idx].Color
		}
	}
	for zone := range out {
		if kind == proto.SkView {
			for _, chg := range Steps {
				if int(chg.Zone) == zone {
					now[chg.Ink] = chg.Color
				}
			}
		}
		out[zone] = now
	}
	return
}

// The objects' twelve colors, palettes 4 to 7.
const (
	Clear = iota
	White
	Black
	Red
	Lime
	Blue
	Skin
	SkinDim
	Shirt // the color of whose shot it is
	ShirtDim
	Navy
	Grey
	NavyDim
)

var Front = [13]uint8{
	White: 0x0F, Black: 0x00, Red: 0x45, Lime: 0xC9, Blue: 0x87, Skin: 0x2B, SkinDim: 0x27,
	Navy: 0x73, NavyDim: 0x71, Grey: 0x0A,
}

// Shirts is each seat's two colors: his shirt, and the shade on it.
var Shirts = [8][2]uint8{
	{0x45, 0x42}, {0x86, 0x83}, {0x1D, 0x19}, {0x58, 0x55}, {0xAB, 0xA7}, {0x29, 0x26}, {0x0F, 0x0B}, {0x4C, 0x49},
}

// An Object is some bytes of a line, two pixels each, on lines from Y down.
type Object struct {
	X, Y int // the picture's
	Art  [][]uint8
	Pin  bool // its pole is a strip a zone, one byte wide
}

// Screen is what the set shows.
type Screen struct {
	Dots    [High][Wide]uint8 // MARIA's color
	Objects []Object          // the last in front
	Seat    int
}

func NewScreen() *Screen { return &Screen{} }

// Picture puts a decoded scene on the screen.
func (scr *Screen) Picture(kind int, pix []uint8) {
	pal := Palette(kind)
	for idx, class := range pix {
		row, col := idx/PicW, idx%PicW
		shown := pal[row/Zone][Ink[class]]
		scr.Dots[PicY+row][col*2], scr.Dots[PicY+row][col*2+1] = shown, shown
	}
}

// Cost is the most cycles MARIA takes in one of the picture's lines: the
// line's start, the picture's three headers and eighty bytes, the zone's end
// with an interrupt, and what stands in the zone at its widest.
func (scr *Screen) Cost() (most int) {
	for _, spent := range scr.Spent() {
		most = max(most, Bare+spent)
	}
	return
}

// Bare is a line of the picture with nothing on it.
const Bare = 16 + 10 + 8 + 8 + PicW/2*3 + 6 + 17

// Spent is the cycles a zone's objects take, as the client counts them
// (src/atari7800/spr.s): a header 8, and 3 a byte. A tall object is cut in
// strips of eight lines, so two may reach into a zone, but no line has both.
func (scr *Screen) Spent() (out [Zones]int) {
	for _, obj := range scr.Objects {
		wide := 0
		for _, line := range obj.Art {
			wide = max(wide, (len(line)+1)/2)
		}
		if obj.Pin && len(obj.Art) >= Zone {
			last := obj.Y + len(obj.Art) - 1
			for zone := max(0, (obj.Y+80)/Zone-10+1); zone <= min(last/Zone, Zones-1); zone++ {
				out[zone] += 8 + 3
			}
			obj.Art = obj.Art[:Zone]
		}
		for zone := range out {
			heads := 0
			for from := 0; from < len(obj.Art); from += Zone {
				top := obj.Y + from
				if top < zone*Zone+Zone && top+Zone > zone*Zone {
					heads++
				}
			}
			if heads > 0 {
				out[zone] += 8*heads + 3*wide
			}
		}
	}
	return
}

// Show is the colors of the whole screen, the objects on it.
func (scr *Screen) Show() [High][Wide]uint8 {
	out := scr.Dots
	front := Front
	front[Shirt], front[ShirtDim] = Shirts[scr.Seat&7][0], Shirts[scr.Seat&7][1]
	for _, obj := range scr.Objects {
		for down, line := range obj.Art {
			for over, ink := range line {
				row, col := obj.Y+down, obj.X+over
				if ink != Clear && row >= 0 && row < PicH && col >= 0 && col < PicW {
					out[PicY+row][col*2], out[PicY+row][col*2+1] = front[ink], front[ink]
				}
			}
		}
	}
	return out
}

// Color is one of MARIA's as an NTSC set shows it.
func Color(num uint8) color.RGBA {
	val := ntsc[num]
	return color.RGBA{uint8(val >> 16), uint8(val >> 8), uint8(val), 255}
}

// Image is lines first to last as a television shows them, a line `tall`
// high: a pixel of the picture is 109/64 as wide as a line.
func (scr *Screen) Image(first, last, tall int) *image.RGBA {
	shown := scr.Show()
	wide := PicW * tall * 109 / 64
	img := image.NewRGBA(image.Rect(0, 0, wide, (last-first+1)*tall))
	for row := 0; row < img.Rect.Dy(); row++ {
		for col := 0; col < wide; col++ {
			img.SetRGBA(col, row, Color(shown[first+row/tall][col*Wide/wide]))
		}
	}
	return img
}
