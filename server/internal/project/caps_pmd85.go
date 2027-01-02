package project

import (
	"fujigolf/internal/pmd85"
	"fujigolf/internal/proto"
)

// The Tesla PMD 85's shape: its client's own (src/pmd85). A cell is a video
// byte's six dots by two lines, the two a ColorACE makes one colour of. Its
// three colour modes are one shape, so a client that changes its colours
// draws the scene it has again. (Over the built-in courses' 189 views the
// cells change 0.07% of the pixels; cells of one line would 0.04%.)
func init() {
	caps := Caps{W: pmd85.PicW, H: pmd85.PicH, Par: pmd85.Par, Hz: 50, Family: proto.FamCell, P1: pmd85.CellW, P2: pmd85.CellH,
		Buf: 512, Flags: proto.CapExact, Plat: proto.PlatPmd85}
	for _, name := range []string{"pmd85", "pmd85rgbm", "pmd85ace"} {
		Presets[name] = caps
	}
}
