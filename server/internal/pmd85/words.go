package pmd85

import (
	_ "embed"
	"image"
	"math"
	"strconv"
	"strings"
)

// The words: a row over the picture and three under it, 48 letters each.
var HudLine = [4]int{14, 218, 228, 238}

// The letters are FujiBlast's and Fuji Battleship's for this machine.
//
//go:embed font.txt
var fontText string

var font = func() map[byte][8]byte {
	out := map[byte][8]byte{
		0x1C: arrow("..##..", ".####.", "######", "..##..", "..##..", "..##..", "..##.."),
		0x1D: arrow("..##..", "..##..", "..##..", "..##..", "######", ".####.", "..##.."),
		0x1E: arrow("......", ".#....", "##....", "######", "##....", ".#....", "......"),
		0x1F: arrow("......", "....#.", "....##", "######", "....##", "....#.", "......"),
	}
	code, row := byte(0), 0
	for _, text := range strings.Split(fontText, "\n") {
		if strings.HasPrefix(text, "@ ") {
			num, err := strconv.ParseUint(text[2:4], 16, 8)
			if err != nil {
				panic(err)
			}
			code, row = byte(num), 0
			continue
		}
		if len(text) == CellW && strings.Trim(text, "#.") == "" && row < 8 {
			glyph := out[code]
			glyph[row] = rowBits(text)
			out[code] = glyph
			row++
		}
	}
	return out
}()

func arrow(rows ...string) (out [8]byte) {
	for line, text := range rows {
		out[line] = rowBits(text)
	}
	return
}

// Glyph is a letter's eight lines.
func Glyph(code byte) [8]byte {
	if code >= 'a' && code <= 'z' {
		code -= 0x20
	}
	return font[code]
}

// Hud writes a row of the words about a shot: 0 over the picture, 1 to 3
// under it.
func (scr *Screen) Hud(row int, text string) {
	hue := scr.Mode.Words[row]
	for col := 0; col < Cols; col++ {
		var glyph [8]byte
		if col < len(text) {
			glyph = Glyph(text[col])
		}
		for line, set := range glyph {
			scr.Byte[HudLine[row]+line][col] = hue[line&1] | set
		}
	}
}

// Image is lines first to last of the screen, a line `tall` high, a dot as
// wide as it is on a monitor.
func (scr *Screen) Image(first, last, tall int) *image.RGBA {
	wide := func(col int) int { return int(math.Round(float64(col*tall) * Par / 64)) }
	img := image.NewRGBA(image.Rect(0, 0, wide(Wide), (last-first+1)*tall))
	for line := first; line <= last; line++ {
		for col := 0; col < Wide; col++ {
			hue := scr.At(col, line)
			for y := (line - first) * tall; y < (line-first+1)*tall; y++ {
				for x := wide(col); x < wide(col+1); x++ {
					img.SetRGBA(x, y, hue)
				}
			}
		}
	}
	return img
}
