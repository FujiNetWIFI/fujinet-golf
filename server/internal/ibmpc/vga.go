package ibmpc

import "fujigolf/internal/proto"

// Mode 13h: a pixel is a byte, and the DAC has 256 colours of 64 levels a
// gun. The server sends classes; the shading is the client's. The sky is a
// ramp from the top of the picture down to the horizon. The ground's
// classes are each a ramp from the horizon, hazy, to the bottom row, full
// colour; the trees' (which stand up, so their rows are not distances) run
// down the whole picture. Two pixels side by side may be a step apart, so
// a ramp of n colours shows 4n levels; and the grass, the sand, the water
// and the leaves have a grain, a few pixels two steps on. The map is flat:
// one step of each ramp, the grain kept.
const (
	SkyBase   = 16  // the sky's ramp, from the top of the sky to the horizon
	SkyShades = 32  // ...its colours
	RampBase  = 64  // a ramp a class, RampLen colours each: far to near
	RampLen   = 16  // (the last two are past near: only the grain reaches them)
	RampTop   = 13  // the nearest row's step, before the grain
	GrainStep = 2   // what a grain's pixel adds
	MapStep   = 9   // every row's step on the map
	GolfBase  = 192 // the golfer's colours
	UIBase    = 240 // the sixteen again: the client's letters
)

// VGA's kinds of class.
const (
	vFlat   = iota // one colour
	vSky           // the sky's ramp
	vGround        // a ramp from the horizon
	vTree          // a ramp down the picture
)

// VGAKind is each class's kind, VGAStart its first colour, VGAGrain its
// grain: 0 none, 1 thin (a pixel in five), 2 thick (one in two).
var (
	VGAKind = [proto.NClasses]uint8{
		proto.CSky: vSky, proto.CRough: vGround, proto.CFairway: vGround, proto.CGreen: vGround,
		proto.CSand: vGround, proto.CWater: vGround, proto.CLeaf: vTree, proto.CDark: vTree,
		proto.CTrunk: vTree, proto.CCup: vFlat,
	}
	VGAStart = [proto.NClasses]uint8{
		proto.CSky: SkyBase, proto.CRough: RampBase, proto.CFairway: RampBase + RampLen,
		proto.CGreen: RampBase + 2*RampLen, proto.CSand: RampBase + 3*RampLen, proto.CWater: RampBase + 4*RampLen,
		proto.CLeaf: RampBase + 5*RampLen, proto.CDark: RampBase + 6*RampLen, proto.CTrunk: RampBase + 7*RampLen,
		proto.CCup: 0,
	}
	VGAGrain = [proto.NClasses]uint8{
		proto.CRough: 2, proto.CFairway: 1, proto.CGreen: 1, proto.CSand: 2, proto.CWater: 1,
		proto.CLeaf: 2, proto.CDark: 1,
	}
)

// each ramp's far and near colours (8 bits a gun)
var vgaRamp = [proto.NClasses][2]uint32{
	proto.CRough:   {0x86B08C, 0x2C7426},
	proto.CFairway: {0x9CCB94, 0x46A83A},
	proto.CGreen:   {0xB6DEA4, 0x7CD05C},
	proto.CSand:    {0xE6DEBC, 0xE4CC8A},
	proto.CWater:   {0x8FB8E4, 0x1E54C0},
	proto.CLeaf:    {0x5C9474, 0x165E28},
	proto.CDark:    {0x3E6E58, 0x08361C},
	proto.CTrunk:   {0x8A7460, 0x66401A},
}

const (
	skyTop     = 0x3A78D6
	skyHorizon = 0xC6E2FA
)

// DAC is the 256 colours, six bits a gun: the sixteen, the sky, the
// classes' ramps, the golfer's, and the sixteen again.
var DAC [256][3]uint8

// Noise is the grain: [0] thin, [1] thick, a 1 where a pixel is a grain.
// Row y's begins RowOff[y&63] pixels in, so the rows do not line up.
var (
	Noise  [2][64]uint8
	RowOff [64]uint8
)

func dac(v uint32) [3]uint8 {
	return [3]uint8{uint8(v>>16) >> 2, uint8(v>>8) >> 2, uint8(v) >> 2}
}

func mix(a, b uint32, n, of int) uint32 {
	var out uint32
	for sh := 16; sh >= 0; sh -= 8 {
		x, y := int(a>>uint(sh))&255, int(b>>uint(sh))&255
		out |= uint32((x*(of-n)+y*n+of/2)/of) << uint(sh)
	}
	return out
}

func init() {
	for i := 0; i < 16; i++ {
		DAC[i], DAC[UIBase+i] = dac(RGBI[i]), dac(RGBI[i])
	}
	for i := 0; i < SkyShades; i++ {
		DAC[SkyBase+i] = dac(mix(skyTop, skyHorizon, i, SkyShades-1))
	}
	for c, r := range vgaRamp {
		if r[1] == 0 && r[0] == 0 {
			continue
		}
		for i := 0; i < RampLen; i++ {
			v := mix(r[0], r[1], min(i, RampTop), RampTop)
			if i > RampTop { // past near: darker
				v = mix(v, 0, i-RampTop, 12)
			}
			DAC[int(VGAStart[c])+i] = dac(v)
		}
	}
	for i, v := range golfColours {
		DAC[GolfBase+i] = dac(v)
	}
	// the grain: a fixed scramble, so the client's table is these bytes
	seed := uint32(0x9E3779B9)
	next := func() uint32 {
		seed = seed*1664525 + 1013904223
		return seed >> 16
	}
	for i := range Noise[0] {
		if next()%5 == 0 {
			Noise[0][i] = 1
		}
	}
	for i := range Noise[1] {
		if next()%2 == 0 {
			Noise[1][i] = 1
		}
	}
	for i := range RowOff {
		RowOff[i] = uint8(next() % 64)
	}
}

// VGARows is a scene's shading: for each row, the step into the sky's
// ramp, a ground class's and a tree's, at even and at odd x. The client
// makes the same tables when a scene's header comes.
type VGARows struct {
	Sky, Ground, Tree [H][2]uint8
}

// which of a row's two pixels take the next step, by the quarter
var dither = [2][2]uint8{{0, 2}, {3, 1}} // [x&1][y&1]

// steps is level t (a step and two bits of the way to the next) as row y's
// two steps, none past top.
func steps(t, y int, top uint8) [2]uint8 {
	s, f := uint8(t>>2), uint8(t&3)
	var r [2]uint8
	for x := range r {
		v := s
		if f > dither[x][y&1] {
			v++
		}
		r[x] = min(v, top)
	}
	return r
}

// NewVGARows makes the shading of a scene whose horizon is that row (-1:
// above the picture) and whose kind is kind.
func NewVGARows(horizon, kind int) *VGARows {
	r := &VGARows{}
	if kind == proto.SkMap {
		for y := 0; y < H; y++ {
			r.Sky[y] = [2]uint8{SkyShades - 1, SkyShades - 1}
			r.Ground[y] = [2]uint8{MapStep, MapStep}
			r.Tree[y] = [2]uint8{MapStep, MapStep}
		}
		return r
	}
	hz := max(horizon, 0)
	for y := 0; y < H; y++ {
		r.Sky[y] = [2]uint8{SkyShades - 1, SkyShades - 1}
		if y < hz && hz > 1 {
			r.Sky[y] = steps(y*(4*SkyShades-1)/(hz-1), y, SkyShades-1)
		}
		if y >= hz && hz < H-1 {
			r.Ground[y] = steps((y-hz)*(4*RampTop-1)/(H-1-hz), y, RampTop)
		}
		r.Tree[y] = steps(y*(4*RampTop-1)/(H-1), y, RampTop)
	}
	return r
}

// Colour is the pixel value of class c at x, y.
func (r *VGARows) Colour(c uint8, x, y int) uint8 {
	var s uint8
	switch VGAKind[c] {
	case vFlat:
		return VGAStart[c]
	case vSky:
		return VGAStart[c] + r.Sky[y][x&1]
	case vGround:
		s = r.Ground[y][x&1]
	default:
		s = r.Tree[y][x&1]
	}
	if g := VGAGrain[c]; g != 0 {
		s += GrainStep * Noise[g-1][(x+int(RowOff[y&63]))&63]
	}
	return VGAStart[c] + s
}

// VGAThings is what moves: the sixteen's white, light red and the gauge's
// three.
var VGAThings = Things{Ball: 15, Edge: 0, Pole: 15, Flag: 12, Aim: 15, Ink: 15, Paper: 0, Head: 14, HeadP: 0,
	Rail: 7, Tick: 15, Hollow: 0, Zone: [GaugeZones]uint8{12, 10, 9}}

// VGAEnds is the two ends of a class's ramp, eight bits a gun: the sky's at
// the top of the picture and at the horizon, a ground class's and a tree's
// far and near. A class with no ramp (the cup) has its one colour twice.
// (For a machine whose picture is shaded after this one: internal/astro.)
func VGAEnds(class uint8) (far, near uint32) {
	if class == proto.CSky {
		return skyTop, skyHorizon
	}
	if ends := vgaRamp[class]; ends != [2]uint32{} {
		return ends[0], ends[1]
	}
	return 0, 0
}
