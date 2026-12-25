package main

import (
	"fmt"
	"log"
	"math/rand"
	"os"
	"path/filepath"
	"strings"

	"fujigolf/internal/chf"
	"fujigolf/internal/look"
	"fujigolf/internal/project"
	"fujigolf/internal/proto"
	"fujigolf/internal/view"
)

// A walk holds the client's things (p_hole.inc HTEST draws one) to the
// model's: on scene after scene the golfer, the ball, the aim mark and the
// gauge come, move and go at random, and after each the screen must be the
// one the model draws from nothing with the same things on it.
type walk struct {
	sc           *view.Scene
	pinned       bool
	pose, seat   int // pose -1: nobody
	ball, shadow [2]int
	size         int
	aim          bool
	quarter, row int
	gauge        bool
	level, mark  int
	falling      bool
}

const noGauge = chf.GaugeW + chf.GaugeStrip

func (wk *walk) screen() *chf.Screen {
	scr := chf.NewScreen()
	scr.Picture(wk.sc.Pix, wk.sc.Kind, wk.sc.Horizon)
	if wk.pinned {
		scr.Pin(wk.sc.PinX, wk.sc.PinY, wk.sc.PinH)
	}
	scr.Golfer(wk.pose, wk.sc.BallX, wk.sc.BallY, wk.seat)
	if wk.aim {
		scr.Aim(wk.quarter, wk.row)
	}
	scr.Ball(wk.ball[0], wk.ball[1], wk.size, wk.shadow[1])
	if wk.gauge {
		scr.Gauge(wk.level, wk.mark, wk.falling)
	}
	return scr
}

// clear says the ball is well away from what else moves: the game never has
// it over the aim mark or the gauge, nor the golfer moving under it.
func (wk *walk) clear(left, top, wide, tall int) bool {
	if wk.size == 0 {
		return true
	}
	hit := func(col, row int) bool {
		return col+1 >= left && col < left+wide && row >= top && row-1 < top+tall
	}
	return !hit(wk.ball[0], wk.ball[1]) && !hit(wk.ball[0], wk.shadow[1])
}

func (wk *walk) aimBox() (left, top, wide, tall int) {
	left, top = wk.quarter/4-chf.AimW/2, max(wk.row-chf.AimOver, len(chf.AimArt)-1)-len(chf.AimArt)+1
	if wk.sc.Kind == proto.SkPutt {
		top = wk.row + chf.AimOff
	}
	return left, top, chf.AimW, len(chf.AimArt)
}

// step makes one change and says how the client is told of it: HTEST's
// command and its four registers.
func (wk *walk) step(rnd *rand.Rand) string {
	put := func(cmd int, regs ...int) string {
		text := fmt.Sprintf("thing %d", cmd)
		for _, reg := range regs {
			text += fmt.Sprintf(" %d", reg&255)
		}
		return text
	}
	for {
		switch rnd.Intn(6) {
		case 0: // the golfer
			if wk.sc.Kind != proto.SkView || wk.sc.BallX < 0 {
				continue
			}
			left, top := chf.GolferAt(wk.sc.BallX, wk.sc.BallY)
			if !wk.clear(left, top, chf.GolferW, chf.GolferRows) {
				continue
			}
			wk.pose = rnd.Intn(chf.GolferPoses+1) - 1
			if rnd.Intn(3) == 0 {
				wk.seat = rnd.Intn(8)
			}
			pose := wk.pose
			if pose < 0 {
				pose = chf.GolferPoses
			}
			return put(2, pose, wk.seat)
		case 1, 2: // the ball
			was := *wk
			if near := rnd.Intn(4); near > 0 && wk.size > 0 {
				wk.ball[0] += rnd.Intn(5) - 2
				wk.ball[1] += rnd.Intn(5) - 2
				wk.shadow[1] += rnd.Intn(3) - 1
			} else {
				wk.ball = [2]int{rnd.Intn(chf.PicW+6) - 3, rnd.Intn(chf.PicH+6) - 3}
				wk.shadow[1] = wk.ball[1] + rnd.Intn(4)
			}
			if rnd.Intn(4) == 0 {
				wk.shadow[1] = -1
			}
			wk.size = rnd.Intn(4)
			if wk.aim && !wk.clear(wk.aimBox()) || wk.gauge && !wk.clear(0, 0, noGauge, chf.PicH) {
				*wk = was
				continue
			}
			return put(3, wk.size, wk.ball[0], wk.ball[1], wk.shadow[1])
		case 3, 4: // the aim mark
			if wk.sc.Kind == proto.SkMap {
				continue
			}
			was := *wk
			if wk.aim && rnd.Intn(8) == 0 {
				wk.aim = false
				return put(5)
			}
			if wk.aim && rnd.Intn(4) > 0 {
				wk.quarter = max(0, min(4*chf.PicW-1, wk.quarter+rnd.Intn(81)-40))
			} else {
				wk.quarter, wk.row = rnd.Intn(4*chf.PicW), rnd.Intn(chf.PicH)
			}
			wk.aim = true
			left, top, wide, tall := wk.aimBox()
			body, head := chf.GolferAt(wk.sc.BallX, wk.sc.BallY)
			golfer := wk.sc.Kind == proto.SkView &&
				left < body+chf.GolferW && left+wide > body && top < head+chf.GolferRows && top+tall > head
			if !wk.clear(left, top, wide, tall) || golfer || wk.gauge && left < noGauge {
				*wk = was
				continue
			}
			if wk.sc.Kind == proto.SkPutt {
				return put(4, left, top, 1)
			}
			return put(4, left, top+tall-1, -1)
		default: // the gauge
			was := *wk
			if wk.gauge && rnd.Intn(8) == 0 {
				wk.gauge = false
				return put(7)
			}
			wk.gauge = true
			if rnd.Intn(4) == 0 {
				wk.level = rnd.Intn(chf.GaugeMax + 1)
			} else {
				wk.level = max(0, min(chf.GaugeMax, wk.level+rnd.Intn(21)-10))
			}
			wk.falling = rnd.Intn(3) > 0
			wk.mark = rnd.Intn(chf.GaugeMax+chf.GaugeLow+1) - chf.GaugeLow
			if left, _, _, _ := wk.aimBox(); !wk.clear(0, 0, noGauge, chf.PicH) || wk.aim && left < noGauge {
				*wk = was
				continue
			}
			at := -1
			if wk.falling {
				at = chf.GaugeRow(wk.mark)
			}
			return put(6, wk.level, at)
		}
	}
}

// writeWalks writes DIR/things.txt, a scenario for tools/chfsim, and the
// screens it holds the client's to.
func writeWalks(dir, courses string, scenes, steps int) {
	if err := os.MkdirAll(dir, 0o755); err != nil {
		log.Fatal(err)
	}
	files, err := filepath.Glob(filepath.Join(courses, "*.json"))
	if err != nil || len(files) == 0 {
		log.Fatalf("no courses in %s", courses)
	}
	caps := project.Presets["chf"]
	rnd := rand.New(rand.NewSource(15))
	var text strings.Builder
	count := 0
	same := func(wk *walk) {
		name := filepath.Join(dir, fmt.Sprintf("%05d.vram", count))
		save(name, look.ChfMemory(wk.screen()))
		fmt.Fprintf(&text, "same %s\n", name)
		count++
	}
	text.WriteString("test 1\nwait 5\n")
	for num := 0; num < scenes; num++ {
		crs := load(files[rnd.Intn(len(files))])
		hole := &crs.Holes[rnd.Intn(len(crs.Holes))]
		shots := views(hole, caps)
		shot := shots[num%len(shots)]
		scene := project.Fit(project.Render(hole, shot.cam, caps, shot.head), caps).Scene()
		scene[proto.SnSV] = uint8(num%255 + 1)
		got, err := view.Decode(scene, caps)
		if err != nil {
			log.Fatal(err)
		}
		name := filepath.Join(dir, fmt.Sprintf("%05d.scn", num))
		save(name, scene)
		wk := &walk{sc: got, pose: -1, row: got.AimRow}
		fmt.Fprintf(&text, "feed %s\n", name)
		same(wk)
		wk.pinned = true
		fmt.Fprintf(&text, "thing 1 %d %d 0 %d\n", got.PinX&255, got.PinY, got.PinH)
		same(wk)
		for idx := 0; idx < steps; idx++ {
			fmt.Fprintln(&text, wk.step(rnd))
			same(wk)
		}
	}
	text.WriteString("vcheck\n")
	save(filepath.Join(dir, "things.txt"), []byte(text.String()))
	fmt.Printf("chfgen: %d screens over %d scenes\n", count, scenes)
}
