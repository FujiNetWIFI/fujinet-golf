package main

import (
	"bufio"
	"compress/gzip"
	"fmt"
	"io"
	"os"
	"runtime"

	"fujigolf/internal/apple2gs"
	"fujigolf/internal/ibmpc"
	"fujigolf/internal/project"
	"fujigolf/internal/view"
)

// A live record: the shown memory, and what the client says is on it
// (tools/gsrig/scripts/round.txt's `watch`).
const (
	recPage  = 0
	recPtrs  = 0x8000 // the engine's direct page
	recKept  = recPtrs + 0x60
	recCells = recKept + 3008
	recPals  = recCells + 960
	recWords = recPals + 24
	recView  = recWords + 160
	recOn    = recView + 1
	recX     = recOn + 7
	recY     = recX + 14
	recH     = recY + 7
	recW     = recH + 7
	recGolfX = recW + 7
	recPose  = recGolfX + 2
	recCut   = recPose + 1
	recFill  = recCut + 1
	recCur   = recFill + 1
	recLen   = recCur + 1
)

func word(list []byte, at int) int { return int(list[at]) | int(list[at+1])<<8 }

// model is the screen a record's state asks for; nil while a picture is
// arriving (or was longer than is kept).
func model(rec []byte) []byte {
	if rec[recView] == 0 {
		scr := want(Ask{Op: 3}, nil, func(ext string) []byte {
			if ext == "cells" {
				return rec[recCells:recPals]
			}
			return rec[recPals:recWords]
		})
		return scr.Bytes()
	}
	kept := word(rec, recPtrs+0x24)
	if rec[recPtrs+0x20] == 0 || rec[recPtrs+0x22] != 0 || kept > 3008 {
		return nil
	}
	sc, err := view.Decode(rec[recKept:recKept+kept], project.Presets["a2gs"])
	if err != nil {
		return nil
	}
	scr := apple2gs.NewScreen()
	scr.Picture(sc.Pix, sc.Horizon, sc.Kind)
	on := func(num int) (bool, int, int, int, int) {
		return rec[recOn+num] != 0, word(rec, recX+2*num), int(rec[recY+num]), int(rec[recW+num]), int(rec[recH+num])
	}
	fill := func(col, row, wide, high int, val uint8) {
		for line := row; line < row+high; line++ {
			for at := col; at < col+wide; at++ {
				if line >= 0 && line < apple2gs.PicH && at >= 0 && at < apple2gs.Wide {
					scr.Dot(at, line, val)
				}
			}
		}
	}
	if yes, col, row, _, high := on(0); yes {
		fill(col, row, ibmpc.PoleW, high, apple2gs.White)
		fill(col+ibmpc.PoleW, row, 1, high, apple2gs.Black)
	}
	if yes, col, row, wide, high := on(1); yes {
		fill(col, row, wide, high, apple2gs.Red)
	}
	if yes, _, row, _, _ := on(2); yes {
		left := int(int16(word(rec, recGolfX)))
		scr.Golfer(int(rec[recPose]), left+ibmpc.GolferDX, row-int(rec[recCut])+ibmpc.GolferDY)
	}
	if yes, col, row, _, high := on(3); yes {
		fill(col-2, row, 5, high, apple2gs.Black)
		fill(col-1, row, 3, high, apple2gs.White)
	}
	if yes, col, row, wide, _ := on(4); yes {
		fill(col, row, wide, 1, apple2gs.Black)
	}
	if yes, col, row, wide, high := on(5); yes {
		fill(col, row-1, wide, high+2, apple2gs.Black)
		fill(col-1, row, wide+2, high, apple2gs.Black)
		fill(col, row, wide, high, apple2gs.White)
	}
	if yes, _, _, _, _ := on(6); yes {
		scr.Gauge(int(rec[recFill]), int(int8(rec[recCur])))
	}
	var lines []string
	for row := 0; row < 4; row++ {
		lines = append(lines, string(rec[recWords+row*40:recWords+row*40+40]))
	}
	scr.Words(lines)
	return scr.Bytes()
}

// live holds every record of a file to the model. A screen is made while
// the frames go by, so each byte of it may be as the lag records before and
// the one after have it, but no byte may be anything else: that would be a thing
// half drawn, a blink. It says how many were exactly the record's own.
func live(name string, lag int) bool {
	file, err := os.Open(name)
	if err != nil {
		fmt.Println(err)
		return false
	}
	defer file.Close()
	zip, err := gzip.NewReader(bufio.NewReader(file))
	if err != nil {
		fmt.Println(err)
		return false
	}
	// the records still needed: from lag before the one looked at to one after
	type kept struct {
		rec   []byte
		model chan []byte
		image []byte
	}
	var list []*kept
	count, first := 0, 0
	jobs := make(chan func(), 32)
	defer close(jobs)
	for range runtime.NumCPU() / 4 {
		go func() {
			for job := range jobs {
				job()
			}
		}()
	}
	more := func() bool {
		one := &kept{rec: make([]byte, recLen), model: make(chan []byte, 1)}
		if _, err := io.ReadFull(zip, one.rec); err != nil {
			return false
		}
		if last := len(list) - 1; last >= 0 && string(one.rec[recPtrs+0x20:]) == string(list[last].rec[recPtrs+0x20:]) {
			one.model = nil
		} else {
			jobs <- func() { one.model <- model(one.rec) }
		}
		list = append(list, one)
		count++
		return true
	}
	const ahead = 64 // records whose models are being made meanwhile
	for len(list) < ahead && more() {
	}
	get := func(num int) *kept { return list[num-first] }
	image := func(num int) []byte {
		one := get(num)
		if one.model != nil {
			one.image = <-one.model
			one.model = nil
		} else if one.image == nil && num > first {
			one.image = get(num - 1).image
		}
		return one.image
	}
	late, most := 0, 0 // records in a row that were not their own
	turning, turned, longest := true, 0, 0
	exact, moving, coming, bad := 0, 0, 0, 0
	for num := 0; num < count; num++ {
		if num-first > lag {
			list, first = list[1:], first+1
			more()
		}
		rec := func(num int) []byte { return get(num).rec }
		page := rec(num)[:recPtrs]
		near := [][]byte{image(num)}
		skip := near[0] == nil
		for other := num + 2; other <= num+4 && other < count; other++ { // (it goes dark first)
			skip = skip || get(other).rec[recView] != rec(num)[recView]
		}
		for other := num - lag; other <= num+1; other++ {
			if other < 0 || other >= count || other == num {
				continue
			}
			if image(other) == nil || rec(other)[recView] != rec(num)[recView] {
				skip = true
			}
			near = append(near, image(other))
		}
		if skip { // (a screen for another, or a picture arriving: until it is there)
			turning = true
		}
		if turning && near[0] == nil {
			coming++
			turned++
			longest = max(longest, turned)
			continue
		}
		own, odd, spot := 0, 0, -1
		for idx, val := range page {
			if idx >= 0x7DC8 && idx < 0x7E00 || val == near[0][idx] {
				continue
			}
			own++
			fine := false
			for _, list := range near[1:] {
				// (a pixel of the byte from each will do)
				fine = fine || val == list[idx] || (val^near[0][idx])&0xF0 == 0 && (val^list[idx])&15 == 0 ||
					(val^near[0][idx])&15 == 0 && (val^list[idx])&0xF0 == 0
			}
			if !fine {
				odd++
				if spot < 0 {
					spot = idx
				}
			}
		}
		if own == 0 {
			turning, turned = false, 0
		}
		if turning {
			coming++
			turned++
			longest = max(longest, turned)
			continue
		}
		late++
		if own == 0 {
			late = 0
		}
		most = max(most, late)
		switch {
		case own == 0:
			exact++
		case odd == 0:
			moving++
		default:
			bad++
			if bad <= 40 {
				fmt.Printf("record %d (view %d): %d bytes are neither, the first at line %d, byte %d: $%02X, not $%02X\n", num,
					rec(num)[recView], odd, spot/160, spot%160, page[spot], near[0][spot])
			}
		}
	}
	fmt.Printf("%s: %d screens: %d exact, %d between two, %d while one came (%d at most), %d wrong; at most %d in a row not exact\n", name, count, exact, moving, coming, longest, bad, most)
	return bad == 0
}
