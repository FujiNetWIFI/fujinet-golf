// smscheck holds a round filmed in tools/smssim/smsrun (its `film`) to the
// server's model of the Master System's screen: every picture must be one of the
// scenes the tap kept (server/cmd/vcstap) with the sprites the client
// says it has on it, and every cell of words a letter of the font.
//
//	smscheck [-text OUT] TAPDIR FILM
//
// A film's record is the screen (256x192 color numbers), then the
// sprites' state (src/sms/spr.asm's variables from _sp_ball) as it was at the
// end of each of the last 32 frames: what shows is one of them.
package main

import (
	"bytes"
	"flag"
	"fmt"
	"log"
	"os"
	"path/filepath"
	"strings"

	"fujigolf/internal/project"
	"fujigolf/internal/sms"
	"fujigolf/internal/view"
)

const (
	pixels = sms.Wide * sms.High
	state  = 20
	kept   = 32
)

type back struct {
	name string
	pix  []uint8
}

func word(mem []byte, dot int) int { return int(int16(uint16(mem[dot]) | uint16(mem[dot+1])<<8)) }

// screen is the model's with the client's sprites.
func screen(pix []uint8, mem []byte) [sms.High][sms.Wide]uint8 {
	scr := sms.NewScreen()
	if pix != nil {
		scr.Picture(pix)
	}
	scr.Seat = int(mem[16])
	scr.Ball(word(mem, 3), int(mem[1]), int(mem[0]))
	if mem[2] < sms.PicH {
		scr.Shadow(word(mem, 3), int(mem[2]), int(mem[0]))
	}
	if mem[11] < sms.PicH {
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

var font = sms.Letters()

// letter reads a cell: a glyph of the font in one ink on one ground.
func letter(shot []byte, row, col int) (byte, bool) {
	dot := func(idx int) byte { return shot[(row*8+idx/8)*sms.Wide+col*8+idx%8] }
	for code := 0; code < 64; code++ {
		var inks [2]byte
		var seen [2]bool
		good := true
		for idx := 0; idx < 64 && good; idx++ {
			bit := font[code*8+idx/8] >> (7 - idx%8) & 1
			hue := dot(idx)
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

// changing is a picture going up over the one before (src/sms/view.asm's
// vw_over): nothing stands on it, and each cell's line is one's or the
// other's, or dark; one or two may be neither's, where the beam came by
// between a name's two bytes.
func changing(shot []byte, backs []back, before string) bool {
	blank := sms.NewScreen().Show()
	var old [sms.High][sms.Wide]uint8
	for _, bak := range backs {
		if bak.name == before {
			scr := sms.NewScreen()
			scr.Picture(bak.pix)
			old = scr.Show()
		}
	}
	same := func(want *[sms.High][sms.Wide]uint8, line, col int) bool {
		return bytes.Equal(shot[line*sms.Wide+col*8:][:8], want[line][col*8:][:8])
	}
	for _, bak := range backs {
		scr := sms.NewScreen()
		scr.Picture(bak.pix)
		want := scr.Show()
		odd := 0
		for spot := 8 * 32; spot < 18*8*32 && odd < 3; spot++ {
			line, col := spot/32, spot%32
			switch {
			case same(&want, line, col), same(&old, line, col), same(&blank, line, col):
			default:
				odd++ // half a name written as the beam came by: a cell, a line
			}
		}
		if odd < 3 {
			return true
		}
	}
	return false
}

// torn is a cell whose letter changed as the beam went through it: one
// letter's lines over another's, the line between them anything.
func torn(shot []byte, row, col int) bool {
	part := func(from, end int) bool {
		if from >= end {
			return true
		}
		for code := 0; code < 64; code++ {
			var inks [2]byte
			var seen [2]bool
			good := true
			for idx := from * 8; idx < end*8 && good; idx++ {
				bit := font[code*8+idx/8] >> (7 - idx%8) & 1
				hue := shot[(row*8+idx/8)*sms.Wide+col*8+idx%8]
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
	for cut := 0; cut < 8; cut++ {
		if part(0, cut) && part(cut+1, 8) {
			return true
		}
	}
	return false
}

// goingDark is a picture whose screen went off as the beam came down it (the
// scorecard opens): right to a line, black from there to the bottom.
func goingDark(shot []byte, tries [][]byte, backs []back) bool {
	end := sms.High * sms.Wide
	for end > 0 && shot[end-1] == 0 {
		end--
	}
	cut := (end + sms.Wide - 1) / sms.Wide
	if cut <= sms.PicY || cut >= sms.PicY+sms.PicH {
		return false
	}
	for _, mem := range tries {
		for _, bak := range backs {
			want, good := screen(bak.pix, mem), true
			for idx := sms.PicY * sms.Wide; idx < cut*sms.Wide && good; idx++ {
				good = shot[idx] == want[idx/sms.Wide][idx%sms.Wide]
			}
			if good {
				return true
			}
		}
	}
	return false
}

func main() {
	text := flag.String("text", "", "write the words, each time they change")
	list := flag.Bool("list", false, "say which scene shows from which record on")
	flag.Parse()
	shape := project.Presets["sms"]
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
	exact, wrong, dark, words, bad, between, half := 0, 0, 0, 0, 0, 0, 0
	before := ""
	said, last, shown := &strings.Builder{}, "", ""
	for num := 0; (num+1)*size <= len(film); num++ {
		shot, mems := film[num*size:][:pixels], film[num*size+pixels:][:state*kept]
		rows := []int{0, 18, 19, 20, 21, 22, 23}
		if shot[0] == sms.Front[sms.HeadRow] { // the bar over a picture
			best, bestName := pixels, "?"
			tries := make([][]byte, 0, 2*kept)
			for mem := kept - 1; mem >= 0; mem-- {
				tries = append(tries, mems[mem*state:][:state])
			}
			// the gauge moves more than once a frame when a pass was late: a
			// level between two that were kept is one it was at
			for mem := kept - 1; mem > 0; mem-- {
				old, now := mems[(mem-1)*state:][:state], mems[mem*state:][:state]
				if old[17] != 0 && now[17] != 0 {
					// (its tiles are up at once, the sprites the frame after)
					late := bytes.Clone(old)
					late[18] = now[18]
					tries = append(tries, late)
					low, high := min(old[18], now[18]), max(old[18], now[18])
					for level := int(low) + 1; level < int(high); level++ {
						mid := bytes.Clone(now)
						mid[18] = byte(level)
						tries = append(tries, mid)
					}
				}
			}
			for idx := 0; idx < len(tries) && best > 0; idx++ {
				for _, bak := range append(backs, back{"dark", nil}) {
					want := screen(bak.pix, tries[idx])
					diff := 0
					for idx := sms.PicY * sms.Wide; idx < (sms.PicY+sms.PicH)*sms.Wide && diff < best; idx++ {
						if shot[idx] != want[idx/sms.Wide][idx%sms.Wide] {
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
			if best == 0 && bestName != "dark" {
				before = bestName
			}
			switch {
			case best > 0 && goingDark(shot, tries, backs):
				between++
			case best > 0 && changing(shot, backs, before):
				between++
			case best > 0:
				wrong++
				if wrong < 6 {
					fmt.Printf("record %d: %d pixels from %s %v\n", num, best, bestName, mems[31*state:])
				}
			case bestName == "dark":
				dark++
			default:
				exact++
				used[bestName] = true
			}
		} else {
			rows = rows[:0]
			for row := 0; row < 24; row++ {
				rows = append(rows, row)
			}
			words++
		}
		now := &strings.Builder{}
		for _, row := range rows {
			line := make([]byte, 32)
			for col := range line {
				char, good := letter(shot, row, col)
				line[col] = char
				if !good && row == 0 && shot[0] == sms.Front[sms.HeadRow] {
					for mem := 0; mem < kept; mem++ { // (a ball as high as the heading)
						had := mems[mem*state:][:state]
						left := int(had[3]) | int(int8(had[4]))<<8
						good = good || had[0] != 0 && had[1] < 8 && left > col*8-8 && left < col*8+12
					}
				}
				if !good && torn(shot, row, col) {
					half++
				} else if !good {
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
	fmt.Printf("smscheck: %d pictures right (%d of %d scenes), %d dark, %d between two, %d wrong; %d screens of words; %d cells changing, %d no letter\n",
		exact, len(used), len(backs), dark, between, wrong, words, half, bad)
	if wrong+bad > 0 || exact+words == 0 || half > (exact+words)/10 || between > exact/20 {
		os.Exit(1)
	}
}
