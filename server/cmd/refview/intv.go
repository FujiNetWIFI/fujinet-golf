package main

import (
	"flag"
	"fmt"
	"image"
	"log"
	"math"
	"os"
	"strconv"
	"strings"

	"fujigolf/internal/course"
	"fujigolf/internal/intv"
	"fujigolf/internal/look"
	"fujigolf/internal/project"
	"fujigolf/internal/proto"
	"fujigolf/internal/sim"
	"fujigolf/internal/view"
)

// -with: what an Intellivision's whole screen (-as intv -words) shows
// besides the picture and its words.
var with = flag.String("with", "", "an Intellivision's whole screen also shows: golfer=POSE gauge=LEVEL mark=HEIGHT seat=N (another seat's shot) msg=TEXT yards=N clock=SECONDS spot=drive (the ball where a drive ends)")

// intvShot is the Intellivision's whole screen for one picture of a hole:
// the header, the picture with what stands on it, the row of words. The
// console's own letters come from its GROM (intv.GROM).
func intvShot(hole int, h *course.Hole, cp project.Caps, kind string, ball course.Pt, turn float64) (*image.RGBA, string) {
	opt := map[string]string{}
	for _, word := range strings.Fields(strings.ReplaceAll(*with, ",", " ")) {
		key, val, _ := strings.Cut(word, "=")
		opt[key] = val
	}
	num := func(key string, def int) int {
		if val, err := strconv.Atoi(opt[key]); err == nil {
			return val
		}
		return def
	}
	if opt["spot"] == "drive" { // where a straight drive from the tee comes to rest on the fairway
		best := -1.0
		for off := -0.5; off <= 0.5; off += 0.05 {
			res := sim.Trace(h, h.Tee, sim.LieTee, sim.Swing{Club: 0, Heading: h.Tee.Heading(h.Pin) + off, Power: 1}, sim.Cond{})
			if res.Kind == course.Fairway && res.Total > best {
				best, ball = res.Total, res.End
			}
		}
	}
	var cam *project.Camera
	switch kind {
	case "putt":
		cam = project.Putt(cp, ball, h.Pin)
	case "map":
		cam = project.Map(cp, h)
	default:
		cam = project.View(cp, ball, ball.Heading(h.Pin)+turn*math.Pi/180)
	}
	fit := project.Fit(project.Render(h, cam, cp, ball.Heading(h.Pin)), cp)
	bytes := fit.Scene()
	sc, err := view.Decode(bytes, cp)
	if err != nil {
		log.Fatal(err)
	}
	scr, err := look.IntvScreen(sc)
	if err != nil {
		log.Fatal(err)
	}
	grom, err := intv.GROM()
	if err != nil {
		log.Fatalf("the console's letters: %v (INTV_GROM names the file, or JZINTV_DIR the jzIntv tree)", err)
	}

	scr.Header(hole, h.Par, 12, 1, num("clock", -1))
	dist := int(math.Round(ball.Dist(h.Pin)))
	lie, lieName := 0, "TEE"
	if ball != h.Tee {
		switch h.At(ball.X, ball.Y) {
		case course.Fairway:
			lie, lieName = 1, "FAIRWAY"
		case course.Sand:
			lie, lieName = 3, "SAND"
		case course.Green:
			lie, lieName = 4, "GREEN"
		default:
			lie, lieName = 2, "ROUGH"
		}
	}
	club := 0 // the longest club that does not carry past the pin
	for club < sim.Putter-1 && int(sim.Clubs[club].Carry) > dist+10 {
		club++
	}
	name, carry := sim.Clubs[club].Name, int(sim.Clubs[club].Carry)
	seat, other := num("seat", 0), opt["seat"] != ""
	switch {
	case kind == "map":
		scr.Text(intv.WordsRow, 0, intv.White, intv.Black, "THE HOLE FROM ABOVE")
	case opt["msg"] != "":
		scr.WordsMessage(seat, strings.ReplaceAll(opt["msg"], "_", " "), num("yards", 0))
	case other:
		scr.WordsOther(seat, "THOM", dist, false, lie, lieName)
	case kind == "putt":
		scr.WordsPutt(sim.Clubs[sim.Putter].Name, 20, int(math.Round(ball.Dist(h.Pin)*3)), 3, 25)
	default:
		scr.WordsMine(name, carry, dist, lie, lieName)
	}
	if kind != "map" {
		pose := num("golfer", 0)
		if level, asked := opt["gauge"]; asked {
			rows, _ := strconv.Atoi(level)
			mark, falling := opt["mark"]
			scr.Gauge(rows, num("mark", 0), falling && mark != "")
			power := rows * rows / (intv.GaugeFull * intv.GaugeFull / 100)
			scr.WordsPower(name, carry, power)
			if _, set := opt["golfer"]; !set {
				pose = 0
				if rows > 20 {
					pose = 1
				}
				if rows > 60 {
					pose = 2
				}
			}
		} else if !other && opt["msg"] == "" {
			scr.Aim(sc.AimX, sc.AimRow, kind == "putt")
		}
		if kind == "view" && sc.BallX >= 0 {
			scr.Golfer(pose, sc.BallX, sc.BallY, intv.Seat[seat])
		}
	}
	info := fmt.Sprintf("intv %s: whole screen, scene %d bytes, %d cards", kind, len(bytes), len(fit.Cards))
	return scr.Image(grom, 0, intv.Rows-1, 6, 7, 8), info
}

// intvFixture writes the Intellivision's offline test scenes: five scenes of
// hole h (the tee, the fairway, a putt, the map, the fairway turned) and a
// drive's script as IntyBASIC DATA, two bytes a word (the first in the low
// byte), in the file `name`; beside it, where the reference player leaves
// the ball (name.end) and, for each scene, what the console's screen should
// hold once it is drawn and its things are placed (name.N.stic: the display
// words, GRAM, the MOBs' registers, the border, and how many of the pool's
// cards it loaded), which tools/intvsim/refcheck.py holds the console to.
func intvFixture(h *course.Hole, cp project.Caps, name string) {
	head := h.Tee.Heading(h.Pin)
	mid := h.Tee.Add(h.Pin.Sub(h.Tee).Mul(0.55))
	green := h.Pin.Add(course.Dir(h.Pin.Heading(h.Tee)).Mul(6))
	cams := []*project.Camera{
		project.View(cp, h.Tee, head),
		project.View(cp, mid, mid.Heading(h.Pin)),
		project.Putt(cp, green, h.Pin),
		project.Map(cp, h),
		project.View(cp, mid, mid.Heading(h.Pin)+0.35),
	}
	var text strings.Builder
	fmt.Fprintf(&text, "' GENERATED by `make fixture-intv` (refview -as intv -fixture): the test scenes.\n")
	data := func(label string, raw []byte) {
		fmt.Fprintf(&text, "%s:", label)
		for pos := 0; pos < len(raw); pos += 2 {
			word := int(raw[pos])
			if pos+1 < len(raw) {
				word |= int(raw[pos+1]) << 8
			}
			if pos%32 == 0 {
				fmt.Fprintf(&text, "\n    DATA %d", word)
			} else {
				fmt.Fprintf(&text, ", %d", word)
			}
		}
		fmt.Fprintf(&text, "\n")
	}
	var first *project.Picture
	var lens []string
	for num, cam := range cams {
		fit := project.Fit(project.Render(h, cam, cp, head), cp)
		if num == 0 {
			first = fit.Picture
		}
		raw := fit.Scene()
		raw[0] = byte(num + 1)
		data(fmt.Sprintf("fx_scene%d", num+1), raw)
		lens = append(lens, fmt.Sprint(len(raw)))
		sc, err := view.Decode(raw, cp)
		if err != nil {
			log.Fatal(err)
		}
		scr, err := look.IntvScreen(sc)
		if err != nil {
			log.Fatal(err)
		}
		if sc.Kind == proto.SkView && sc.BallX >= 0 { // as the game places a view: the golfer at address
			scr.Golfer(0, sc.BallX, sc.BallY, intv.Seat[0])
		}
		if err := os.WriteFile(fmt.Sprintf("%s.%d.stic", name, num+1), []byte(scr.Dump(len(fit.Cards))), 0o644); err != nil {
			log.Fatal(err)
		}
		fmt.Printf("scene %d: %d bytes, %d cards\n", num+1, len(raw), len(fit.Cards))
	}
	fmt.Fprintf(&text, "    CONST FX_SCENES = %d\nfx_lens:\n    DATA %s\n", len(cams), strings.Join(lens, ", "))
	var tabs []string
	for num := range cams {
		tabs = append(tabs, fmt.Sprintf("VARPTR fx_scene%d(0)", num+1))
	}
	fmt.Fprintf(&text, "fx_tab:\n    DATA %s\n", strings.Join(tabs, ", "))
	res := sim.Shot(h, h.Tee, sim.LieTee, sim.Swing{Club: 0, Heading: head, Power: 1}, sim.Cond{Seed: 1})
	segs := project.Script(first, res, cp, false)
	data("fx_script", segs[0])
	fmt.Fprintf(&text, "    CONST FX_SCRIPT_LEN = %d\n", len(segs[0]))
	if frames, err := view.Play(segs[:1]); err == nil && len(frames) > 0 {
		last := frames[len(frames)-1]
		end := fmt.Sprintf("%d %d %d %d\n", last.X, last.Y, last.Size, len(frames))
		if err := os.WriteFile(name+".end", []byte(end), 0o644); err != nil {
			log.Fatal(err)
		}
	}
	if err := os.WriteFile(name, []byte(text.String()), 0o644); err != nil {
		log.Fatal(err)
	}
}
