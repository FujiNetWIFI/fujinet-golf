package ibmpc

import "fujigolf/internal/proto"

// JRFills is each class on the PCjr's and the Tandy 1000's sixteen
// colours: one of them, or two checked where the sixteen have none between
// (three greens are wanted and there are two; the sky is the light blue
// and the light cyan together).
var JRFills = [proto.NClasses]Grid{
	proto.CSky:     Check(9, 11), // light blue and light cyan: a sky blue
	proto.CRough:   Solid(2),     // green
	proto.CFairway: Check(2, 10), // green and light green
	proto.CGreen:   Solid(10),    // light green
	proto.CSand:    Check(14, 7), // yellow and grey: sand
	proto.CWater:   Check(1, 9),  // blue and light blue
	proto.CLeaf:    Check(2, 0),  // green and black: a dark green
	proto.CDark:    Dots(0, 2),   // black, a green pixel in four
	proto.CTrunk:   Solid(6),     // brown
	proto.CCup:     Solid(0),
}

// JRSolid is the same with as few dithers as the colours allow: the look
// to compare with (refview -as pcjr -set solid).
var JRSolid = [proto.NClasses]Grid{
	proto.CSky:     Solid(9),
	proto.CRough:   Solid(2),
	proto.CFairway: Solid(10),
	proto.CGreen:   Check(10, 14),
	proto.CSand:    Solid(14),
	proto.CWater:   Solid(1),
	proto.CLeaf:    Check(2, 0),
	proto.CDark:    Solid(0),
	proto.CTrunk:   Solid(6),
	proto.CCup:     Solid(0),
}

// JRThings is what moves, in the sixteen: a white ball and pole, a light
// red flag, the gauge red, green and blue.
var JRThings = Things{Ball: 15, Edge: 0, Pole: 15, Flag: 12, Aim: 15, Ink: 15, Paper: 0, Head: 14, HeadP: 0,
	Rail: 7, Tick: 15, Hollow: 0, Zone: [GaugeZones]uint8{12, 10, 9}}

// JRWear is the golfer's clothes: a white cap, a light red shirt, blue
// trousers, his skin light red and white checked.
var JRWear = Wear{GEdge: {0, 0}, GCap: {15, 15}, GSkin: {12, 15}, GShirt: {12, 12}, GTrouser: {1, 1},
	GShoe: {15, 15}, GShaft: {7, 7}, GClubHead: {15, 15}}

// JRBytes is the fill's two bytes for class c in row y: four pixels, two a
// byte, the left one in the high nibble. The client's table is these for
// y&3; a run's even bytes are the first and its odd ones the second.
func JRBytes(fills *[proto.NClasses]Grid, c uint8, y int) [2]byte {
	g := fills[c][y&3]
	return [2]byte{g[0]<<4 | g[1], g[2]<<4 | g[3]}
}
