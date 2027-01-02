// refview draws what a client would show: the reference pictures every
// real client is held to, and the sheets for judging the look.
//
//	refview -course ../courses/sio-springs.json -hole 1 -as atari -o tee.png
//	refview -course ... -hole 4 -as intv -at 120,300 -o mid.png
//	refview -course ... -hole 3 -kind map -as mono -o map.png
//	refview -course ... -sheet out/      (every preset, a few holes)
//	refview -course ... -as a2hgr -screen mono -o green-screen.png
//	refview -course ... -as a2dhgr -words -o whole-screen.png
//	refview -course ... -as cga -set cyan -words -golfer 0 -gauge 60 -o cga.png
package main

import (
	"flag"
	"fmt"
	"image"
	"image/draw"
	"image/png"
	"log"
	"math"
	"os"
	"path/filepath"
	"sort"
	"strings"

	"fujigolf/internal/apple2"
	"fujigolf/internal/course"
	"fujigolf/internal/look"
	"fujigolf/internal/project"
	"fujigolf/internal/proto"
	"fujigolf/internal/sim"
	"fujigolf/internal/view"
)

func main() {
	file := flag.String("course", "", "the course's JSON")
	hole := flag.Int("hole", 1, "the hole, from 1")
	as := flag.String("as", "atari", "the client's preset")
	kind := flag.String("kind", "view", "view, putt or map")
	at := flag.String("at", "", "the ball: x,y yards (default: the tee; putt: 8 yards short of the pin)")
	turn := flag.Float64("turn", 0, "degrees right of the line to the pin")
	out := flag.String("o", "refview.png", "the PNG to write")
	tall := flag.Int("tall", 0, "screen pixels a row (0: fit about 800 wide)")
	screen := flag.String("screen", "", "an Apple II's screen: composite colour by default, rgb or mono; a CoCo 3's: cmp (a composite monitor); a CoCo 1/2's: artifact (PMODE 4, to compare)")
	words := flag.Bool("words", false, "an Apple II's, a Color Computer's or a PC's whole screen: the picture and the rows of words around it")
	golfer := flag.String("golfer", "../gfx/golfer.txt", "the golfer's body, for a Color Computer's whole screen")
	set := flag.String("set", "", "a PC's look: cga's palette (blue, cyan, white), pcjr's fills (solid)")
	pose := flag.Int("pose", -1, "a PC's whole screen: the golfer in this pose (0-4)")
	gauge := flag.Int("gauge", -1, "a PC's whole screen: the swing gauge filled this many rows")
	poses := flag.Bool("poses", false, "a PC's golfer: his five poses on the fairway")
	mark := flag.Int("mark", -128, "a PC's whole screen: the gauge's falling mark, rows above the line")
	sheet := flag.String("sheet", "", "write a sheet of pictures into this folder instead")
	cost := flag.Bool("cost", false, "an H89's bytes down its terminal's line: every view of the built-in courses, new and after the view before")
	fix := flag.String("fixture", "", "write the test scenes for a client as a C header (and FILE.N.slots: what its picture memory should hold)")
	flag.Parse()
	b, err := os.ReadFile(*file)
	if err != nil {
		log.Fatal(err)
	}
	c, err := course.Parse(b)
	if err != nil {
		log.Fatal(err)
	}
	if look.H19(*as) && (*sheet != "" || *cost || *words) {
		h19Main(c, *hole, *kind, *at, *turn, *out, *sheet, *set, *cost)
		return
	}
	if shape := osiShape(*as); shape != nil && (*sheet != "" || *words) {
		osiMain(c, *hole, shape, *kind, *turn, *out, *sheet, *set)
		return
	}
	if look.O2(*as) && *set != "" {
		o2Set(*set)
	}
	if *sheet != "" {
		sheets(c, *sheet, *as)
		return
	}
	if look.H19(*as) {
		*screen = *set // (its look: green, fairway, trees)
	}
	if look.PC(*as) {
		*screen = *set
		pcPose, pcGauge, pcMark = *pose, *gauge, *mark
	}
	if *poses {
		save(*out, look.PCPoses(look.PCMode(*as, *set)))
		return
	}
	if *hole < 1 || *hole > len(c.Holes) {
		log.Fatalf("the course has %d holes", len(c.Holes))
	}
	h := &c.Holes[*hole-1]
	cp, ok := project.Presets[*as]
	if !ok {
		log.Fatalf("no preset %q", *as)
	}
	ball := h.Tee
	if *kind == "putt" {
		ball = h.Pin.Add(course.Dir(h.Pin.Heading(h.Tee)).Mul(8))
	}
	if *at != "" {
		if _, err := fmt.Sscanf(*at, "%f,%f", &ball.X, &ball.Y); err != nil {
			log.Fatal("-at x,y")
		}
	}
	if *fix != "" {
		if look.H19(*as) {
			h19Fixture(h, cp, *as, *fix)
			return
		}
		if look.Intv(*as) {
			intvFixture(h, cp, *fix)
			return
		}
		fixture(h, cp, *as, *fix)
		return
	}
	if look.Intv(*as) && *words {
		img, info := intvShot(*hole, h, cp, *kind, ball, *turn)
		fmt.Println(info)
		save(*out, img)
		return
	}
	if tele, ok := look.Vcs(*as); ok && *words {
		img, info := vcsShot(*hole, h, cp, tele, *kind, ball, *turn)
		fmt.Println(info)
		save(*out, img)
		return
	}
	if look.Studio2(*as) && *words {
		img, info := studio2Shot(*hole, h, cp, *kind, ball, *turn)
		fmt.Println(info)
		save(*out, img)
		return
	}
	if look.Astro(*as) && *words {
		img, info := astroShot(*hole, h, cp, *kind, ball, *turn)
		fmt.Println(info)
		save(*out, img)
		return
	}
	if mode := look.Pmd85(*as); mode != nil && *words {
		img, info := pmd85Shot(mode, *hole, h, cp, *kind, ball, *turn)
		fmt.Println(info)
		save(*out, img)
		return
	}
	if look.ZX(*as) && *words {
		img, info := zxShot(*hole, h, cp, *kind, ball, *turn)
		fmt.Println(info)
		save(*out, img)
		return
	}
	if look.Apple2gs(*as) && *words {
		img, info := gsShot(*hole, h, cp, *kind, ball, *turn)
		fmt.Println(info)
		save(*out, img)
		return
	}
	if look.A78(*as) && *words {
		img, info := a78Shot(*hole, h, cp, *kind, ball, *turn)
		fmt.Println(info)
		save(*out, img)
		return
	}
	if look.Sms(*as) && *words {
		img, info := smsShot(*hole, h, cp, *kind, ball, *turn)
		fmt.Println(info)
		save(*out, img)
		return
	}
	if look.Nes(*as) && *words {
		img, info := nesShot(*hole, h, cp, *kind, ball, *turn)
		fmt.Println(info)
		save(*out, img)
		return
	}
	if look.Arcadia(*as) && *words {
		img, info := arcadiaShot(*hole, h, cp, *kind, ball, *turn)
		fmt.Println(info)
		save(*out, img)
		return
	}
	if look.Chf(*as) && *words {
		img, info := chfShot(*hole, h, cp, *kind, ball, *turn)
		fmt.Println(info)
		save(*out, img)
		return
	}
	if look.O2(*as) && *words {
		img, info := o2Shot(*hole, h, cp, *kind, ball, *turn)
		fmt.Println(info)
		save(*out, img)
		return
	}
	var under []string
	if *words && look.Coco(*as) {
		look.Golfer = golferArt(*golfer)
		under = cocoWords(*as, *kind, *hole, h)
	} else if *words {
		// what the game writes under a tee shot (src/play.c), for the look of it
		under = []string{
			fmt.Sprintf("%-26sWIND 8 ^>", fmt.Sprintf(" HOLE %d  PAR %d  %d YDS", *hole, h.Par, h.Yards())),
			fmt.Sprintf(" YOUR SHOT 1        %d YARDS  TEE", h.Yards()),
			" CLUB DRIVER  230 YARDS",
			" ARROWS: AIM, CLUB  SPACE: SWING  M: MAP",
		}
	}
	img, info := shot(h, cp, *as, *screen, *kind, ball, *turn, *tall, under)
	fmt.Println(info)
	save(*out, img)
}

// golferArt reads the golfer's body (gfx/golfer.txt): 40 rows of 16.
func golferArt(name string) []string {
	b, err := os.ReadFile(name)
	if err != nil {
		return nil
	}
	var rows []string
	for _, l := range strings.Split(string(b), "\n") {
		if len(l) == 16 && strings.Trim(l, ".#") == "" {
			rows = append(rows, l)
		}
	}
	if len(rows) != 40 {
		return nil
	}
	return rows
}

// cocoWords is what the game writes around a shot on a Color Computer
// (src/play.c): the row over the picture, then the rows under it, three of
// 40 letters on the CoCo 3 and six of 32 on the CoCo 1/2.
func cocoWords(as, kind string, hole int, h *course.Hole) []string {
	shot, dist, club, fall, help := "YOUR SHOT 1", fmt.Sprintf("%d YARDS  TEE", h.Yards()), "CLUB 1W  250 YARDS", "", "ARROWS:AIM,CLUB SPACE:SWING"
	switch kind {
	case "putt":
		shot, dist, club, fall = "YOUR SHOT 3", "24 FEET  GREEN", "CLUB PT  THE BAR IS 30 FEET", "\x1f  1.5"
	case "map":
		shot, dist, club, help = "THE HOLE FROM ABOVE", "", "", "M: BACK TO THE BALL"
	}
	if as == "coco3" {
		if fall != "" {
			club = fmt.Sprintf("%-28sFALL %s", club, fall)
		}
		if kind != "map" {
			help = "ARROWS: AIM, CLUB  SPACE: SWING  M: MAP"
		}
		return []string{
			fmt.Sprintf("%-26sWIND 8 \x1c\x1f", fmt.Sprintf(" HOLE %d  PAR %d  %d YDS", hole, h.Par, h.Yards())),
			fmt.Sprintf(" %-19s%s", shot, dist),
			" " + club,
			" " + help,
		}
	}
	if fall != "" {
		fall = "THE GREEN FALLS " + fall
	}
	return []string{
		fmt.Sprintf("%-22sWIND 8 \x1c\x1f", fmt.Sprintf("HOLE %d PAR %d %d YDS", hole, h.Par, h.Yards())),
		" " + shot, " " + dist, " " + club, " " + fall, "", " " + help,
	}
}

// a PC's whole screen (-words): the golfer's pose and the gauge's rows, -1 neither
var pcPose, pcGauge, pcMark = -1, -1, -128

func save(name string, img image.Image) {
	f, err := os.Create(name)
	if err != nil {
		log.Fatal(err)
	}
	defer f.Close()
	if err := png.Encode(f, img); err != nil {
		log.Fatal(err)
	}
}

// shot renders one picture through the whole path a client's bytes take:
// camera, picture, fit, SCENE bytes, decode, paint.
func shot(h *course.Hole, cp project.Caps, as, screen, kind string, ball course.Pt, turn float64, tall int, words []string) (*image.RGBA, string) {
	var cam *project.Camera
	head := ball.Heading(h.Pin) + turn*math.Pi/180
	switch kind {
	case "putt":
		cam = project.Putt(cp, ball, h.Pin)
	case "map":
		cam = project.Map(cp, h)
	default:
		cam = project.View(cp, ball, head)
	}
	fit := project.Fit(project.Render(h, cam, cp, ball.Heading(h.Pin)), cp)
	bytes := fit.Scene()
	sc, err := view.Decode(bytes, cp)
	if err != nil {
		log.Fatal(err)
	}
	if tall == 0 {
		tall = max(1, int(math.Round(800/(float64(cp.W)*float64(cp.Par)/64))))
	}
	info := fmt.Sprintf("%s %s: %dx%d, %d bytes", as, kind, cp.W, cp.H, len(bytes))
	if len(fit.Bands) > 0 {
		info += fmt.Sprintf(", %d bands", len(fit.Bands))
	}
	if len(fit.Cells) > 0 {
		info += fmt.Sprintf(", %d cards", len(fit.Cards))
	}
	if words != nil && look.Apple(as) {
		return look.AppleScreen(as, screen, sc, words, max(1, tall/3)), info
	}
	if words != nil && look.Coco(as) {
		return look.CocoScreen(as, screen, sc, words, max(1, tall/3)), info
	}
	if look.PC(as) {
		m := look.PCMode(as, screen)
		if words != nil { // the whole screen, in its shape on a 4:3 tube
			return look.PCWhole(m, sc, words, pcPose, pcGauge, pcMark).Image(5, 6), info
		}
		img := look.PCScene(m, sc).PictureImage(5, 6)
		if tall < 0 { // a sheet's: half the size
			img = look.Half(img)
		}
		return img, info
	}
	return look.Paint(as, screen, sc, cp, tall), info
}

// sheets writes, for a few holes, every preset's tee view, a mid-hole
// view, a putt and the map, side by side.
// only: that preset alone ("atari", the flag's default: every one).
func sheets(c *course.Course, dir, only string) {
	os.MkdirAll(dir, 0o755)
	var names []string
	for n := range project.Presets {
		if only == "atari" || n == only {
			names = append(names, n)
		}
	}
	sort.Strings(names)
	for _, hn := range []int{2, 3, 5} {
		if hn > len(c.Holes) {
			break
		}
		h := &c.Holes[hn-1]
		// the second picture: where a straight drive ends, or short of a par 3's green
		mid := h.Pin.Add(course.Dir(h.Pin.Heading(h.Tee)).Mul(45))
		if h.Par > 3 {
			best := -1.0
			for a := -0.5; a <= 0.5; a += 0.05 {
				r := sim.Trace(h, h.Tee, sim.LieTee, sim.Swing{Club: 0, Heading: h.Tee.Heading(h.Pin) + a, Power: 1}, sim.Cond{})
				if r.Kind == course.Fairway && r.Total > best {
					best, mid = r.Total, r.End
				}
			}
		}
		// an Apple II's pictures are sheets for each screen it may be seen on
		type sheet struct{ n, screen string }
		var todo []sheet
		for _, n := range names {
			todo = append(todo, sheet{n, ""})
			switch n {
			case "a2hgr": // (a2mono is its fills for such a screen)
				todo = append(todo, sheet{n, apple2.Mono})
			case "a2dhgr":
				todo = append(todo, sheet{n, apple2.RGB})
			case "coco2": // (the other screen it could have used)
				todo = append(todo, sheet{n, look.CocoArtifact})
			case "coco3":
				todo = append(todo, sheet{n, look.CocoComposite})
			}
			if look.PC(n) { // a PC's are a sheet for each of its looks
				for _, set := range look.PCSets(n)[1:] {
					todo = append(todo, sheet{n, set})
				}
				if n == "cga" {
					todo[len(todo)-len(look.PCSets(n))].screen = look.PCSets(n)[0]
				}
			}
		}
		for _, sh := range todo {
			n := sh.n
			cp := project.Presets[n]
			var row []*image.RGBA
			for _, k := range []struct {
				kind string
				ball course.Pt
			}{{"view", h.Tee}, {"view", mid}, {"putt", h.Pin.Add(course.Dir(h.Pin.Heading(h.Tee)).Mul(7))}, {"map", h.Tee}} {
				tall := max(1, int(math.Round(420/(float64(cp.W)*float64(cp.Par)/64))))
				if look.PC(n) {
					tall = -1
				}
				img, info := shot(h, cp, n, sh.screen, k.kind, k.ball, 0, tall, nil)
				fmt.Printf("hole %d %s\n", hn, info)
				row = append(row, img)
			}
			w, tallest := 0, 0
			for _, r := range row {
				w += r.Bounds().Dx() + 8
				tallest = max(tallest, r.Bounds().Dy())
			}
			all := image.NewRGBA(image.Rect(0, 0, w, tallest))
			draw.Draw(all, all.Bounds(), image.White, image.Point{}, draw.Src)
			x := 0
			for _, r := range row {
				draw.Draw(all, r.Bounds().Add(image.Pt(x, 0)), r, image.Point{}, draw.Src)
				x += r.Bounds().Dx() + 8
			}
			if sh.screen != "" {
				n += "-" + sh.screen
			}
			save(filepath.Join(dir, fmt.Sprintf("hole%d-%s.png", hn, n)), all)
		}
	}
}

// shortRows counts, in rows of runs, the rows whose first run is under seven
// dots (a pixel is `dots` of them) and which the next byte repeats.
func shortRows(b []byte, w, dots int) int {
	hits, x, first, short := 0, 0, 0, false
	for i := 0; i < len(b); i++ {
		c := b[i]
		if c&0xF0 == proto.RowRepeat {
			if short {
				hits++
			}
			continue
		}
		n := int(c & 15)
		if n == 0 {
			i++
			n = int(b[i]) + 16
		}
		if x == 0 {
			first = n
		}
		if x += n; x >= w {
			x, short = 0, first*dots < 7
		}
	}
	return hits
}

// the gauge a PC's rig leaves on the picture (tools/dossim/refcheck.py):
// filled this many rows, its falling mark this many above the line
const (
	pcTestGauge = 30
	pcTestMark  = 20
	pcTestPose  = 2 // ...and the pose it stops at on the way through all five
)

// fixture writes the offline test scenes for a client of shape cp: four
// scenes of hole h (the tee, the fairway, a putt, the map) and a drive's
// script, as C arrays, and beside it what each scene's pixels are (a byte
// a pixel: the ink slot for a FamLine client, else the class). For an Apple
// II or a Color Computer, FILE.N.page as well: the bytes its picture
// memory should hold (and for hi-res FILE.N.mono.page: the same with its
// other fills). For a PC, FILE.N.cga, .jr and .vga: each program's screen
// bytes, and beside each the same with what moves on it.
func fixture(h *course.Hole, cp project.Caps, as, name string) {
	head := h.Tee.Heading(h.Pin)
	mid := h.Tee.Add(h.Pin.Sub(h.Tee).Mul(0.55))
	green := h.Pin.Add(course.Dir(h.Pin.Heading(h.Tee)).Mul(6))
	cams := []*project.Camera{
		project.View(cp, h.Tee, head),
		project.View(cp, mid, mid.Heading(h.Pin)),
		project.Putt(cp, green, h.Pin),
		project.Map(cp, h),
	}
	if look.Apple(as) || look.PC(as) || look.Apple2gs(as) {
		// A fifth scene for the Apple II (and the PC, whose fills change
		// down the rows too), whose rows are kept to be drawn
		// again when one repeats: the view, of those around the approach,
		// with the most rows that begin with less than a byte of dots and
		// are then repeated (the fairway's edge running down the picture).
		dots := 4 // double hi-res: four dots a pixel
		if cp.Family == proto.FamPal {
			dots = 1
		}
		if look.PC(as) || look.Apple2gs(as) { // CGA: four pixels a byte; the IIgs two
			dots = 2
		}
		var best *project.Camera
		most := -1
		for d := 30.0; d <= 200; d += 10 {
			for turn := -0.3; turn <= 0.3; turn += 0.06 {
				at := h.Pin.Add(course.Dir(h.Pin.Heading(h.Tee)).Mul(d))
				cam := project.View(cp, at, at.Heading(h.Pin)+turn)
				b := project.Fit(project.Render(h, cam, cp, head), cp).Scene()
				if n := shortRows(b[proto.SceneHdr:], cp.W, dots); n > most {
					best, most = cam, n
				}
			}
		}
		fmt.Printf("scene 5: %d rows begin short and repeat\n", most)
		cams = append(cams, best)
	}
	f, err := os.Create(name)
	if err != nil {
		log.Fatal(err)
	}
	defer f.Close()
	fmt.Fprintf(f, "/* GENERATED by `make fixture` (refview -fixture): the test scenes. */\n")
	array := func(n string, b []byte) {
		fmt.Fprintf(f, "static const unsigned char %s[%d] = {", n, len(b))
		for i, v := range b {
			if i%20 == 0 {
				fmt.Fprintf(f, "\n   ")
			}
			fmt.Fprintf(f, " %d,", v)
		}
		fmt.Fprintf(f, "\n};\n")
	}
	var first *project.Picture
	for i, cam := range cams {
		fit := project.Fit(project.Render(h, cam, cp, head), cp)
		if i == 0 {
			first = fit.Picture
		}
		b := fit.Scene()
		b[0] = byte(i + 1)
		array(fmt.Sprintf("fx_scene%d", i+1), b)
		px := fit.Pix
		if fit.Slot != nil {
			px = fit.Slot
		}
		if err := os.WriteFile(fmt.Sprintf("%s.%d.slots", name, i+1), px, 0o644); err != nil {
			log.Fatal(err)
		}
		if look.Apple(as) {
			page := look.ApplePage(as, fit.Pix, cp.W, cp.H, cam.Kind == proto.SkMap)
			if err := os.WriteFile(fmt.Sprintf("%s.%d.page", name, i+1), page, 0o644); err != nil {
				log.Fatal(err)
			}
			if as == "a2hgr" { // the same scene in the fills for a screen of one colour
				page = look.ApplePage("a2mono", fit.Pix, cp.W, cp.H, cam.Kind == proto.SkMap)
				if err := os.WriteFile(fmt.Sprintf("%s.%d.mono.page", name, i+1), page, 0o644); err != nil {
					log.Fatal(err)
				}
			}
		}
		if look.Coco(as) {
			page := look.CocoPage(as, fit.Pix, cp.W, cp.H, cam.Kind == proto.SkMap)
			if err := os.WriteFile(fmt.Sprintf("%s.%d.page", name, i+1), page, 0o644); err != nil {
				log.Fatal(err)
			}
		}
		if shape := osiShape(as); shape != nil {
			sc, err := view.Decode(b, cp)
			if err != nil {
				log.Fatal(err)
			}
			osiFixture(shape, sc, fmt.Sprintf("%s.%d", name, i+1))
		}
		if look.PC(as) {
			// what each of the three programs' screens should hold: the
			// picture's rows as that screen packs them (FILE.N.cga, .jr, .vga)
			sc, err := view.Decode(b, cp)
			if err != nil {
				log.Fatal(err)
			}
			for _, v := range []string{"cga", "pcjr", "vga"} {
				m := look.PCMode(v, "")
				if err := os.WriteFile(fmt.Sprintf("%s.%d.%s", name, i+1, m.Ver), look.PCBytes(m, sc.Pix, sc.Horizon, sc.Kind), 0o644); err != nil {
					log.Fatal(err)
				}
				// ...and with what moves on it, as the test build shows it:
				// the things at rest, the golfer at the top of his swing,
				// with the gauge, with the aim mark
				for _, w := range []struct {
					ext         string
					pose        int
					aim         bool
					gauge, mark int
				}{{"things", 0, false, -1, 0}, {"pose", pcTestPose, false, -1, 0},
					{"bar", 0, false, pcTestGauge, pcTestMark}, {"aim", 0, true, -1, 0}} {
					rows := look.PCRows(look.PCClient(m, sc, w.pose, w.aim, w.gauge, w.mark))
					if err := os.WriteFile(fmt.Sprintf("%s.%d.%s.%s", name, i+1, m.Ver, w.ext), rows, 0o644); err != nil {
						log.Fatal(err)
					}
				}
			}
		}
		fmt.Printf("scene %d: %d bytes, %d bands\n", i+1, len(b), len(fit.Bands))
	}
	res := sim.Shot(h, h.Tee, sim.LieTee, sim.Swing{Club: 0, Heading: head, Power: 1}, sim.Cond{Seed: 1})
	segs := project.Script(first, res, cp, false)
	array("fx_script", segs[0])
	// where the reference player leaves the ball when that segment is
	// played: a client's rig holds its own to it
	if fr, err := view.Play(segs[:1]); err == nil && len(fr) > 0 {
		last := fr[len(fr)-1]
		end := fmt.Sprintf("%d %d %d %d\n", last.X, last.Y, last.Size, len(fr))
		if err := os.WriteFile(name+".end", []byte(end), 0o644); err != nil {
			log.Fatal(err)
		}
	}
	fmt.Fprintf(f, "#define FX_SCENES %d\n", len(cams))
	var names, sizes []string
	for i := range cams {
		names = append(names, fmt.Sprintf("fx_scene%d", i+1))
		sizes = append(sizes, fmt.Sprintf("sizeof(fx_scene%d)", i+1))
	}
	fmt.Fprintf(f, "static const unsigned char *const fx_scenes[] = { %s };\n", strings.Join(names, ", "))
	fmt.Fprintf(f, "static const unsigned int fx_lens[] = { %s };\n", strings.Join(sizes, ", "))
}
