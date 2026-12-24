package main

import (
	"fmt"
	"image"
	"image/draw"
	"log"
	"math"
	"os"
	"path/filepath"
	"sort"
	"strings"

	"fujigolf/courses"
	"fujigolf/internal/course"
	"fujigolf/internal/h19"
	"fujigolf/internal/look"
	"fujigolf/internal/project"
	"fujigolf/internal/proto"
	"fujigolf/internal/sim"
	"fujigolf/internal/view"
)

// The Heathkit H89: its whole screen (-words), a sheet of its candidate
// looks (-sheet DIR), and what its pictures cost its terminal's line
// (-cost). -set NAME picks a look.

func h19Look(name string) *h19.Look {
	if name == "" {
		return &h19.Looks[0]
	}
	style := h19.LookNamed(name)
	if style == nil {
		log.Fatalf("no H89 look %q", name)
	}
	return style
}

// h19Scene is one view through the whole path its bytes take.
func h19Scene(hole *course.Hole, caps project.Caps, cam *project.Camera) (*view.Scene, int) {
	fit := project.Fit(project.Render(hole, cam, caps, hole.Tee.Heading(hole.Pin)), caps)
	raw := fit.Scene()
	scene, err := view.Decode(raw, caps)
	if err != nil {
		log.Fatal(err)
	}
	return scene, len(raw)
}

func h19Camera(hole *course.Hole, caps project.Caps, kind string, ball course.Pt, turn float64) *project.Camera {
	switch kind {
	case "putt":
		return project.Putt(caps, ball, hole.Pin)
	case "map":
		return project.Map(caps, hole)
	}
	return project.View(caps, ball, ball.Heading(hole.Pin)+turn*math.Pi/180)
}

// h19Words writes what the game writes around a shot: the row over the
// picture, the panel beside it and the two rows under.
// h19Words are the words round a picture as the client has them (src/play.c's
// hud and panel): the hole over it, the shot in the panel's rows, the keys
// on the last line.
func h19Words(scr *h19.Screen, kind string, num int, hole *course.Hole) {
	scr.Text(0, 0, fmt.Sprintf(" HOLE %d  PAR %d  %d YDS", num, hole.Par, hole.Yards()), false)
	scr.Text(0, 26, "WIND 8 >V", false)
	// the panel's rows: who and which shot, how far and from what, the club
	// and its carry, the green's fall
	panel := map[int]string{2: "YOUR", 3: "SHOT 1", 5: fmt.Sprintf("%d YARDS", hole.Yards()), 6: "TEE", 8: "CLUB 1W", 9: "250 YARDS"}
	help := " ARROWS: AIM, CLUB  SPACE: SWING  M: MAP"
	switch kind {
	case "putt":
		panel = map[int]string{2: "YOUR", 3: "SHOT 3", 5: "24 FEET", 6: "GREEN", 8: "CLUB PT", 9: "BAR 30 FEET", 11: "FALL >V 1.5"}
	case "map":
		panel = map[int]string{2: "THE HOLE", 3: "FROM ABOVE"}
	}
	for row, line := range panel {
		scr.Text(row, h19.PanelCol, line, false)
	}
	scr.Text(h19.LastRow, 0, help, false)
}

func h19Screen(style *h19.Look, scene *view.Scene, kind string, num int, hole *course.Hole, pose, level, mark int) *h19.Screen {
	scr := h19.NewScreen()
	look.H19Scene(scr, style, scene)
	look.H19Things(scr, scene, pose, scene.Kind != proto.SkMap)
	h19Words(scr, kind, num, hole)
	if level >= 0 {
		scr.Gauge(level, mark)
	}
	return scr
}

func h19Main(crs *course.Course, num int, kind, at string, turn float64, out, sheet, set string, cost bool) {
	if cost {
		h19Cost(set)
		return
	}
	font := look.H19Font()
	if font == nil {
		log.Fatalf("the H19's character ROM: %v", look.H19Err)
	}
	if sheet != "" {
		h19Sheet(crs, sheet, font)
		return
	}
	if num < 1 || num > len(crs.Holes) {
		log.Fatalf("the course has %d holes", len(crs.Holes))
	}
	hole := &crs.Holes[num-1]
	style := h19Look(set)
	caps := project.H19Caps(style)
	ball := hole.Tee
	if kind == "putt" {
		ball = hole.Pin.Add(course.Dir(hole.Pin.Heading(hole.Tee)).Mul(8))
	}
	if at != "" {
		if _, err := fmt.Sscanf(at, "%f,%f", &ball.X, &ball.Y); err != nil {
			log.Fatal("-at x,y")
		}
	}
	scene, size := h19Scene(hole, caps, h19Camera(hole, caps, kind, ball, turn))
	pose := 0
	if kind == "map" {
		pose = -1
	}
	scr := h19Screen(style, scene, kind, num, hole, pose, 0, h19.NoMark)
	term := h19.NewTerm()
	term.Clear()
	term.Show(scr)
	fmt.Printf("h19 %s %s: %d scene bytes; %d bytes to the terminal: %.2f s at 9600 baud, %.2f s at 19200\n",
		style.Name, kind, size, len(term.Out), h19.Seconds(len(term.Out), 9600), h19.Seconds(len(term.Out), 19200))
	save(out, font.Whole(scr, 1))
}

// h19Sheet writes, for each look: three holes' tee view, a view from the
// fairway, a putt and the map side by side (hole2-h19-NAME.png), and whole
// screens (screen-h19-NAME*.png).
func h19Sheet(crs *course.Course, dir string, font *h19.Font) {
	os.MkdirAll(dir, 0o755)
	for idx := range h19.Looks {
		style := &h19.Looks[idx]
		caps := project.H19Caps(style)
		for _, num := range []int{2, 3, 5} {
			if num > len(crs.Holes) {
				break
			}
			hole := &crs.Holes[num-1]
			mid := hole.Pin.Add(course.Dir(hole.Pin.Heading(hole.Tee)).Mul(45))
			if hole.Par > 3 {
				best := -1.0
				for off := -0.5; off <= 0.5; off += 0.05 {
					res := sim.Trace(hole, hole.Tee, sim.LieTee, sim.Swing{Club: 0, Heading: hole.Tee.Heading(hole.Pin) + off, Power: 1}, sim.Cond{})
					if res.Kind == course.Fairway && res.Total > best {
						best, mid = res.Total, res.End
					}
				}
			}
			green := hole.Pin.Add(course.Dir(hole.Pin.Heading(hole.Tee)).Mul(7))
			var row []*image.RGBA
			term := h19.NewTerm()
			for _, shot := range []struct {
				kind string
				ball course.Pt
			}{{"view", hole.Tee}, {"view", mid}, {"putt", green}, {"map", hole.Tee}} {
				scene, size := h19Scene(hole, caps, h19Camera(hole, caps, shot.kind, shot.ball, 0))
				scr := h19.NewScreen()
				look.H19Picture(scr, style, scene)
				before := len(term.Out)
				term.Show(scr)
				fresh := h19.NewTerm()
				fresh.Show(scr)
				fmt.Printf("hole %d h19 %-8s %-4s: %4d scene bytes; new %4d bytes %.2f s, after the one before %4d bytes %.2f s (9600 baud)\n",
					num, style.Name, shot.kind, size, len(fresh.Out), h19.Seconds(len(fresh.Out), 9600),
					len(term.Out)-before, h19.Seconds(len(term.Out)-before, 9600))
				row = append(row, font.Pic(scr, 1))
			}
			save(filepath.Join(dir, fmt.Sprintf("hole%d-h19-%s.png", num, style.Name)), beside(row))
			if idx == 0 { // the picture this port did not use, beside its own
				var dither []*image.RGBA
				for seq, shot := range []struct {
					kind string
					ball course.Pt
				}{{"view", hole.Tee}, {"view", mid}, {"putt", green}, {"map", hole.Tee}} {
					scr := h19Blocks(hole, func(caps project.Caps) *project.Camera { return h19Camera(hole, caps, shot.kind, shot.ball, 0) })
					blank := h19.NewTerm()
					blank.Show(scr)
					fmt.Printf("hole %d h19 blocks   %d: new %4d bytes %.2f s (9600 baud)\n", num, seq, len(blank.Out), h19.Seconds(len(blank.Out), 9600))
					dither = append(dither, font.Pic(scr, 1))
				}
				save(filepath.Join(dir, fmt.Sprintf("hole%d-h19-blocks.png", num)), beside(dither))
			}
			if num != 2 {
				continue
			}
			for _, shot := range []struct {
				name, kind  string
				ball        course.Pt
				pose, level int
				mark        int
			}{
				{"", "view", hole.Tee, 0, 0, h19.NoMark},
				{"-swing", "view", hole.Tee, 2, 24, h19.NoMark},
				{"-mark", "view", hole.Tee, 2, 24, 6},
				{"-mid", "view", mid, 0, 0, h19.NoMark},
				{"-putt", "putt", green, 0, 0, h19.NoMark},
				{"-map", "map", hole.Tee, -1, -1, h19.NoMark},
			} {
				scene, _ := h19Scene(hole, caps, h19Camera(hole, caps, shot.kind, shot.ball, 0))
				scr := h19Screen(style, scene, shot.kind, num, hole, shot.pose, shot.level, shot.mark)
				save(filepath.Join(dir, fmt.Sprintf("screen-h19-%s%s.png", style.Name, shot.name)), font.Whole(scr, 1))
			}
		}
	}
}

// beside puts pictures in a row on white.
func beside(row []*image.RGBA) *image.RGBA {
	wide, tallest := 0, 0
	for _, img := range row {
		wide += img.Bounds().Dx() + 8
		tallest = max(tallest, img.Bounds().Dy())
	}
	all := image.NewRGBA(image.Rect(0, 0, wide-8, tallest))
	draw.Draw(all, all.Bounds(), image.White, image.Point{}, draw.Src)
	left := 0
	for _, img := range row {
		draw.Draw(all, img.Bounds().Add(image.Pt(left, 0)), img, image.Point{}, draw.Src)
		left += img.Bounds().Dx() + 8
	}
	return all
}

// h19Views is the views of a hole a round goes through: the tee, the
// fairway turned a little, short of the green, on the green looking back
// along it, two putts and the map.
func h19Views(hole *course.Hole, caps project.Caps) []*project.Camera {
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

// h19Blocks is the picture this port did not use, for comparison: one bit
// a pixel at the quarters' size, every class a dither ("blocks", the look
// of a TRS-80's graphics), each two pixels by two the character that shows
// them.
func h19Blocks(hole *course.Hole, cam func(project.Caps) *project.Camera) *h19.Screen {
	caps := project.Caps{W: h19.PicW, H: h19.PicH, Par: h19.Par, Hz: 60, Family: proto.FamFree, Buf: 512, Flags: proto.CapPlain}
	fit := project.Fit(project.Render(hole, cam(caps), caps, hole.Tee.Heading(hole.Pin)), caps)
	fills := look.Looks["blocks"].Fills
	lit := func(col, row int) uint8 {
		fill := fills[fit.Pix[row*caps.W+col]]
		bright := fill.A.R > 128
		if fill.Pat[row&3]>>(3-col&3)&1 != 0 {
			bright = fill.B.R > 128
		}
		if bright {
			return 1
		}
		return 0
	}
	scr := h19.NewScreen()
	for row := 0; row < h19.PicRows; row++ {
		for col := 0; col < h19.PicCols; col++ {
			quad := lit(col*2, row*2) | lit(col*2+1, row*2)<<1 | lit(col*2, row*2+1)<<2 | lit(col*2+1, row*2+1)<<3
			scr.Want[h19.PicRow+row][h19.PicCol+col] = h19.Quad[quad]
		}
	}
	return scr
}

// h19Cost prints, for one look or each, what the built-in courses' views
// cost the terminal's line: each on a blank screen, and each after the
// view before it on its hole. Last, the same for the dithered picture.
func h19Cost(set string) {
	if set == "" || set == "blocks" {
		defer func() {
			var fresh, after []int
			for _, name := range courses.Order {
				raw, _ := courses.FS.ReadFile(name)
				crs, err := course.Parse(raw)
				if err != nil {
					log.Fatal(err)
				}
				for num := range crs.Holes {
					hole := &crs.Holes[num]
					term := h19.NewTerm()
					for seq := 0; seq < 7; seq++ {
						scr := h19Blocks(hole, func(caps project.Caps) *project.Camera { return h19Views(hole, caps)[seq] })
						blank := h19.NewTerm()
						blank.Show(scr)
						before := len(term.Out)
						term.Show(scr)
						fresh = append(fresh, len(blank.Out))
						if seq > 0 {
							after = append(after, len(term.Out)-before)
						}
					}
				}
			}
			fmt.Printf("dithered blocks, one bit (not used):\n")
			for _, part := range []struct {
				what string
				list []int
			}{{"new", fresh}, {"after", after}} {
				half, most, top := spot(part.list, 50), spot(part.list, 90), spot(part.list, 100)
				fmt.Printf("  all  %-5s  bytes: median %4d  nine in ten %4d  most %4d    seconds at 9600: %.2f  %.2f  %.2f    at 19200: %.2f  %.2f  %.2f\n",
					part.what, half, most, top,
					h19.Seconds(half, 9600), h19.Seconds(most, 9600), h19.Seconds(top, 9600),
					h19.Seconds(half, 19200), h19.Seconds(most, 19200), h19.Seconds(top, 19200))
			}
		}()
	}
	for idx := range h19.Looks {
		style := &h19.Looks[idx]
		if set != "" && style.Name != set {
			continue
		}
		caps := project.H19Caps(style)
		kinds := []string{"view", "putt", "map", "all"}
		fresh, after, wire := map[string][]int{}, map[string][]int{}, []int{}
		views := 0
		for _, name := range courses.Order {
			raw, err := courses.FS.ReadFile(name)
			if err != nil {
				log.Fatal(err)
			}
			crs, err := course.Parse(raw)
			if err != nil {
				log.Fatal(err)
			}
			for num := range crs.Holes {
				hole := &crs.Holes[num]
				term := h19.NewTerm()
				for seq, cam := range h19Views(hole, caps) {
					scene, size := h19Scene(hole, caps, cam)
					scr := h19.NewScreen()
					look.H19Picture(scr, style, scene)
					blank := h19.NewTerm()
					blank.Show(scr)
					before := len(term.Out)
					term.Show(scr)
					kind := kinds[cam.Kind]
					fresh[kind] = append(fresh[kind], len(blank.Out))
					fresh["all"] = append(fresh["all"], len(blank.Out))
					if seq > 0 {
						after[kind] = append(after[kind], len(term.Out)-before)
						after["all"] = append(after["all"], len(term.Out)-before)
					}
					wire = append(wire, size)
					views++
				}
			}
		}
		fmt.Printf("look %q: %d views, ink %#x on paper %#x; scene bytes on the link: median %d, most %d\n",
			style.Name, views, style.Ink(), style.Paper(), spot(wire, 50), spot(wire, 100))
		for _, kind := range kinds {
			for _, part := range []struct {
				what string
				list []int
			}{{"new", fresh[kind]}, {"after", after[kind]}} {
				if len(part.list) == 0 {
					continue
				}
				half, most, top := spot(part.list, 50), spot(part.list, 90), spot(part.list, 100)
				fmt.Printf("  %-4s %-5s  bytes: median %4d  nine in ten %4d  most %4d    seconds at 9600: %.2f  %.2f  %.2f    at 19200: %.2f  %.2f  %.2f\n",
					kind, part.what, half, most, top,
					h19.Seconds(half, 9600), h19.Seconds(most, 9600), h19.Seconds(top, 9600),
					h19.Seconds(half, 19200), h19.Seconds(most, 19200), h19.Seconds(top, 19200))
			}
		}
	}
}

// spot is the value pct per cent of the way up a list.
func spot(list []int, pct int) int {
	sorted := append([]int(nil), list...)
	sort.Ints(sorted)
	return sorted[min(len(sorted)-1, len(sorted)*pct/100)]
}

// h19Fixture writes the H89's offline test scenes: the C arrays every C
// client gets (fixture), and what its rig holds it to. For each scene N,
// FILE.N.cells is the screen's 25 rows of 80 cells with the picture alone
// on it, FILE.N.things the same with what the game stands on a scene that
// is whole (the pin, the golfer at a view's ball, the ball), and FILE.N.aim
// with the aim mark too, as when the shot is ours.
// FILE.cost is, a line a scene, the bytes its client sends the terminal to
// show the picture: the first with the wipe of the screen before it, each
// other over the one before.
func h19Fixture(hole *course.Hole, caps project.Caps, as, name string) {
	fixture(hole, caps, as, name)
	style := &h19.Looks[0]
	head := hole.Tee.Heading(hole.Pin)
	mid := hole.Tee.Add(hole.Pin.Sub(hole.Tee).Mul(0.55))
	green := hole.Pin.Add(course.Dir(hole.Pin.Heading(hole.Tee)).Mul(6))
	cams := []*project.Camera{ // (fixture's four)
		project.View(caps, hole.Tee, head),
		project.View(caps, mid, mid.Heading(hole.Pin)),
		project.Putt(caps, green, hole.Pin),
		project.Map(caps, hole),
	}
	flat := func(scr *h19.Screen) []byte {
		var raw []byte
		for row := range scr.Want {
			raw = append(raw, scr.Want[row][:]...)
		}
		return raw
	}
	term := h19.NewTerm()
	var costs strings.Builder
	for num, cam := range cams {
		scene, _ := h19Scene(hole, caps, cam)
		scr := h19.NewScreen()
		scr.Picture(style, scene.Kind, max(scene.Horizon, -1)&0xFF, scene.Pats, look.H19Cells(scene))
		before := len(term.Out)
		if num == 0 {
			term.Clear() // (the picture takes the screen from the words: counted with the first)
		}
		term.Show(scr)
		fmt.Fprintf(&costs, "%d\n", len(term.Out)-before)
		if err := os.WriteFile(fmt.Sprintf("%s.%d.cells", name, num+1), flat(scr), 0o644); err != nil {
			log.Fatal(err)
		}
		// as the game stands things on a scene that is whole (src/play.c's
		// place): the pin, the golfer at a view's ball, the ball; and, when
		// the shot is ours, the aim mark
		for _, with := range []struct {
			ext string
			aim bool
		}{{"things", false}, {"aim", true}} {
			all := h19.NewScreen()
			look.H19Scene(all, style, scene)
			look.H19Things(all, scene, 0, with.aim && scene.Kind != proto.SkMap)
			if err := os.WriteFile(fmt.Sprintf("%s.%d.%s", name, num+1, with.ext), flat(all), 0o644); err != nil {
				log.Fatal(err)
			}
		}
	}
	if err := os.WriteFile(name+".cost", []byte(costs.String()), 0o644); err != nil {
		log.Fatal(err)
	}
	// the swing gauge alone: the game's level and its cursor (the rig pokes
	// them: test_bar is the level and one, test_cur the cursor's byte)
	var gauges strings.Builder
	for num, pair := range [][2]int{{0, h19.NoMark}, {45, h19.NoMark}, {99, h19.NoMark}, {60, 21}, {60, 0}, {60, -5}, {60, -30}} {
		scr := h19.NewScreen()
		scr.Gauge(h19.GaugeOf(pair[0], pair[1]))
		cursor := 0x80
		if pair[1] != h19.NoMark {
			cursor = pair[1] & 0xFF
		}
		fmt.Fprintf(&gauges, "%d %d\n", pair[0]+1, cursor)
		if err := os.WriteFile(fmt.Sprintf("%s.gauge.%d.cells", name, num+1), flat(scr), 0o644); err != nil {
			log.Fatal(err)
		}
	}
	if err := os.WriteFile(name+".gauge", []byte(gauges.String()), 0o644); err != nil {
		log.Fatal(err)
	}
	fmt.Printf("the terminal's bytes, a scene after the one before: %s", strings.ReplaceAll(costs.String(), "\n", " "))
	fmt.Println()
}
