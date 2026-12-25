// nescheck holds a round filmed in tools/nessim/nesrun (its `film`) to the
// server's model of the NES's screen: every picture must be one of the
// scenes the tap kept (server/cmd/vcstap) with the sprites the client
// says it has on it, and every cell of words a letter of the font.
//
//	nescheck [-text OUT] TAPDIR FILM
//
// A film's record is the screen (256x240 palette indexes), then the
// sprites' state (src/nes/spr.s's variables from _sp_ball) as it was at the
// end of each of the last 32 frames: what shows is one of them.
package main

import (
	"flag"
	"fmt"
	"log"
	"os"
	"path/filepath"
	"strings"

	"fujigolf/internal/nes"
	"fujigolf/internal/project"
	"fujigolf/internal/view"
)

const (
	pixels = nes.Wide * nes.High
	state  = 20
	kept   = 32
)

type back struct {
	name string
	pix  []uint8
}

func word(mem []byte, at int) int { return int(int16(uint16(mem[at]) | uint16(mem[at+1])<<8)) }

// screen is the model's with the client's sprites.
func screen(pix []uint8, mem []byte) [nes.High][nes.Wide]uint8 {
	scr := nes.NewScreen()
	if pix != nil {
		scr.Picture(pix)
	}
	scr.Shirt = mem[16]
	scr.Ball(word(mem, 3), int(mem[1]), int(mem[0]))
	if mem[2] < nes.PicH {
		scr.Shadow(word(mem, 3), int(mem[2]), int(mem[0]))
	}
	if mem[11] < nes.PicH {
		scr.Aim(4*(word(mem, 5)+3), int(mem[11]))
	}
	if mem[17] != 0 {
		scr.Swing(int(mem[18]), int(int8(mem[19])), mem[19] != 0x80)
	}
	if mem[14] != 0xFF {
		scr.Golfer(int(mem[14]), word(mem, 9), int(mem[15]))
	}
	scr.Pin(word(mem, 7), int(mem[12]), int(mem[13]))
	return scr.Show()
}

var font = nes.Letters()

// letter reads a cell: a glyph of the font in one ink on one ground.
func letter(shot []byte, row, col int) (byte, bool) {
	at := func(idx int) byte { return shot[(row*8+idx/8)*nes.Wide+col*8+idx%8] }
	for code := 0; code < 64; code++ {
		var inks [2]byte
		var seen [2]bool
		good := true
		for idx := 0; idx < 64 && good; idx++ {
			bit := font[code*8+idx/8] >> (7 - idx%8) & 1
			hue := at(idx)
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
	return '?', false
}

func main() {
	text := flag.String("text", "", "write the words, each time they change")
	list := flag.Bool("list", false, "say which scene shows from which record on")
	flag.Parse()
	shape := project.Presets["nes"]
	names, _ := filepath.Glob(filepath.Join(flag.Arg(0), "scene-*.bin"))
	var backs []back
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
	film, err := os.ReadFile(flag.Arg(1))
	if err != nil {
		log.Fatal(err)
	}
	const size = pixels + state*kept
	used := map[string]bool{}
	exact, wrong, dark, words, bad := 0, 0, 0, 0, 0
	said, last, shown := &strings.Builder{}, "", ""
	for num := 0; (num+1)*size <= len(film); num++ {
		shot, mems := film[num*size:][:pixels], film[num*size+pixels:][:state*kept]
		first, high := 21, 7
		if shot[168*nes.Wide] == 0x11 { // the bar under a picture
			best, bestName := pixels, "?"
			for mem := kept - 1; mem >= 0 && best > 0; mem-- {
				for _, bak := range append(backs, back{"dark", nil}) {
					want := screen(bak.pix, mems[mem*state:][:state])
					diff := 0
					for idx := 0; idx < 168*nes.Wide && diff < best; idx++ {
						if shot[idx] != want[idx/nes.Wide][idx%nes.Wide] {
							diff++
						}
					}
					if diff < best {
						best, bestName = diff, bak.name
					}
					if best == 0 {
						break
					}
				}
			}
			if *list && bestName != shown {
				shown = bestName
				fmt.Printf("record %d: %s\n", num, shown)
			}
			switch {
			case best > 0:
				wrong++
				if wrong < 6 {
					fmt.Printf("record %d: %d pixels from %s %v\n", num, best, bestName, mems[3*state:])
				}
			case bestName == "dark":
				dark++
			default:
				exact++
				used[bestName] = true
			}
		} else {
			first, high = 3, 24
			words++
		}
		now := &strings.Builder{}
		for row := first; row < first+high; row++ {
			line := make([]byte, 32)
			for col := range line {
				char, good := letter(shot, row, col)
				line[col] = char
				if !good {
					bad++
					if bad < 6 {
						fmt.Printf("record %d: row %d column %d is no letter\n", num, row, col)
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
	fmt.Printf("nescheck: %d pictures right (%d of %d scenes), %d dark, %d wrong; %d screens of words; %d cells no letter\n",
		exact, len(used), len(backs), dark, wrong, words, bad)
	if wrong+bad > 0 || exact+words == 0 {
		os.Exit(1)
	}
}
