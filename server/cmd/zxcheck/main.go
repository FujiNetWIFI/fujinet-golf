// Command zxcheck holds the ZX Spectrum client's screen to the model: from
// dumps of its 64K (tools/zxgo/zxprobe's NAME.mem), the picture it keeps
// clean, with what it last said was on it (zt_said), composed by
// server/internal/zx, against the picture's rows of the screen's own bytes
// and colours. A cell with its mark on (the top bit of its clean colour) is
// yet to be drawn, at the next frame: it is not held to anything.
//
//	zxcheck MAP DUMP...
package main

import (
	"bufio"
	"bytes"
	"fmt"
	"os"
	"strings"

	"fujigolf/internal/zx"
)

func symbols(file string) (map[string]int, error) {
	data, err := os.ReadFile(file)
	if err != nil {
		return nil, err
	}
	syms := map[string]int{}
	lines := bufio.NewScanner(bytes.NewReader(data))
	for lines.Scan() {
		var name string
		var addr int
		if n, _ := fmt.Sscanf(lines.Text(), "%s = $%x", &name, &addr); n == 2 {
			syms[name] = addr
		}
	}
	return syms, lines.Err()
}

func check(syms map[string]int, file string) (wrong int, what string, err error) {
	mem, err := os.ReadFile(file)
	if err != nil {
		return 0, "", err
	}
	if len(mem) != 0x10000 {
		return 0, "", fmt.Errorf("%d bytes, not 64K", len(mem))
	}
	if mem[syms["_zv_dry"]] != 0 {
		return 0, "words, no picture", nil
	}
	if mem[syms["_view_whole"]] == 0 {
		return 0, "a picture still coming", nil
	}
	const cells = zx.PicR * zx.Cols
	scr := zx.NewScreen()
	scr.SetClean(mem[zx.CleanAt:zx.CleanAt+cells*zx.Cell], mem[zx.CleanAttrAt:zx.CleanAttrAt+cells])
	said := zx.Said(mem[syms["_zt_said"]:])
	scr.Show(said)
	first, marked := "", 0
	for row := zx.PicY / zx.Cell; row < zx.PicY/zx.Cell+zx.PicR; row++ {
		for col := 0; col < zx.Cols; col++ {
			if mem[zx.CleanAttrAt+(row-zx.PicY/zx.Cell)*zx.Cols+col]&0x80 != 0 {
				marked++
				continue
			}
			bad := 0
			for line := 0; line < zx.Cell; line++ {
				spot := 0x4000 | (row&0x18)<<8 | line<<8 | (row&7)<<5 | col
				if mem[spot] != scr.Bits[(row*zx.Cell+line)*zx.Cols+col] {
					bad++
				}
			}
			if mem[0x5800+row*zx.Cols+col] != scr.Attr[row*zx.Cols+col] {
				bad++
			}
			if bad > 0 && first == "" {
				first = fmt.Sprintf(", the first in cell %d,%d", col, row-zx.PicY/zx.Cell)
			}
			wrong += bad
		}
	}
	return wrong, fmt.Sprintf("%d bytes wrong%s; ball %d,%d size %d, %d cells to draw", wrong, first, said.BallX, said.BallY, said.Size, marked), nil
}

func main() {
	if len(os.Args) < 3 {
		fmt.Fprintln(os.Stderr, "usage: zxcheck MAP DUMP...")
		os.Exit(2)
	}
	syms, err := symbols(os.Args[1])
	if err != nil {
		fmt.Fprintln(os.Stderr, "zxcheck:", err)
		os.Exit(2)
	}
	for _, name := range strings.Fields("_zv_dry _view_whole _zt_said") {
		if _, have := syms[name]; !have {
			fmt.Fprintln(os.Stderr, "zxcheck: no", name, "in the map")
			os.Exit(2)
		}
	}
	total, pictures := 0, 0
	for _, file := range os.Args[2:] {
		wrong, what, err := check(syms, file)
		if err != nil {
			fmt.Fprintf(os.Stderr, "zxcheck: %s: %v\n", file, err)
			os.Exit(2)
		}
		fmt.Printf("%s: %s\n", file, what)
		total += wrong
		if strings.Contains(what, "bytes wrong") {
			pictures++
		}
	}
	fmt.Printf("%d dumps, %d with a picture: %d bytes wrong\n", len(os.Args)-2, pictures, total)
	if total > 0 {
		os.Exit(1)
	}
}
