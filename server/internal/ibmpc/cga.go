package ibmpc

import "fujigolf/internal/proto"

// CGASet is a CGA look: the mode and palette that give the screen its four
// colours, each class's fill in them, and the values of the things that
// move. Pixel value 0 is the background colour, which may be any of the
// sixteen; 1-3 are the palette's.
type CGASet struct {
	Name    string
	Mode    uint8 // the BIOS mode: 4, or 5 (a CGA's third palette: cyan, red, white)
	Palette uint8 // mode 4's palette: 0 green, red, brown; 1 cyan, magenta, grey
	Bright  bool  // ...their light ones
	Ground  uint8 // the background colour
	Fills   [proto.NClasses]Grid
	Things  Things
	Wear    Wear
}

// Colours is the RGBI colour of each pixel value. A CGA is given them by
// INT 10h AH=0Bh (and mode 5); an EGA, a VGA, a PCjr and a Tandy by their
// palette registers (AH=10h), where AH=0Bh would load the CGA's own.
func (s *CGASet) Colours() [4]uint8 {
	c := [4]uint8{s.Ground, 2, 4, 6}
	switch {
	case s.Mode == 5:
		c = [4]uint8{s.Ground, 3, 4, 7}
	case s.Palette == 1:
		c = [4]uint8{s.Ground, 3, 5, 7}
	}
	if s.Bright {
		for i := 1; i < 4; i++ {
			c[i] += 8
		}
	}
	return c
}

// CGASets are the looks to choose from; CGASets[0] is the client's.
var CGASets = []*CGASet{
	// Light green, light red and yellow on a blue ground: the sky is the
	// ground's blue, which is also the dark of the trees and of every edge.
	{Name: "blue", Mode: 4, Palette: 0, Bright: true, Ground: 1,
		Fills: [proto.NClasses]Grid{
			proto.CSky: Solid(0), proto.CRough: Solid(1), proto.CFairway: Dots(1, 3),
			proto.CGreen: Check(1, 3), proto.CSand: Solid(3), proto.CWater: Lines(0, 3),
			proto.CLeaf: Check(1, 0), proto.CDark: Dots(0, 1), proto.CTrunk: Check(2, 0), proto.CCup: Solid(0),
		},
		Things: Things{Ball: 3, Edge: 0, Pole: 3, Flag: 2, Aim: 3, Ink: 3, Paper: 0, Head: 3, HeadP: 0,
			Rail: 3, Tick: 3, Hollow: 0, Zone: [GaugeZones]uint8{2, 1, 3}},
		Wear: Wear{GEdge: {0, 0}, GCap: {3, 3}, GSkin: {3, 2}, GShirt: {2, 2}, GTrouser: {0, 0},
			GShoe: {3, 3}, GShaft: {3, 3}, GClubHead: {3, 3}}},
	// Green, red and brown on a light cyan ground: a bright sky, earth
	// colours under it, the trees the green with the brown or the red.
	{Name: "cyan", Mode: 4, Palette: 0, Bright: false, Ground: 11,
		Fills: [proto.NClasses]Grid{
			proto.CSky: Solid(0), proto.CRough: Solid(1), proto.CFairway: Dots(1, 0),
			proto.CGreen: Check(1, 0), proto.CSand: Solid(3), proto.CWater: Lines(0, 1),
			proto.CLeaf: Check(1, 3), proto.CDark: Check(1, 2), proto.CTrunk: Solid(2), proto.CCup: Solid(2),
		},
		Things: Things{Ball: 0, Edge: 2, Pole: 0, Flag: 2, Aim: 0, Ink: 2, Paper: 0, Head: 2, HeadP: 0,
			Rail: 2, Tick: 2, Hollow: 0, Zone: [GaugeZones]uint8{2, 1, 3}},
		Wear: Wear{GEdge: {2, 2}, GCap: {2, 2}, GSkin: {3, 3}, GShirt: {0, 0}, GTrouser: {3, 2},
			GShoe: {2, 2}, GShaft: {2, 2}, GClubHead: {2, 2}}},
	// A CGA's third palette (mode 5: light cyan, light red, white) on a
	// green ground: a white ball and white sand, no dark at all.
	{Name: "white", Mode: 5, Bright: true, Ground: 2,
		Fills: [proto.NClasses]Grid{
			proto.CSky: Solid(1), proto.CRough: Solid(0), proto.CFairway: Dots(0, 3),
			proto.CGreen: Check(0, 3), proto.CSand: Few(3, 2), proto.CWater: Lines(1, 3),
			proto.CLeaf: Dots(0, 2), proto.CDark: Check(0, 2), proto.CTrunk: Solid(2), proto.CCup: Solid(2),
		},
		Things: Things{Ball: 3, Edge: 0, Pole: 3, Flag: 2, Aim: 3, Ink: 3, Paper: 0, Head: 3, HeadP: 0,
			Rail: 3, Tick: 3, Hollow: 0, Zone: [GaugeZones]uint8{2, 3, 1}},
		Wear: Wear{GEdge: {0, 0}, GCap: {2, 2}, GSkin: {2, 3}, GShirt: {3, 3}, GTrouser: {1, 1},
			GShoe: {3, 3}, GShaft: {3, 3}, GClubHead: {3, 3}}},
}

// CGASetNamed finds a look by its name (nil: none).
func CGASetNamed(name string) *CGASet {
	for _, s := range CGASets {
		if s.Name == name {
			return s
		}
	}
	return nil
}

// CGAByte is the fill's byte for class c in row y: its four pixels, the
// leftmost in the high two bits. The client's table is these for y&3; a
// byte is four pixels and so is the fill, so every byte of a run is it.
func (s *CGASet) CGAByte(c uint8, y int) byte {
	var b byte
	for x, v := range s.Fills[c][y&3] {
		b |= v << (6 - 2*uint(x))
	}
	return b
}
