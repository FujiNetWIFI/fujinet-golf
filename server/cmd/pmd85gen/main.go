// pmd85gen writes the PMD 85 client's tables from the server's model of its
// screen (internal/pmd85), and the scenes its rig feeds the decoder with what
// each should become.
//
//	pmd85gen -o ../gen/pmd85
//	pmd85gen -scenes ../build/pmd85-scenes
//
// A scene's files: NNN.scn its bytes, NNN.M.ref the 48 bytes by 256 lines
// that show in colour mode M (0 one colour, 1 RGBM, 2 ColorACE). And packs
// for what stands on a scene (thing-NN) and for shots (shot-NN), as the test
// build's test.inc takes them (.pack), with the results it should have
// (.M.want).
package main

import (
	"bytes"
	"flag"
	"fmt"
	"log"
	"math/bits"
	"math/rand"
	"os"
	"path/filepath"

	"fujigolf/courses"
	"fujigolf/internal/course"
	"fujigolf/internal/pmd85"
	"fujigolf/internal/project"
	"fujigolf/internal/proto"
	"fujigolf/internal/sim"
	"fujigolf/internal/view"
)

func check(err error) {
	if err != nil {
		log.Fatal(err)
	}
}

func scene(hole *course.Hole, caps project.Caps, cam *project.Camera) []byte {
	return project.Fit(project.Render(hole, cam, caps, cam.Ball.Heading(hole.Pin)), caps).Scene()
}

// views is what a round on a hole goes through.
func views(hole *course.Hole, caps project.Caps) []*project.Camera {
	mid := hole.Tee.Add(hole.Pin.Sub(hole.Tee).Mul(0.6))
	short := hole.Pin.Add(course.Dir(hole.Pin.Heading(hole.Tee)).Mul(40))
	return []*project.Camera{
		project.View(caps, hole.Tee, hole.Tee.Heading(hole.Pin)),
		project.View(caps, mid, mid.Heading(hole.Pin)+0.3),
		project.View(caps, short, short.Heading(hole.Pin)),
		project.View(caps, hole.Pin, 2.5),
		project.Putt(caps, hole.Pin.Add(course.Pt{X: 6, Y: -3}), hole.Pin),
		project.Putt(caps, hole.Pin.Add(course.Pt{X: -0.4, Y: 0.5}), hole.Pin),
		project.Map(caps, hole),
	}
}

// A stroke is a shot for the rig, and the scene it is in.
type stroke struct {
	hole *course.Hole
	cam  *project.Camera
	from course.Pt
	lie  sim.Lie
	sw   sim.Swing
	putt bool
}

func (st stroke) play(caps project.Caps) (scn []byte, segs [][]byte) {
	pic := project.Render(st.hole, st.cam, caps, st.cam.Ball.Heading(st.hole.Pin))
	res := sim.Shot(st.hole, st.from, st.lie, st.sw, sim.Cond{Seed: 2, Wind: course.Pt{X: 1, Y: -1}})
	segs = project.Script(pic, res, caps, st.putt)
	return project.Fit(pic, caps).Scene(), segs
}

// strokes is a few on a hole: a drive, one out of line, the next shot from
// where a good drive ends, a chip, and two putts.
func strokes(hole *course.Hole, caps project.Caps) []stroke {
	head := hole.Tee.Heading(hole.Pin)
	best, spot, turn := -1.0, hole.Tee, 0.0
	for off := -0.5; off <= 0.5; off += 0.05 {
		res := sim.Trace(hole, hole.Tee, sim.LieTee, sim.Swing{Club: 0, Heading: head + off, Power: 1}, sim.Cond{})
		if res.Kind == course.Fairway && res.Total > best {
			best, spot, turn = res.Total, res.End, off
		}
	}
	club := func(from course.Pt) int {
		num := 0
		for num < sim.Wedge && sim.Clubs[num].Carry > from.Dist(hole.Pin) {
			num++
		}
		return num
	}
	near := hole.Pin.Add(course.Dir(hole.Pin.Heading(hole.Tee)).Mul(40))
	green, close := hole.Pin.Add(course.Pt{X: 5, Y: -4}), hole.Pin.Add(course.Pt{X: -1, Y: 1.5})
	view := func(from course.Pt) *project.Camera { return project.View(caps, from, from.Heading(hole.Pin)) }
	return []stroke{
		{hole, view(hole.Tee), hole.Tee, sim.LieTee, sim.Swing{Club: 0, Heading: head + turn, Power: 1}, false},
		{hole, view(hole.Tee), hole.Tee, sim.LieTee, sim.Swing{Club: 3, Heading: head - 0.35, Power: 0.9, Snap: 0.8}, false},
		{hole, view(spot), spot, sim.LieFairway, sim.Swing{Club: club(spot), Heading: spot.Heading(hole.Pin), Power: 1}, false},
		{hole, view(near), near, sim.LieFairway, sim.Swing{Club: sim.Wedge, Heading: near.Heading(hole.Pin), Power: 0.6}, false},
		{hole, project.Putt(caps, green, hole.Pin), green, sim.LieGreen, sim.Swing{Club: sim.Putter, Heading: green.Heading(hole.Pin), Power: 0.7, PuttMax: 10}, true},
		{hole, project.Putt(caps, close, hole.Pin), close, sim.LieGreen, sim.Swing{Club: sim.Putter, Heading: close.Heading(hole.Pin) + 0.2, Power: 1, PuttMax: 20}, true},
	}
}

// total is the test build's sum of a picture (TSUM).
func total(scr *pmd85.Screen) uint16 {
	sum := uint16(0)
	for line := pmd85.PicY; line < pmd85.PicY+pmd85.PicH; line++ {
		for _, val := range scr.Byte[line] {
			sum = bits.RotateLeft16(sum, 1) + uint16(val)
		}
		sum = bits.RotateLeft16(sum, 1)
	}
	return sum
}

func words(list []uint16) (out []byte) {
	for _, val := range list {
		out = append(out, byte(val), byte(val>>8))
	}
	return
}

// placed is what the client puts on a scene it has just drawn.
func placed(sc *view.Scene) pmd85.Things {
	at := pmd85.None()
	at.PinX, at.PinY, at.PinH = sc.PinX, sc.PinY, sc.PinH
	if sc.Kind == proto.SkMap {
		at.PinH = max(at.PinH, 9)
		return at
	}
	at.Aim, at.AimRow = sc.AimX, sc.AimRow
	if sc.BallX >= 0 {
		at.BallX, at.BallY, at.Size = sc.BallX, sc.BallY, 2
		if sc.Kind == proto.SkView {
			at.Pose, at.GolferX, at.GolferY = 0, sc.BallX, sc.BallY
		}
	}
	return at
}

// wanted is things as the client is told of them (things.inc's T_*).
func wanted(at pmd85.Things) []byte {
	out := []byte{byte(at.Pose), byte(at.GolferX), byte(at.GolferX >> 8), byte(at.GolferY), 0xFF, 0xFF, 0xFF}
	if at.Aim >= 0 {
		_, top := at.AimAt()
		out[4], out[5], out[6] = byte(at.Aim/4), byte(at.Aim/4>>8), byte(top)
	}
	out = append(out, byte(at.BallX), byte(at.BallX>>8), byte(at.BallY), byte(at.Size), byte(at.Shadow), byte(at.Gauge), 0xFF)
	if at.Mark != pmd85.NoMark {
		out[13] = byte(at.Mark + pmd85.GaugeLow)
	}
	return out
}

// jumble changes some of what there is, to anything there could be.
func jumble(rnd *rand.Rand, at pmd85.Things) pmd85.Things {
	for more := true; more; more = rnd.Intn(3) == 0 {
		switch rnd.Intn(8) {
		case 0:
			at.GolferX, at.GolferY = rnd.Intn(pmd85.PicW), 30+rnd.Intn(pmd85.PicH-30)
			at.Pose = rnd.Intn(pmd85.GolferPoses+1) - 1
		case 1:
			if at.Pose >= 0 {
				at.Pose = rnd.Intn(pmd85.GolferPoses)
			}
		case 2:
			at.Aim, at.AimRow = rnd.Intn(pmd85.PicW*4), rnd.Intn(pmd85.PicH)
			if rnd.Intn(5) == 0 {
				at.Aim = -1
			}
		case 3:
			if at.Aim >= 0 {
				at.Aim = max(0, min(at.Aim+rnd.Intn(17)-8, pmd85.PicW*4-1))
			}
		case 4:
			at.BallX, at.BallY = rnd.Intn(pmd85.PicW), rnd.Intn(pmd85.PicH)
			at.Size, at.Shadow = rnd.Intn(4), rnd.Intn(pmd85.PicH+40)
			if at.Shadow >= pmd85.PicH {
				at.Shadow = -1
			}
		case 5:
			at.BallX = max(0, min(at.BallX+rnd.Intn(9)-4, pmd85.PicW-1))
			at.BallY = max(0, min(at.BallY+rnd.Intn(9)-4, pmd85.PicH-1))
		case 6:
			at.Gauge, at.Mark = rnd.Intn(pmd85.GaugeMax+1), pmd85.NoMark
			if rnd.Intn(4) == 0 {
				at.Gauge = -1
			}
		case 7:
			if at.Gauge >= 0 {
				at.Gauge = max(0, min(at.Gauge+rnd.Intn(9)-4, pmd85.GaugeMax))
				at.Mark = rnd.Intn(pmd85.GaugeMax+pmd85.GaugeLow+1) - pmd85.GaugeLow
			}
		}
	}
	return at
}

// The test build's packs: a mode is added to kind by the rig.
const (
	kindThings = 0x40
	kindShot   = 0x80
	perThing   = 40 // pictures to a pack of things
	every      = 16 // the frames of a shot between two that are looked at
)

func write(dir, name string, kind, count int, scn, rest []byte, want func(mode *pmd85.Mode) []uint16) {
	pack := append([]byte{byte(kind), byte(count), 0, byte(len(scn)), byte(len(scn) >> 8)}, scn...)
	check(os.WriteFile(filepath.Join(dir, name+".pack"), append(pack, rest...), 0o644))
	for idx, mode := range pmd85.Modes {
		check(os.WriteFile(filepath.Join(dir, fmt.Sprintf("%s.%d.want", name, idx)), words(want(mode)), 0o644))
	}
}

func thingPack(dir string, num int, rnd *rand.Rand, scn []byte, caps project.Caps) {
	sc, err := view.Decode(scn, caps)
	check(err)
	at := placed(sc)
	var all []pmd85.Things
	var rest []byte
	for len(all) < perThing {
		all = append(all, at)
		rest = append(rest, wanted(at)...)
		at = jumble(rnd, at)
	}
	write(dir, fmt.Sprintf("thing-%02d", num), kindThings, perThing, scn, rest, func(mode *pmd85.Mode) (want []uint16) {
		for _, at := range all {
			scr := pmd85.NewScreen(mode)
			scr.Picture(sc.Pix)
			scr.Show(at)
			want = append(want, total(scr))
		}
		return
	})
}

// shotPack is a shot and what the reference player (view.Play) makes of it.
func shotPack(dir string, num int, st stroke, caps project.Caps) {
	scn, segs := st.play(caps)
	sc, err := view.Decode(scn, caps)
	check(err)
	frames, err := view.Play(segs)
	check(err)
	endX, endY, endS := ends(segs)
	write(dir, fmt.Sprintf("shot-%02d", num), kindShot, len(segs), scn, bytes.Join(segs, nil), func(mode *pmd85.Mode) []uint16 {
		at := placed(sc)
		show := func() uint16 {
			scr := pmd85.NewScreen(mode)
			scr.Picture(sc.Pix)
			scr.Show(at)
			return total(scr)
		}
		want := []uint16{show()}
		at.Aim = -1
		if at.Pose >= 0 {
			at.Pose = pmd85.GolferPoses - 1
		}
		for idx := every - 1; idx < len(frames); idx += every {
			now := frames[idx]
			at.BallX, at.BallY, at.Size, at.Shadow = now.X, now.Y, now.Size, now.SY
			if !now.Shadow {
				at.Shadow = -1
			}
			want = append(want, show())
		}
		return append(want, uint16(endX>>8), uint16(endY), uint16(endS))
	})
}

// ends is where a script leaves the ball and its shadow, 8.8.
func ends(segs [][]byte) (x, y, shadow int) {
	word := func(at []byte) int { return int(int16(uint16(at[0]) | uint16(at[1])<<8)) }
	for _, seg := range segs {
		for len(seg) > 0 {
			size := project.OpLen[seg[0]]
			switch arg := seg[1:size]; seg[0] {
			case proto.OpSet:
				x = int(arg[0]) | int(arg[1])<<8 | int(arg[2])<<16
				y, shadow = word(arg[3:])&0xFFFF, word(arg[5:])&0xFFFF
			case proto.OpFly:
				count := int(arg[0])
				x, y, shadow = x+count*word(arg[1:]), y+count*word(arg[3:]), shadow+count*word(arg[5:])
			}
			seg = seg[size:]
		}
	}
	return
}

// noise is a picture nobody would play on: runs of any length, rows that
// repeat or do not, two classes at most in a cell.
func noise(rnd *rand.Rand, caps project.Caps) []byte {
	pix := make([]uint8, caps.W*caps.H)
	longest := []int{2, 7, 40, 288}[rnd.Intn(4)]
	for row := 0; row < caps.H; {
		line := make([]uint8, 0, caps.W+longest)
		for len(line) < caps.W {
			class, run := uint8(rnd.Intn(proto.NClasses)), 1+rnd.Intn(longest)
			if longest < 7 { // (or no scene would hold it)
				run += 24 * rnd.Intn(3)
			}
			for ; run > 0; run-- {
				line = append(line, class)
			}
		}
		for again := 1 + rnd.Intn(4)*rnd.Intn(12); again > 0 && row < caps.H; again-- {
			copy(pix[row*caps.W:], line[:caps.W])
			row++
		}
	}
	fit := project.Fit(&project.Picture{W: caps.W, H: caps.H, Pix: pix, Cam: &project.Camera{Kind: proto.SkView}}, caps)
	return fit.Scene()
}

func main() {
	dir := flag.String("o", "", "write the client's tables into this folder")
	test := flag.String("scenes", "", "write the rig's scenes into this folder")
	flag.Parse()
	caps := project.Presets["pmd85"]
	var holes []*course.Hole
	for _, name := range courses.Order {
		raw, err := courses.FS.ReadFile(name)
		check(err)
		crs, err := course.Parse(raw)
		check(err)
		for idx := range crs.Holes {
			holes = append(holes, &crs.Holes[idx])
		}
	}
	if *dir != "" {
		check(os.MkdirAll(*dir, 0o755))
		check(os.WriteFile(filepath.Join(*dir, "tab.inc"), []byte(pmd85.Asm()), 0o644))
	}
	if *test != "" {
		check(os.MkdirAll(*test, 0o755))
		var all [][]byte
		for _, hole := range holes {
			for _, cam := range views(hole, caps) {
				all = append(all, scene(hole, caps, cam))
			}
		}
		rnd := rand.New(rand.NewSource(85))
		for made := 0; made < 60; {
			if raw := noise(rnd, caps); len(raw) <= pmd85.Scene {
				all = append(all, raw)
				made++
			}
		}
		for num, raw := range all {
			sc, err := view.Decode(raw, caps)
			check(err)
			check(os.WriteFile(filepath.Join(*test, fmt.Sprintf("%03d.scn", num)), raw, 0o644))
			for idx, mode := range pmd85.Modes {
				scr := pmd85.NewScreen(mode)
				scr.Picture(sc.Pix)
				check(os.WriteFile(filepath.Join(*test, fmt.Sprintf("%03d.%d.ref", num, idx)), scr.Visible(), 0o644))
			}
		}
		for num := 0; num < 21; num++ { // all seven views, each on three holes
			hole := holes[num*5%len(holes)]
			thingPack(*test, num, rnd, scene(hole, caps, views(hole, caps)[num%7]), caps)
		}
		for num := 0; num < 18; num++ {
			hole := holes[num*4%len(holes)]
			shotPack(*test, num, strokes(hole, caps)[num%6], caps)
		}
		fmt.Printf("pmd85gen: %d scenes, 21 of things, 18 shots in %s\n", len(all), *test)
	}
}
