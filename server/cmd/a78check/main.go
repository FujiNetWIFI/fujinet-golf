// a78check holds a round filmed in MAME's 7800 (tools/a78sim/a78sim.py's
// `film`) to the server's model of the screen: every picture must be one of
// the scenes the tap kept (server/cmd/vcstap) with what the client says
// stands on it, or two while one is drawn over the other, and every cell of
// words a letter of the font.
//
//	a78check [-pal] [-text OUT] TAPDIR FILMDIR
//
// FILMDIR has film/NNNNN.png, and film.bin: for each, the client's own
// account (a78sim.py's SEEN) at the end of each of the last states,
// the latest first: what shows is one of them.
package main

import (
	"flag"
	"fmt"
	"image/png"
	"log"
	"os"
	"path/filepath"
	"strings"

	"fujigolf/internal/a78"
	"fujigolf/internal/project"
	"fujigolf/internal/proto"
	"fujigolf/internal/view"
)

const kept = 32

// the client's account, in a78sim.py's order
const (
	mCur = iota
	colKind
	shirt
	vwRow
	viewDark
	barAt
	spBall
	spBallX
	spBallY
	spShadY
	spAimX
	spAimY
	spPinH
	spPinX
	spPinY
	spPose
	spManX
	spManY
	spBar
	spMarkY
	state
)

type back struct {
	name string
	pix  []uint8
}

type shot [a78.High][a78.Wide]uint32

// left is a thing's x: MARIA's numbers wrap at 256.
func left(val byte) int {
	if val >= 240 {
		return int(val) - 256
	}
	return int(val)
}

func screen(bak back, mem []byte) [a78.High][a78.Wide]uint8 {
	scr := a78.NewScreen()
	if bak.pix != nil {
		// (in the colors on now: the old picture under a new one of another kind)
		kind := proto.SkView
		if mem[colKind] != 0 {
			kind = proto.SkPutt
		}
		scr.Picture(kind, bak.pix)
	}
	scr.Seat = int(mem[shirt])
	scr.Pin(left(mem[spPinX]), int(mem[spPinY]), int(mem[spPinH]))
	if mem[spPose] != 0xFF {
		scr.Golfer(int(mem[spPose]), int(mem[spManX]), int(mem[spManY]))
	}
	if mem[spShadY] < a78.PicH {
		scr.Shadow(left(mem[spBallX]), int(mem[spShadY]), int(mem[spBall]))
	}
	scr.Ball(left(mem[spBallX]), int(mem[spBallY]), int(mem[spBall]))
	if mem[spAimY] < a78.PicH {
		scr.Aim(4*(left(mem[spAimX])+2), int(mem[spAimY]))
	}
	if mem[spBar] != 0 {
		scr.Swing(int(mem[barAt]), int(int8(a78.GaugeZero-int(mem[spMarkY]))), mem[spMarkY] != 0xFF)
	}
	return scr.Show()
}

var late = map[[3]int]bool{}

// differ counts the pixels of rows first to last-1 of the picture that are
// not the model's: a color MARIA was given a line late aside (tools/a78sim/
// scenecheck.py).
func differ(got *shot, want *[a78.High][a78.Wide]uint8, first, last int, table *[256]uint32) (diff int) {
	for row := first; row < last; row++ {
		for col := 0; col < a78.Wide; col += 2 {
			num := want[a78.PicY+row][col]
			hue := got[a78.PicY+row][col]
			if hue == table[num] {
				continue
			}
			good := false
			if row%8 < 3 {
				for what := range late {
					good = good || what[0] == row/8 && what[1] == int(num) && table[uint8(what[2])] == hue
				}
			}
			if !good {
				diff++
			}
		}
	}
	return
}

// mixed is for a picture written as the beam went down it: the pixels of the
// lines that are not, whole, some recent state's of these scenes (the gauge
// a line further than its state says, too).
func mixed(got *shot, some []back, mems []byte, table *[256]uint32) (diff int) {
	wants := [][a78.High][a78.Wide]uint8{}
	for _, bak := range some {
		for mem := 0; mem < kept; mem++ {
			now := mems[mem*state:][:state]
			if mem > 0 && string(now) == string(mems[(mem-1)*state:][:state]) {
				continue
			}
			wants = append(wants, screen(bak, now))
			if now[spBar] != 0 {
				for _, step := range []int{-1, 1} {
					next := append([]byte{}, now...)
					next[barAt] = byte(int(now[barAt]) + step)
					if int(next[barAt]) <= a78.PicH {
						wants = append(wants, screen(bak, next))
					}
				}
			}
		}
	}
	// (a ball in flight may have been, for one frame, between two of the
	// states: a pass of the client's can fall between two samples)
	for mem := 0; mem+1 < 6; mem++ {
		now, old := mems[mem*state:][:state], mems[(mem+1)*state:][:state]
		if now[spBall] == 0 || old[spBall] == 0 || string(now) == string(old) {
			continue
		}
		for posx := min(now[spBallX], old[spBallX]); posx <= max(now[spBallX], old[spBallX]); posx++ {
			for posy := min(now[spBallY], old[spBallY]); posy <= max(now[spBallY], old[spBallY]); posy++ {
				for shad := min(now[spShadY], old[spShadY]); shad <= max(now[spShadY], old[spShadY]) && len(wants) < 900; shad++ {
					for _, size := range []byte{old[spBall], now[spBall]} {
						next := append([]byte{}, old...)
						next[spBall], next[spBallX], next[spBallY], next[spShadY] = size, posx, posy, shad
						want := screen(some[len(some)/2], next)
						if differ(got, &want, 0, a78.PicH, table) == 0 {
							return 0
						}
					}
					if shad == 255 {
						break
					}
				}
			}
		}
	}
	torn := false
	for row := 0; row < a78.PicH; row++ {
		best := a78.Wide
		for idx := range wants {
			if best = min(best, differ(got, &wants[idx], row, row+1, table)); best == 0 {
				break
			}
		}
		if best > 0 && !torn {
			// one line may be half written: the start of one, the rest of another
			start, rest := 0, 0
			for idx := range wants {
				from, upto := 0, a78.Wide
				for from < a78.Wide && got[a78.PicY+row][from] == table[wants[idx][a78.PicY+row][from]] {
					from += 2
				}
				for upto > 0 && got[a78.PicY+row][upto-2] == table[wants[idx][a78.PicY+row][upto-2]] {
					upto -= 2
				}
				start, rest = max(start, from), max(rest, a78.Wide-upto)
			}
			if start+rest >= a78.Wide {
				torn, best = true, 0
			}
		}
		diff += best
	}
	return
}

// where says which pixels are not the nearest model's.
func where(got *shot, bak back, mems []byte, table *[256]uint32) {
	best, near := a78.PicH*a78.Wide, [a78.High][a78.Wide]uint8{}
	for mem := 0; mem < kept; mem++ {
		want := screen(bak, mems[mem*state:][:state])
		if diff := differ(got, &want, 0, a78.PicH, table); diff < best {
			best, near = diff, want
		}
	}
	for row := 0; row < a78.PicH; row++ {
		for col := 0; col < a78.Wide; col += 2 {
			if num := near[a78.PicY+row][col]; got[a78.PicY+row][col] != table[num] {
				fmt.Printf("  %d,%d %02X %06X for %06X;", col/2, row, num, got[a78.PicY+row][col], table[num])
			}
		}
	}
	fmt.Println()
}

var font = a78.Letters()

// letter reads a cell: a glyph of the font in one ink on one paper.
func letter(got *shot, line, col int) (byte, bool) {
	for code := 0; code < 64; code++ {
		var inks [2]uint32
		var seen [2]bool
		good := true
		for idx := 0; idx < 64 && good; idx++ {
			bit := font[code*8+idx/8] >> (7 - idx%8) & 1
			hue := got[line+idx/8][col*8+idx%8]
			if !seen[bit] {
				seen[bit], inks[bit] = true, hue
			}
			good = inks[bit] == hue
		}
		if good && (!seen[1] || inks[0] != inks[1]) {
			char := byte(32 + code)
			if code >= '['-32 && code <= '^'-32 {
				char = "^v<>"[code-('['-32)]
			}
			return char, true
		}
	}
	// or one in the middle of being written: a line on, the next one
	for cut := 1; cut < 8; cut++ {
		if half(got, line, col, 0, cut) && half(got, line, col, cut, 8) {
			return '~', true
		}
	}
	return '?', false
}

// half is whether some glyph has these of a cell's lines.
func half(got *shot, line, col, from, upto int) bool {
	for code := 0; code < 64; code++ {
		var inks [2]uint32
		var seen [2]bool
		good := true
		for idx := from * 8; idx < upto*8 && good; idx++ {
			bit := font[code*8+idx/8] >> (7 - idx%8) & 1
			hue := got[line+idx/8][col*8+idx%8]
			if !seen[bit] {
				seen[bit], inks[bit] = true, hue
			}
			good = inks[bit] == hue
		}
		if good {
			return true
		}
	}
	return false
}

func load(name string, first int) *shot {
	file, err := os.Open(name)
	if err != nil {
		log.Fatal(err)
	}
	defer file.Close()
	img, err := png.Decode(file)
	if err != nil {
		log.Fatal(name, ": ", err)
	}
	got := &shot{}
	for row := range got {
		for col := range got[row] {
			red, green, blue, _ := img.At(img.Bounds().Min.X+col, first+row).RGBA()
			got[row][col] = red>>8<<16 | green>>8<<8 | blue>>8
		}
	}
	return got
}

func main() {
	text := flag.String("text", "", "write the words, each time they change")
	pal := flag.Bool("pal", false, "a PAL console's film")
	list := flag.Bool("list", false, "say which scene shows from which picture on")
	flag.Parse()
	first := 11 // of the 204 lines in MAME's pictures
	var table [256]uint32
	for num := range table {
		// (MAME's PAL colors are the NTSC table's, a hue on: a78.Hue undone)
		val := a78.Color(uint8(num))
		if *pal && num >= 0xF0 {
			val = a78.Color(uint8(num - 0xE0))
		}
		table[num] = uint32(val.R)<<16 | uint32(val.G)<<8 | uint32(val.B)
	}
	if *pal {
		first = 27
	}
	for _, line := range strings.Split(strings.TrimSpace(a78.Late(false)), "\n") {
		var what [3]int
		fmt.Sscan(line, &what[0], &what[1], &what[2])
		late[what] = true
	}
	shape := project.Presets["atari7800"]
	names, _ := filepath.Glob(filepath.Join(flag.Arg(0), "scene-*.bin"))
	backs := []back{{"dark", nil}}
	for _, name := range names {
		data, err := os.ReadFile(name)
		if err != nil {
			log.Fatal(err)
		}
		scene, err := view.Decode(data, shape)
		if err != nil {
			fmt.Printf("%s: %v\n", name, err)
			continue
		}
		backs = append(backs, back{filepath.Base(name), scene.Pix})
	}
	book, err := os.ReadFile(filepath.Join(flag.Arg(1), "film.bin"))
	if err != nil {
		log.Fatal(err)
	}
	used := map[string]bool{}
	exact, between, wrong, dark, words, bad, hint := 0, 0, 0, 0, 0, 0, 0
	said, last, shown := &strings.Builder{}, "", ""
	for num := 0; (num+1)*state*kept <= len(book); num++ {
		mems := book[num*state*kept:][:state*kept]
		got := load(filepath.Join(flag.Arg(1), "film", fmt.Sprintf("%05d.png", num)), first)
		steady := true
		low, high := a78.PicH, 0
		for mem := 0; mem < 8; mem++ {
			steady = steady && mems[mem*state+mCur] == mems[mCur]
			row := int(mems[mem*state+vwRow])
			low, high = min(low, row), max(high, row)
		}
		if !steady || mems[mCur] == 0 {
			continue // (a screen on its way up)
		}
		lines := []int{}
		if mems[mCur] == 2 {
			// the picture: the rows before low are the new scene's, from high on the old one's
			match := func(from, upto int) (int, string) {
				best, bestName := a78.PicH*a78.Wide, "?"
				if from >= upto {
					return 0, ""
				}
				for turn := 0; turn < len(backs) && best > 0; turn++ {
					bak := (hint + turn) % len(backs)
					for mem := 0; mem < kept && best > 0; mem++ {
						if mem > 0 && string(mems[mem*state:][:state]) == string(mems[(mem-1)*state:][:state]) {
							continue
						}
						want := screen(backs[bak], mems[mem*state:][:state])
						if diff := differ(got, &want, from, upto, &table); diff < best {
							best, bestName = diff, backs[bak].name
							if best == 0 && from == 0 {
								hint = bak
							}
						}
					}
				}
				return best, bestName
			}
			whole := low == high && low == a78.PicH || low == high && low == 0
			var diff int
			var name string
			if whole {
				diff, name = match(0, a78.PicH)
			} else {
				old, _ := match(high+1, a78.PicH)
				diff, name = match(0, low)
				diff += old
			}
			if diff > 0 {
				some := []back{}
				for idx, bak := range backs {
					if bak.name == name || idx+1 < len(backs) && backs[idx+1].name == name || idx > 0 && backs[idx-1].name == name {
						some = append(some, bak)
					}
				}
				if diff = min(diff, mixed(got, some, mems, &table)); diff == 0 {
					whole = false
				}
			}
			if *list && name != shown {
				shown = name
				fmt.Printf("picture %d: %s\n", num, shown)
			}
			switch {
			case diff > 0:
				wrong++
				if wrong < 6 {
					fmt.Printf("picture %d: %d pixels from %s, rows %d-%d %v\n", num, diff, name, low, high, mems[:state])
					for _, bak := range backs {
						if bak.name == name && whole {
							where(got, bak, mems, &table)
						}
					}
				}
			case !whole:
				between++
			case name == "dark":
				dark++
			default:
				exact++
				used[name] = true
			}
			lines = append(lines, 0)
			for row := 0; row < a78.HudRows; row++ {
				lines = append(lines, a78.HudTop+row*8)
			}
		} else {
			words++
			for row := 0; row < 24; row++ {
				lines = append(lines, row*8+5) // (25 blank lines over a screen of words, 20 over the picture)
			}
			if *pal {
				for row := range lines {
					lines[row]++ // (50 and 44)
				}
			}
		}
		now := &strings.Builder{}
		for row, at := range lines {
			line := make([]byte, 40)
			for col := range line {
				char, good := letter(got, at, col)
				line[col] = char
				if !good {
					bad++
					if bad < 6 {
						fmt.Printf("picture %d: row %d column %d is no letter\n", num, row, col)
					}
				}
			}
			fmt.Fprintf(now, "|%s|\n", line)
		}
		if now.String() != last {
			last = now.String()
			fmt.Fprintf(said, "---- %d\n%s", num, last)
		}
	}
	if *text != "" {
		if err := os.WriteFile(*text, []byte(said.String()), 0o644); err != nil {
			log.Fatal(err)
		}
	}
	fmt.Printf("a78check: %d pictures right (%d of %d scenes), %d while one was drawn, %d dark, %d wrong; %d screens of words; %d cells no letter\n",
		exact, len(used), len(backs)-1, between, dark, wrong, words, bad)
	if wrong+bad > 0 || exact == 0 {
		os.Exit(1)
	}
}
