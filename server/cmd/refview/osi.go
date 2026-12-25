package main

import (
	"fmt"
	"image"
	"log"
	"os"
	"path/filepath"
	"strings"

	"fujigolf/internal/course"
	"fujigolf/internal/look"
	"fujigolf/internal/osi"
	"fujigolf/internal/project"
	"fujigolf/internal/proto"
	"fujigolf/internal/sim"
	"fujigolf/internal/view"
)

// The Challenger 1P: whole screens (-words) and checkpoint sheets
// (-sheet DIR), -set NAME a look.

func osiShape(as string) *osi.Shape {
	return osi.ShapeNamed(strings.TrimPrefix(as, "osi"))
}

func osiScreen(hole *course.Hole, num int, shape *osi.Shape, style *osi.Look, kind string, ball course.Pt, turn float64, pose, level, mark int) (*osi.Screen, int) {
	caps := project.OsiCaps(shape)
	raw := project.Fit(project.Render(hole, h19Camera(hole, caps, kind, ball, turn), caps, hole.Tee.Heading(hole.Pin)), caps).Scene()
	scene, err := view.Decode(raw, caps)
	if err != nil {
		log.Fatal(err)
	}
	scr := osi.NewScreen(shape, style.Color)
	look.OsiScene(scr, style, scene)
	if scene.PinH > 0 {
		scr.Pin(scene.PinX, scene.PinY, scene.PinH)
	}
	if kind != "map" && pose >= 0 {
		if kind == "view" {
			scr.Man(pose, scene.BallX, scene.BallY)
		}
		scr.Aim(scene.AimX, scene.AimRow)
	}
	scr.Ball(scene.BallX, scene.BallY, map[string]int{"view": 2, "putt": 2, "map": 1}[kind])
	if level >= 0 {
		scr.Gauge(level, mark)
	}
	bar := uint8(osi.Plain)
	if style.Color {
		bar = osi.Cyan | osi.Invert
	}
	lines := map[int]string{0: fmt.Sprintf("HOLE %d PAR %d %dY", num, hole.Par, hole.Yards()),
		20: "THOM      SHOT 1 TEE", 21: fmt.Sprintf("%d YDS  1 WOOD 250", hole.Yards()), 23: "O P:AIM Q A:CLUB SPC:HIT"}
	wind := "WIND 8>"
	if kind == "putt" {
		lines[20], lines[21] = "THOM      SHOT 3 GREEN", "21 FEET  PUTTER 30 FT"
	}
	if shape.Rows == 12 {
		lines = map[int]string{0: fmt.Sprintf("HOLE %d  PAR %d  %d YDS", num, hole.Par, hole.Yards()),
			10: fmt.Sprintf("THOM  SHOT 1  TEE  %d YDS  1 WOOD 250", hole.Yards()), 11: "O P: AIM  Q A: CLUB  SPACE: SWING  M: MAP"}
		if kind == "putt" {
			lines[10] = "THOM  SHOT 3  GREEN  21 FEET  PUTTER 30 FEET"
		}
	}
	if shape.Rows != 12 {
		wind = "8>"
	}
	lines[0] += strings.Repeat(" ", shape.Cols-len(lines[0])-len(wind)) + wind
	for row, line := range lines {
		hue := uint8(osi.Plain)
		if row == 0 {
			hue = bar
		}
		scr.Text(row, 0, line, hue)
	}
	return scr, len(raw)
}

func osiMain(crs *course.Course, num int, shape *osi.Shape, kind string, turn float64, out, sheet, set string) {
	rom, err := look.OsiROM()
	if err != nil {
		log.Fatalf("the C1P's character ROM: %v", err)
	}
	if sheet == "" {
		style := osi.LookNamed(set)
		if style == nil {
			style = &osi.Looks[0]
		}
		hole := &crs.Holes[num-1]
		ball := hole.Tee
		if kind == "putt" {
			ball = hole.Pin.Add(course.Dir(hole.Pin.Heading(hole.Tee)).Mul(8))
		}
		scr, size := osiScreen(hole, num, shape, style, kind, ball, turn, 0, -1, osi.NoMark)
		fmt.Printf("%d scene bytes\n", size)
		save(out, look.OsiPaint(scr, rom))
		return
	}
	os.MkdirAll(sheet, 0o755)
	for idx := range osi.Looks {
		style := &osi.Looks[idx]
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
			for _, shot := range []struct {
				kind        string
				ball        course.Pt
				level, mark int
			}{{"view", hole.Tee, -1, osi.NoMark}, {"view", mid, 60, 21}, {"putt", green, -1, osi.NoMark}, {"map", hole.Tee, -1, osi.NoMark}} {
				scr, size := osiScreen(hole, num, shape, style, shot.kind, shot.ball, 0, 0, shot.level, shot.mark)
				fmt.Printf("hole %d %s %s %s: %d scene bytes\n", num, shape.Name, style.Name, shot.kind, size)
				row = append(row, look.OsiPaint(scr, rom))
			}
			save(filepath.Join(sheet, fmt.Sprintf("hole%d-%s-%s.png", num, shape.Name, style.Name)), beside(row))
		}
	}
}

// osiFixture writes what the screen's memory should hold for a test scene
// (tools/osirig/refcheck.py): NAME.color or .mono, then .pic (the picture
// alone), .pose0 to .pose4 (what stands on it, the golfer in each pose),
// .aim (and the aim mark) and .bar (and the gauge); each the characters of
// the picture's rows, then their colours.
func osiFixture(shape *osi.Shape, scene *view.Scene, name string) {
	for _, set := range []string{"night", "mono"} {
		style := osi.LookNamed(set)
		dump := func(ext string, pose int, aim, bar bool) {
			scr := osi.NewScreen(shape, style.Color)
			look.OsiScene(scr, style, scene)
			if pose >= 0 {
				if scene.PinH > 0 {
					scr.Pin(scene.PinX, scene.PinY, scene.PinH)
				}
				if scene.Kind == proto.SkView {
					scr.Man(pose, scene.BallX, scene.BallY)
				}
				if aim {
					scr.Aim(scene.AimX, scene.AimRow)
				}
				if scene.Kind != proto.SkMap {
					scr.Ball(scene.BallX, scene.BallY, 2)
				}
			}
			if bar {
				scr.Gauge(osiTestGauge, osiTestMark)
			}
			from := shape.PicRow * shape.Cols
			cells := scr.Want[from : from+shape.PicRws*shape.Cols]
			var raw []byte
			for _, cell := range cells {
				raw = append(raw, cell.Glyph)
			}
			for _, cell := range cells {
				raw = append(raw, cell.Hue)
			}
			kind := map[string]string{"night": "color", "mono": "mono"}[set]
			if err := os.WriteFile(name+"."+kind+"."+ext, raw, 0o644); err != nil {
				log.Fatal(err)
			}
		}
		dump("pic", -1, false, false)
		for pose := 0; pose < 5; pose++ {
			dump(fmt.Sprintf("pose%d", pose), pose, false, false)
		}
		dump("aim", 0, true, false)
		dump("bar", 0, false, true)
	}
}

// the gauge the rig leaves on the picture: filled this many rows, its
// falling mark this many above the line
const osiTestGauge, osiTestMark = 61, -7
