// gscheck holds the Apple IIgs's screen memory to internal/apple2gs, which
// refview draws with. It writes a script of things to ask of a test build
// (src/apple2gs/gstest.c), at random from a seed, for tools/gsrig; and
// after that has run, checks every screen it dumped, all 32K of it: each
// pixel, each line's palette, each palette's colours.
//
//	gscheck -dir OUT -scenes ../src/apple2gs/test/fixture.h -make [-seed N] [-each N]
//	gscheck -dir OUT -scenes ../src/apple2gs/test/fixture.h
//	gscheck -live OUT/*.live
//	gscheck -title DUMP -scenes ../src/apple2gs/test/fixture.h
package main

import (
	"encoding/json"
	"flag"
	"fmt"
	"log"
	"math/rand"
	"os"
	"path/filepath"
	"regexp"
	"strconv"
	"strings"

	"fujigolf/internal/apple2gs"
	"fujigolf/internal/ibmpc"
	"fujigolf/internal/look"
	"fujigolf/internal/project"
	"fujigolf/internal/proto"
	"fujigolf/internal/view"
)

// Ask is one thing asked: gt's bytes.
type Ask struct {
	Op, Scene, Seed                  int
	PinX, PinY, PinH                 int
	BallX, BallY, Size, Shadow       int
	AimQ, AimRow, Pose, GolfX, GolfY int
	Bar, Level, Mark                 int
}

// scenes is the fixture's, from its C.
func scenes(name string) (out [][]byte) {
	text, err := os.ReadFile(name)
	if err != nil {
		log.Fatal(err)
	}
	for _, hit := range regexp.MustCompile(`(?s)fx_scene\d+\[\d+\] = \{(.*?)\}`).FindAllStringSubmatch(string(text), -1) {
		var list []byte
		for _, val := range regexp.MustCompile(`\d+`).FindAllString(hit[1], -1) {
			num, _ := strconv.Atoi(val)
			list = append(list, byte(num))
		}
		out = append(out, list)
	}
	return out
}

func write(dir string, seed int64, each, count int) {
	rnd := rand.New(rand.NewSource(seed))
	var asks []Ask
	var out strings.Builder
	fmt.Fprintf(&out, "until @gt_up 0x5A 3000\nwait 30\n")
	ask := func(one Ask, bytes ...int) {
		for idx, val := range bytes {
			fmt.Fprintf(&out, "poke @gt+%d %d\n", idx+1, val&255)
		}
		fmt.Fprintf(&out, "poke @gt %d\nuntil @gt 0 600\n", one.Op)
		num := len(asks)
		fmt.Fprintf(&out, "dump %d.page 0xE12000 0x8000\ndump %d.words @words 160\n", num, num)
		if one.Op == 3 || one.Op == 4 {
			fmt.Fprintf(&out, "dump %d.cells @cells 960\ndump %d.pals @cell_pal 24\n", num, num)
		}
		asks = append(asks, one)
	}
	for scene := 0; scene < count; scene++ {
		now := Ask{Op: 1, Scene: scene}
		ask(now, scene, []int{121, 1, 7, 200, 64}[scene%5])
		for idx := 0; idx < each; idx++ {
			one := now
			one.Op = 2
			if idx == 0 || rnd.Intn(3) == 0 {
				one.PinX, one.PinY, one.PinH = rnd.Intn(330), rnd.Intn(172), rnd.Intn(90)
			}
			if idx == 0 || rnd.Intn(2) == 0 {
				one.BallX, one.BallY, one.Size, one.Shadow = rnd.Intn(324), 3+rnd.Intn(168), rnd.Intn(5), rnd.Intn(172)
				if rnd.Intn(3) == 0 {
					one.Shadow = 255
				}
			}
			if idx == 0 || rnd.Intn(3) == 0 {
				one.AimQ, one.AimRow = rnd.Intn(1280), rnd.Intn(172)
			}
			if idx == 0 || rnd.Intn(3) == 0 {
				one.GolfX, one.GolfY = rnd.Intn(358), rnd.Intn(172)
			}
			one.Pose = rnd.Intn(6)
			if rnd.Intn(3) == 0 {
				one.Bar = 1 - now.Bar
			}
			one.Level, one.Mark = rnd.Intn(105), rnd.Intn(150)-40
			if rnd.Intn(3) == 0 {
				one.Mark = -128
			}
			ask(one, one.PinX, one.PinX>>8, one.PinY, one.PinH, one.BallX, one.BallX>>8, one.BallY, one.Size, one.Shadow,
				one.AimQ, one.AimQ>>8, one.AimRow, one.Pose, one.GolfX, one.GolfX>>8, one.GolfY, one.Bar, one.Level, one.Mark)
			now = one
		}
		ask(Ask{Op: 3}, rnd.Intn(256))
		for idx := 0; idx < 6; idx++ {
			ask(Ask{Op: 4}, rnd.Intn(256))
		}
		now.Op = 5
		ask(now)
	}
	save(filepath.Join(dir, "asks.txt"), []byte(out.String()))
	list, _ := json.Marshal(asks)
	save(filepath.Join(dir, "asks.json"), list)
	fmt.Printf("gscheck: %d screens to ask for\n", len(asks))
}

func save(name string, list []byte) {
	if err := os.WriteFile(name, list, 0o644); err != nil {
		log.Fatal(err)
	}
}

// want is the screen an ask should leave.
func want(one Ask, all [][]byte, load func(ext string) []byte) *apple2gs.Screen {
	if one.Op == 3 || one.Op == 4 {
		scr := apple2gs.NewText()
		cells, pals := load("cells"), load("pals")
		for row, kind := range pals {
			line := cells[row*40 : row*40+40]
			ink, paper := apple2gs.RowInks(int(kind))
			for col, letter := range line {
				if letter&128 != 0 {
					other := uint8(apple2gs.Bar)
					if paper == apple2gs.Bar {
						other = apple2gs.Band
					}
					scr.Letters(apple2gs.TextTop+row*8, col, string(rune(letter&127)), apple2gs.Ink, other)
				} else {
					scr.Letters(apple2gs.TextTop+row*8, col, string(rune(letter)), ink, paper)
				}
			}
		}
		return scr
	}
	sc, err := view.Decode(all[one.Scene], project.Presets["a2gs"])
	if err != nil {
		log.Fatal(err)
	}
	scr := apple2gs.NewScreen()
	scr.Picture(sc.Pix, sc.Horizon, sc.Kind)
	if one.Op != 1 {
		if one.PinX < apple2gs.Wide && one.PinY < apple2gs.PicH {
			scr.Pin(one.PinX, one.PinY, one.PinH)
		}
		if one.Pose < ibmpc.Poses && one.GolfY < apple2gs.PicH && one.GolfX < apple2gs.Wide+ibmpc.GolferDX {
			scr.Golfer(one.Pose, one.GolfX, one.GolfY)
		}
		if one.AimRow <= apple2gs.PicH {
			scr.Aim(one.AimQ/proto.AimQuarter, one.AimRow)
		}
		size := min(one.Size, 3)
		if one.BallX < apple2gs.Wide {
			for col := 0; col < ibmpc.BallW(size); col++ {
				scr.Dot(one.BallX+col, one.Shadow, apple2gs.Black)
			}
			if size > 0 && one.BallY < apple2gs.PicH {
				scr.Ball(one.BallX, one.BallY, size)
			}
		}
		if one.Bar != 0 {
			mark := one.Mark
			if mark < -ibmpc.BarLow || mark > ibmpc.BarMax {
				mark = -128
			}
			scr.Gauge(min(one.Level, ibmpc.BarMax), mark)
		}
	}
	var lines []string
	words := load("words")
	for row := 0; row < 4; row++ {
		lines = append(lines, string(words[row*40:row*40+40]))
	}
	scr.Words(lines)
	return scr
}

func main() {
	dir := flag.String("dir", ".", "where the script and the dumps are")
	file := flag.String("scenes", "", "the fixture's C header")
	mk := flag.Bool("make", false, "write the script")
	seed := flag.Int64("seed", 1, "its seed")
	each := flag.Int("each", 30, "how many placings of what moves over each scene")
	title := flag.String("title", "", "check this dump of the title's 32K instead")
	film := flag.Bool("live", false, "check these files of live records (tools/gsrig's `watch`)")
	lag := flag.Int("lag", 1, "...how many records late a part of the screen may be")
	flag.Parse()
	if *film {
		good := true
		for _, name := range flag.Args() {
			good = live(name, *lag) && good
		}
		if !good {
			os.Exit(1)
		}
		return
	}
	all := scenes(*file)
	if *title != "" { // (the first scene is its hole: gsgen's)
		sc, err := view.Decode(all[0], project.Presets["a2gs"])
		if err != nil {
			log.Fatal(err)
		}
		got, err := os.ReadFile(*title)
		if err != nil {
			log.Fatal(err)
		}
		diff := 0
		for idx, val := range look.GSTitle(sc).Bytes() {
			if got[idx] != val && !(idx >= 0x7DC8 && idx < 0x7E00) {
				if diff < 8 {
					fmt.Printf("$%04X (line %d, byte %d): $%02X, not $%02X\n", 0x2000+idx, idx/160, idx%160, got[idx], val)
				}
				diff++
			}
		}
		fmt.Printf("gscheck: the title, %d bytes wrong\n", diff)
		if diff != 0 {
			os.Exit(1)
		}
		return
	}
	if *mk {
		write(*dir, *seed, *each, len(all))
		return
	}
	raw, err := os.ReadFile(filepath.Join(*dir, "asks.json"))
	if err != nil {
		log.Fatal(err)
	}
	var asks []Ask
	if err := json.Unmarshal(raw, &asks); err != nil {
		log.Fatal(err)
	}
	bad := 0
	for num, one := range asks {
		load := func(ext string) []byte {
			list, err := os.ReadFile(filepath.Join(*dir, fmt.Sprintf("%d.%s", num, ext)))
			if err != nil {
				log.Fatal(err)
			}
			return list
		}
		got, exp := load("page"), want(one, all, load).Bytes()
		// (a palette no line shows may hold anything; the lines past the 200th are no lines)
		diff, first := 0, -1
		for idx := range exp {
			if got[idx] != exp[idx] && !(idx >= 0x7DC8 && idx < 0x7E00) {
				if first < 0 {
					first = idx
				}
				diff++
			}
		}
		if diff != 0 {
			bad++
			if bad <= 12 {
				fmt.Printf("%d: %+v: %d bytes differ, the first at $%04X (line %d, byte %d): $%02X, not $%02X\n",
					num, one, diff, 0x2000+first, first/160, first%160, got[first], exp[first])
			}
		}
	}
	fmt.Printf("gscheck: %d screens, %d wrong\n", len(asks), bad)
	if bad != 0 {
		os.Exit(1)
	}
}
