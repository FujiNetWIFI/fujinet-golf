// arccheck holds the Arcadia 2001 client's screen in a live game to the
// server's model of it (internal/arcadia).
//
//	arccheck [-v] LISTINGS TAP RECORD
//
// RECORD is what tools/arcsim's `record` wrote while a game ran: the
// console's display and the cart's RAM, a screen after another, each taken
// as the client begins its next pass; TAP is cmd/vcstap's folder of
// the same game, for the scenes; LISTINGS the image's folder of listings,
// for where everything is. For each screen of a hole the model draws the
// scene, and on it what the STATE and the client's own turn say should be
// there: the pin, the golfer, the ball, the aim mark, the gauge, both rows
// of words. A cell or a sprite that differs is a fault.
package main

import (
	"bytes"
	"flag"
	"fmt"
	"log"
	"os"
	"path/filepath"
	"regexp"
	"strconv"
	"strings"

	"fujigolf/internal/arcadia"
	"fujigolf/internal/game"
	"fujigolf/internal/look"
	"fujigolf/internal/project"
	"fujigolf/internal/proto"
	"fujigolf/internal/sim"
	"fujigolf/internal/view"
)

// A record: the frame's number, then the memory in three stretches.
var stretches = [3][2]int{{0x1800, 0x300}, {0x0600, 0x200}, {0x2900, 0x200}}

const recLen = 4 + 0x700

type rec struct {
	sym   map[string]int
	frame int
	mem   []byte
}

func (rc *rec) at(addr int) int {
	off := 0
	for _, part := range stretches {
		if addr >= part[0] && addr < part[0]+part[1] {
			return int(rc.mem[off+addr-part[0]])
		}
		off += part[1]
	}
	log.Fatalf("$%04X is not in the record", addr)
	return 0
}

func (rc *rec) byte(name string, off int) int {
	addr, ok := rc.sym[name]
	if !ok {
		log.Fatalf("no %s in the listings", name)
	}
	return rc.at(addr + off)
}
func (rc *rec) state(off int) int   { return rc.byte("ST", off) }
func (rc *rec) state16(off int) int { return rc.state(off) | rc.state(off+1)<<8 }
func (rc *rec) stretch(name string, size int) []byte {
	out := make([]byte, size)
	for off := range out {
		out[off] = byte(rc.byte(name, off))
	}
	return out
}

// the client's numbers (equ.inc)
const (
	modeIdle = iota
	modeAim
	modeUp
	modeDown
	modeSent
)
const (
	flagField = 0x80
	leftDot   = 43
	downAt    = 256 - 27
)

// messages, from the catalog's own list
var _, messages = look.CatalogNames(game.Catalog())

func symbols(dir string) map[string]int {
	sym := map[string]int{}
	files, _ := filepath.Glob(filepath.Join(dir, "golf_p*.lst"))
	if len(files) == 0 {
		log.Fatalf("no listings in %s", dir)
	}
	entry := regexp.MustCompile(`\b([A-Z_][A-Z0-9_]*)\s*:\s*([0-9A-F]+) [C-]`)
	for _, file := range files {
		text, err := os.ReadFile(file)
		if err != nil {
			log.Fatal(err)
		}
		for _, hit := range entry.FindAllStringSubmatch(string(text), -1) {
			if val, err := strconv.ParseInt(hit[2], 16, 32); err == nil {
				if _, have := sym[hit[1]]; !have {
					sym[hit[1]] = int(val)
				}
			}
		}
	}
	return sym
}

// scene is the tap's scene with the header the client holds.
func scene(tap string, num int, header []byte) (*view.Scene, bool) {
	files, _ := filepath.Glob(filepath.Join(tap, fmt.Sprintf("scene-%d.*bin", num)))
	for _, file := range files {
		data, err := os.ReadFile(file)
		if err == nil && bytes.HasPrefix(data, header) {
			sc, err := view.Decode(data, project.Presets["arcadia"])
			if err != nil {
				log.Fatal(err)
			}
			return sc, true
		}
	}
	return nil, false
}

func name(rc *rec, seat int) string {
	text := rc.stretch("ST", proto.StateLen)[proto.OSeats+seat*proto.SeatRec:][:8]
	return strings.TrimRight(string(text), "\x00")
}

// atRest is whether the ball the console shows lies where the scene has it.
func atRest(rc *rec, sc *view.Scene) bool {
	return sc.BallX >= 0 && rc.at(0x18F7) == arcadia.Dot(sc.BallX)+leftDot &&
		rc.at(0x18F6) == downAt-(sc.BallY*4+4-arcadia.BallShape[2][1])
}

// The client's colon is drawn where the green's fall goes.
func colon(scr *arcadia.Screen) {
	scr.Own[arcadia.FallGlyph-0x3C] = [8]uint8{0, 0, 0x18, 0x18, 0, 0x18, 0x18, 0}
}

// words is a row of the commentary: Text, and its colons.
func words(scr *arcadia.Screen, text string, row int) {
	scr.Text(row, text)
	for col := 0; col < len(text) && col < arcadia.WordCols; col++ {
		if text[col] == ':' {
			scr.Cells[row*arcadia.Cols+1+col] = arcadia.OnCyan | arcadia.FallGlyph
		}
	}
}

// want is the screen the model makes of a record. played: a shot has been
// played on this scene, so its ball lies where the flight left it.
func want(rc *rec, sc *view.Scene, played bool) (scr *arcadia.Screen, markKnown bool) {
	scr = look.ArcadiaScreen(sc)
	mode, playing := rc.byte("MODE", 0), rc.byte("PLAYNG", 0) != 0
	subject, seat, sub := rc.state(proto.OSubject), rc.byte("MYSEAT", 0), rc.state(proto.OSub)
	taken := subject < proto.Seats
	gauge := rc.byte("GAUGON", 0) != 0
	level := rc.byte("BARP", 0)
	markKnown = true

	// what stands on it
	if sc.Kind != proto.SkMap {
		pose := 0
		switch {
		case playing || played:
			pose = rc.byte("POSED", 0)
		case mode == modeUp || mode == modeDown || mode == modeSent:
			pose = look.GaugePose(level)
		}
		if sc.Kind == proto.SkView && sc.BallX >= 0 && taken {
			scr.Golfer(pose, sc.BallX, sc.BallY, subject)
		}
		switch {
		case playing && atRest(rc, sc): // (the flight has not moved it yet)
			scr.SetBall(sc.BallX, sc.BallY, 2, -1)
			markKnown = false
		case playing || played:
			col := int(int16(rc.byte("BXI", 0) | rc.byte("BXI", 1)<<8))
			row, shadow, size := rc.byte("BYF", 1), rc.byte("SYF", 1), rc.byte("BSIZE", 0)
			if size&proto.SizeNoShadow != 0 || shadow >= arcadia.PicH {
				shadow = -1
			}
			size = min(size&^proto.SizeNoShadow, 3)
			if size > 0 && col >= 0 && col < arcadia.PicW && row < arcadia.PicH {
				scr.SetBall(col, row, size, shadow)
			}
		case sc.BallX >= 0:
			scr.SetBall(sc.BallX, sc.BallY, 2, -1)
		}
		if !playing {
			switch {
			case mode == modeAim || mode == modeUp:
				scr.Aim(rc.byte("AIM", 0), sc.AimRow)
			case mode == modeIdle && taken && sub == proto.SsAim:
				scr.Aim(rc.state(proto.OAimX), sc.AimRow)
			case mode == modeIdle:
				scr.Sprites[arcadia.Mark].On = false
			case mode == modeSent: // (the aim mark or the gauge's, until the flight)
				markKnown = false
			}
		}
		if gauge {
			mark := scr.Sprites[arcadia.Mark]
			switch mode {
			case modeDown:
				late := int(int8(rc.byte("FALLT", 0) - rc.byte("FALLN", 0)))
				mark := -(late * 3 / 2)
				if late == int(int8(-rc.byte("FALLN", 0))) { // it has not begun to fall
					markKnown = false
				}
				scr.Gauge(level, max(mark, -arcadia.GaugeLow), true)
			case modeSent:
				scr.Gauge(level, 0, true)
				markKnown = false
			default:
				scr.Gauge(level, 0, false)
				scr.Sprites[arcadia.Mark] = mark
			}
		}
	} else if seat < proto.Seats && rc.state(proto.OSeats+seat*proto.SeatRec+proto.SFlags)&proto.SfUsed != 0 {
		at := proto.OSeats + seat*proto.SeatRec
		if col := rc.state16(at + proto.SMapX); col < arcadia.PicW {
			scr.SetBall(col, rc.state(at+proto.SMapY), 2, -1)
		}
	}

	// the words
	header := func() {
		clock := -1
		if sub == proto.SsAim && rc.state(proto.OClock) < 100 {
			clock = rc.state(proto.OClock)
		}
		scr.Header(rc.state(proto.OHole), rc.state(proto.OPar), rc.state(proto.OWindMph), (rc.state(proto.OWindDir)+1)/2, clock)
	}
	club := rc.state(proto.OClub)
	if mode != modeIdle {
		club = rc.byte("CLUB", 0)
	}
	club = min(club, len(sim.Clubs)-1)
	stick := sim.Clubs[club]
	dist, feet, lie := rc.state16(proto.ODist), rc.state(proto.OUnit) != 0, rc.state(proto.OLie)
	leaving, bar := rc.byte("LEAVEJ", 0) != 0, mode == modeUp || mode == modeDown
	// the commentary, in the last shot's place but not in our shot's
	talk := strings.TrimRight(string(rc.stretch("TALK", proto.TextMin+1)), "\x00")
	if at := strings.IndexByte(talk, 0); at >= 0 {
		talk = talk[:at]
	}
	said := rc.byte("MSGJ", 0) != 0 && talk != "" && mode != modeAim
	switch {
	case sc.Kind == proto.SkMap:
		header()
		scr.WordsMap()
	case leaving:
		header()
		scr.Text(arcadia.WordRow, "CLEAR TO LEAVE")
	case bar:
		header()
		scr.WordsPower(stick.Name, rc.byte("POWER", 0))
	case said && len(talk) > arcadia.WordCols:
		cut := strings.LastIndexByte(talk[:arcadia.WordCols+1], ' ')
		if cut <= 0 {
			cut = arcadia.WordCols
		}
		colon(scr)
		words(scr, talk[:cut], arcadia.HeadRow)
		words(scr, talk[min(cut+1, len(talk)):], arcadia.WordRow)
	case said:
		header()
		colon(scr)
		words(scr, talk, arcadia.WordRow)
	case rc.byte("MSGJ", 0) != 0 && talk == "":
		msg, yards := rc.state(proto.OMsg), 0
		if msg < proto.MsgGimme {
			yards = rc.state16(proto.OMsgVal)
		}
		scr.WordsMessage(name(rc, rc.state(proto.OMsgSeat)&7), messages[msg], yards)
	case !taken:
		header()
		scr.Text(arcadia.WordRow, "")
	case subject != seat:
		header()
		scr.WordsOther(name(rc, subject), dist, feet, lie)
	default:
		header()
		carry, unit := int(stick.Carry), "Y"
		if club == sim.Putter && rc.state(proto.OPuttFt) != 0 {
			carry, unit = rc.state(proto.OPuttFt), "F"
		}
		way := "Y"
		if feet {
			way = "F"
		}
		if feet && unit == "F" && rc.state(proto.OFallPct) != 0 {
			scr.WordsPutt(stick.Name, carry, dist, (rc.state(proto.OFallDir)+1)/2, rc.state(proto.OFallPct))
			break
		}
		left := fmt.Sprintf("%s %d", stick.Name, carry)
		if unit == "F" {
			left += unit
		}
		scr.Text(arcadia.WordRow, fmt.Sprintf("%-12s%s", fmt.Sprintf("%s %d%s", left, dist, way), arcadia.Lies[lie]))
	}
	return scr, markKnown
}

func compare(rc *rec, scr *arcadia.Screen, markKnown bool) (faults []string) {
	bad := func(form string, args ...any) { faults = append(faults, fmt.Sprintf(form, args...)) }
	for spot, code := range scr.Cells {
		addr := 0x1800 + spot
		if spot >= 13*16 {
			addr = 0x1A00 + spot - 13*16
		}
		if have := rc.at(addr); have != int(code) {
			bad("cell %d,%d is $%02X, not $%02X", spot%16, spot/16, have, code)
		}
	}
	tints := [4]int{rc.at(0x19FB) >> 3 & 7, rc.at(0x19FB) & 7, rc.at(0x19FA) >> 3 & 7, rc.at(0x19FA) & 7}
	tall := [4]bool{rc.at(0x19FB)&0x80 == 0, rc.at(0x19FB)&0x40 == 0, rc.at(0x19FA)&0x80 == 0, rc.at(0x19FA)&0x40 == 0}
	what := [4]string{"shirt", "flag", "mark", "ball"}
	for num, spr := range scr.Sprites {
		if num == arcadia.Mark && !markKnown {
			continue
		}
		down, across := rc.at(0x18F0+2*num), rc.at(0x18F1+2*num)
		if on := down != 0; on != spr.On {
			if on && num == arcadia.Shirt && across == 0 {
				continue // (over the left edge)
			}
			bad("the %s is on: %v, not %v", what[num], on, spr.On)
			continue
		} else if !on {
			continue
		}
		if across != spr.Left+leftDot || down != downAt-spr.Top {
			bad("the %s is at %d,%d, not %d,%d", what[num], across-leftDot, downAt-down, spr.Left, spr.Top)
		}
		if tints[num] != int(spr.Tint) || tall[num] != spr.Tall {
			bad("the %s is tint %d tall %v, not %d %v", what[num], tints[num], tall[num], spr.Tint, spr.Tall)
		}
		for row, line := range spr.Art {
			if have := rc.at(0x1980 + 8*num + row); have != int(line) {
				bad("the %s's row %d is $%02X, not $%02X", what[num], row, have, line)
				break
			}
		}
	}
	for num, art := range scr.Own {
		if art == [8]uint8{} {
			continue // (its arrow is not shown)
		}
		for row, line := range art {
			if have := rc.at(0x19A0 + 8*num + row); have != int(line) {
				bad("character $%02X's row %d is $%02X, not $%02X", 0x3C+num, row, have, line)
				break
			}
		}
	}
	return faults
}

func main() {
	log.SetFlags(0)
	verbose := flag.Bool("v", false, "say what each screen was")
	flag.Parse()
	if flag.NArg() != 3 {
		log.Fatal("usage: arccheck [-v] LISTINGS TAP RECORD")
	}
	sym := symbols(flag.Arg(0))
	data, err := os.ReadFile(flag.Arg(2))
	if err != nil {
		log.Fatal(err)
	}
	seen, held, wrong, unknown := 0, 0, 0, 0
	kinds := map[string]int{}
	lastPlaced, played := -1, false
	var lastState []byte
	arriving := 0
	for ; len(data) >= recLen; data = data[recLen:] {
		seen++
		rc := &rec{sym: sym, frame: int(data[0]) | int(data[1])<<8 | int(data[2])<<16, mem: data[4:recLen]}
		if rc.byte("FLAGS", 0)&flagField == 0 || rc.byte("VWHOLE", 0) != 1 || rc.byte("PLACED", 0) != rc.byte("VSV", 0) {
			lastPlaced, played = -1, false
			continue
		}
		if placed := rc.byte("PLACED", 0); placed != lastPlaced {
			lastPlaced, played = placed, false
		}
		// the STATE's patches go in as they arrive, its commit after them: a
		// screen taken between the two still says the last one
		state := rc.stretch("ST", proto.StateLen)
		if moved := !bytes.Equal(state, lastState); moved && lastState != nil {
			lastState = state
			arriving++
			continue
		}
		lastState = state
		sc, have := scene(flag.Arg(1), rc.byte("VSV", 0), rc.stretch("VHDR", proto.SceneHdr))
		if !have {
			unknown++
			continue
		}
		playing := rc.byte("PLAYNG", 0) != 0
		played = played || playing
		if played && !playing && rc.byte("RESTST", 0) != rc.state(proto.OSubject) {
			played = false
		}
		// the next player from the same spot: placed again
		if played && !playing && atRest(rc, sc) && rc.byte("POSED", 0) == 0 {
			played = false
		}
		scr, markKnown := want(rc, sc, played)
		held++
		label := [3]string{"view", "putt", "map"}[sc.Kind]
		switch {
		case playing:
			label += ", flight"
		case played:
			label += ", after the shot"
		default:
			label += [5]string{", looking on", ", aiming", ", the gauge up", ", the mark falling", ", hit"}[rc.byte("MODE", 0)]
		}
		if rc.byte("MSGJ", 0) != 0 {
			label += ", a message"
		}
		kinds[label]++
		faults := compare(rc, scr, markKnown)
		if len(faults) > 0 {
			wrong++
			if wrong <= 12 || *verbose {
				fmt.Printf("frame %d (%s, scene %d): %d faults: %s\n", rc.frame, label, rc.byte("VSV", 0), len(faults), strings.Join(faults[:min(len(faults), 4)], "; "))
			}
		} else if *verbose {
			fmt.Printf("frame %d (%s): right\n", rc.frame, label)
		}
	}
	for label, count := range kinds {
		fmt.Printf("  %5d %s\n", count, label)
	}
	fmt.Printf("arccheck: %d screens recorded, %d of a hole held to the model, %d wrong, %d as a STATE arrived, %d with no scene in the tap\n", seen, held, wrong, arriving, unknown)
	if wrong > 0 || held == 0 {
		os.Exit(1)
	}
}
