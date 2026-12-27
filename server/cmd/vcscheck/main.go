// vcscheck holds an Atari 2600 client's memory, as the rig's probe dumped
// it (tools/a26sim/vprobe: the cartridge's planes, then the console's RAM),
// to what the server sent (cmd/vcstap's folder):
//
//		vcscheck -tap DIR -dump FILE.mem [-all OUT.all] [-pal] [-defs gdefs.inc]
//
//	  - the picture: every row's eight bytes in the planes against the scene
//	    the client says it shows, as the server's own package makes them
//	  - the STATE's bytes the client keeps, against the STATE last committed
//	  - a shot just played: the ball where its script leaves it
//
// and writes OUT.all: the whole screen the television should then show, a
// register value a colour clock (tools/a26sim/refcheck.py compares the
// probe's pictures to it). It ends with 1 if anything differs.
package main

import (
	"flag"
	"fmt"
	"log"
	"os"
	"path/filepath"
	"regexp"
	"sort"
	"strconv"
	"strings"

	"fujigolf/internal/look"
	"fujigolf/internal/project"
	"fujigolf/internal/proto"
	"fujigolf/internal/vcs"
	"fujigolf/internal/view"
)

// cells reads the client's zero page layout out of its own definitions:
// each VAR in order from $80.
func cells(path string) map[string]int {
	text, err := os.ReadFile(path)
	if err != nil {
		log.Fatal(err)
	}
	out, addr := map[string]int{}, 0
	for _, hit := range regexp.MustCompile(`(?m)^\s+VAR\s+(\w+),(\d+)`).FindAllStringSubmatch(string(text), -1) {
		size, _ := strconv.Atoi(hit[2])
		out[hit[1]] = addr
		addr += size
	}
	return out
}

// flight plays a shot's segments as the client does: where the ball is and
// its size when the last one ends.
func flight(segs [][]byte) (posX, posY, size int) {
	var velX, velY int
	size = 2
	for _, seg := range segs {
		for pos := 0; pos < len(seg); {
			get16 := func(off int) int { return int(int16(uint16(seg[pos+off]) | uint16(seg[pos+off+1])<<8)) }
			switch seg[pos] {
			case proto.OpSet:
				posX = int(seg[pos+1]) | int(seg[pos+2])<<8 | int(seg[pos+3])<<16
				posY = int(seg[pos+4]) | int(seg[pos+5])<<8
				pos += 8
			case proto.OpFly:
				velX, velY = get16(2), get16(4)
				for count := int(seg[pos+1]); count > 0; count-- {
					posX = (posX + velX) & 0xFFFF
					posY = (posY + velY) & 0xFFFF
				}
				pos += 8
			case proto.OpSize:
				size = int(seg[pos+1])
				pos += 2
			case proto.OpSound, proto.OpWait:
				pos += 2
			case proto.OpSwing:
				pos++
			default:
				pos = len(seg)
			}
		}
	}
	return posX, posY, size
}

func main() {
	tap := flag.String("tap", "", "vcstap's folder")
	dump := flag.String("dump", "", "the probe's dump: the planes, then the RAM")
	all := flag.String("all", "", "write the whole screen's reference here")
	pal := flag.Bool("pal", false, "a PAL console")
	defs := flag.String("defs", "../src/atari2600/gdefs.inc", "the client's definitions (its zero page)")
	flag.Parse()
	tele := vcs.NTSC
	if *pal {
		tele = vcs.PAL
	}
	mem, err := os.ReadFile(*dump)
	if err != nil || len(mem) != vcs.PlaneLen+128 {
		log.Fatalf("%s: not a dump of the planes and the RAM (%v)", *dump, err)
	}
	planes, ram := mem[:vcs.PlaneLen], mem[vcs.PlaneLen:]
	addrs := cells(*defs)
	cell := func(name string) int {
		off, found := addrs[name]
		if !found {
			log.Fatalf("no cell %s in %s", name, *defs)
		}
		return int(ram[off])
	}
	bad := 0
	if cell("MSCR") != 0x10 {
		fmt.Printf("vcscheck: screen %02X, not the hole\n", cell("MSCR"))
		os.Exit(2)
	}
	if cell("VFLAGS")&0x80 == 0 {
		fmt.Printf("vcscheck: no scene is whole (VFLAGS %02X)\n", cell("VFLAGS"))
		os.Exit(2)
	}
	caps := project.Presets["vcs"]
	if *pal {
		caps = project.Presets["vcspal"]
	}
	// the scene with the number the client holds: the newest, or one it
	// replaced (a client that dialled again was sent its scenes from 1):
	// whichever the planes are nearest
	var raw []byte
	var scene *view.Scene
	var want *vcs.Screen
	scenes, _ := filepath.Glob(filepath.Join(*tap, fmt.Sprintf("scene-%d.was-*.bin", cell("VSV"))))
	scenes = append([]string{filepath.Join(*tap, fmt.Sprintf("scene-%d.bin", cell("VSV")))}, scenes...)
	least := -1
	for _, name := range scenes {
		bytesOf, err := os.ReadFile(name)
		if err != nil {
			log.Fatal(err)
		}
		decoded, err := view.Decode(bytesOf, caps)
		if err != nil {
			log.Fatal(err)
		}
		screen, err := look.VcsScreen(decoded, tele)
		if err != nil {
			log.Fatal(err)
		}
		off := 0
		for row := 0; row < vcs.PicH; row++ {
			for col := 0; col < vcs.RowBytes; col++ {
				if planes[vcs.RowAt(row)+col] != screen.Rows[row][col] {
					off++
				}
			}
		}
		if least < 0 || off < least {
			least, raw, scene, want = off, bytesOf, decoded, screen
		}
	}
	// the picture's rows in the planes
	diff := 0
	for row := 0; row < vcs.PicH; row++ {
		for off := 0; off < vcs.RowBytes; off++ {
			if planes[vcs.RowAt(row)+off] != want.Rows[row][off] {
				if diff < 8 {
					fmt.Printf("  row %d byte %d is %02X, the scene makes it %02X\n", row, off, planes[vcs.RowAt(row)+off], want.Rows[row][off])
				}
				diff++
			}
		}
	}
	if planes[0] != want.Rows[vcs.ZoneMid][vcs.RowBack] {
		fmt.Printf("  the planes' first byte is %02X, row %d's colour behind is %02X\n", planes[0], vcs.ZoneMid, want.Rows[vcs.ZoneMid][vcs.RowBack])
		diff++
	}
	bad += diff
	fmt.Printf("vcscheck: scene %d (kind %d, %d bytes): %d of %d plane bytes differ\n", cell("VSV"), scene.Kind, len(raw), diff, vcs.PicH*vcs.RowBytes+1)

	// the STATE's head and the seats' flags: the newest commit the client's
	// bytes are those of (a dump is taken at a quiet moment; the tap may
	// have seen more since)
	const headLen = 43
	differs := func(state []byte, say bool) int {
		count := 0
		for off := 0; off < headLen; off++ {
			if planes[vcs.StateLow+off] != state[off] {
				if say && count < 6 {
					fmt.Printf("  STATE byte %d is %d, committed %d\n", off, planes[vcs.StateLow+off], state[off])
				}
				count++
			}
		}
		for seat := 0; seat < proto.Seats; seat++ {
			if planes[0x1D+seat] != state[proto.OSeats+seat*proto.SeatRec+proto.SFlags] {
				if say {
					fmt.Printf("  seat %d's flags are %02X, committed %02X\n", seat, planes[0x1D+seat], state[proto.OSeats+seat*proto.SeatRec+proto.SFlags])
				}
				count++
			}
		}
		return count
	}
	commits, _ := filepath.Glob(filepath.Join(*tap, "state-*.bin"))
	sort.Strings(commits)
	var state []byte
	which := ""
	for num := len(commits) - 1; num >= 0 && state == nil; num-- {
		one, err := os.ReadFile(commits[num])
		if err == nil && len(one) == proto.StateLen && differs(one, false) == 0 {
			state, which = one, filepath.Base(commits[num])
		}
	}
	if state == nil {
		state, err = os.ReadFile(filepath.Join(*tap, "state.bin"))
		if err != nil || len(state) != proto.StateLen {
			log.Fatalf("no STATE in %s (%v)", *tap, err)
		}
		stale := differs(state, true)
		bad += stale
		fmt.Printf("vcscheck: the STATE bytes kept are no commit's: %d of %d differ from the last\n", stale, headLen+proto.Seats)
	} else {
		fmt.Printf("vcscheck: the %d STATE bytes kept are %s's (of %d commits)\n", headLen+proto.Seats, which, len(commits))
	}

	// what is the client's own
	hflags := cell("HFLAGS")
	loc := look.VcsLocal{
		Mode: cell("MODE"), Aim: cell("AIM"), Club: cell("CLUB"), Level: cell("LEVEL"),
		Message: cell("MSGT") != 0, Playing: hflags&0x01 != 0, Swung: hflags&0x20 != 0,
		Pose: -1, BallY: -1,
	}
	switch loc.Mode {
	case 2:
		loc.Rows = cell("HA") + cell("HA")/2
	case 3, 4:
		loc.Rows = cell("HD")
		loc.Late = int(int8(uint8(cell("HC") - cell("HA"))))
		if loc.Mode == 4 { // the mark stays where it was caught: its height says how late
			height := int(int8(uint8(cell("GMARKH"))))
			loc.Late = -height * 2 / 3
			if look.MarkHeight(loc.Late) != height {
				for late := -80; late <= 30; late++ {
					if look.MarkHeight(late) == height {
						loc.Late = late
					}
				}
			}
		}
	}
	if loc.Playing || loc.Swung {
		if pose := cell("POSE"); pose < 5 {
			loc.Pose = pose
		}
		if row := cell("DOTY"); row < vcs.PicH {
			loc.BallX, loc.BallY = cell("DOTX"), row
			loc.BallW = 1 << (cell("DOTW") >> 4 & 3)
		}
	}
	if planes[0x233]&1 != 0 && os.Getenv("TALK") != "" { // TALKF: the commentary has words
		talk, err := os.ReadFile(filepath.Join(*tap, os.Getenv("TALK")))
		if err != nil {
			log.Fatal(err)
		}
		loc.Talk = string(talk)
	}
	var names [proto.Seats]string
	for seat := range names {
		rec := state[proto.OSeats+seat*proto.SeatRec:]
		names[seat] = strings.TrimRight(string(rec[proto.SName:proto.SName+proto.NameLen]), "\x00")
	}
	cat, err := os.ReadFile(filepath.Join(*tap, "catalog.bin"))
	if err != nil {
		log.Fatal(err)
	}
	scr, err := look.VcsLive(scene, state, names, cat, loc, tele)
	if err != nil {
		log.Fatal(err)
	}

	// a shot played to its end: the ball where the script leaves it
	if loc.Swung && !loc.Playing {
		sid := int(ram[addrs["DSID"]])
		files, _ := filepath.Glob(filepath.Join(*tap, fmt.Sprintf("script-%d-*.bin", sid)))
		sort.Slice(files, func(one, two int) bool {
			num := func(name string) int {
				parts := strings.Split(strings.TrimSuffix(filepath.Base(name), ".bin"), "-")
				val, _ := strconv.Atoi(parts[len(parts)-1])
				return val
			}
			return num(files[one]) < num(files[two])
		})
		var segs [][]byte
		for _, name := range files {
			seg, err := os.ReadFile(name)
			if err != nil {
				log.Fatal(err)
			}
			segs = append(segs, seg)
		}
		if len(segs) == 0 {
			fmt.Printf("vcscheck: no script %d in the tap\n", sid)
			bad++
		} else {
			posX, posY, size := flight(segs)
			wantX, wantY := vcs.FlightLeft(posX, size&0x7F), posY>>8
			if size&0x7F == 0 || wantY >= vcs.PicH {
				wantY = -1
			}
			gotX, gotY := loc.BallX, loc.BallY
			if wantY < 0 {
				wantX, gotX = 0, 0
			}
			fmt.Printf("vcscheck: shot %d (%d segments): the ball is at clock %d row %d, its script ends at %d, %d\n", sid, len(segs), gotX, gotY, wantX, wantY)
			if gotX != wantX || gotY != wantY {
				bad++
			}
		}
	}
	if *all != "" {
		font, err := vcs.LoadFont()
		if err != nil {
			log.Fatal(err)
		}
		if err := os.WriteFile(*all, scr.Codes(font), 0o644); err != nil {
			log.Fatal(err)
		}
	}
	if bad != 0 {
		os.Exit(1)
	}
}
