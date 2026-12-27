// chfcheck holds the Channel F client's screen in a live game to the
// server's model of it (internal/chf).
//
//	chfcheck [-v] LISTING RECORD
//
// RECORD is what tools/chfsim's record() wrote while a game ran: the
// cart's RAM and the video memory, a screen after another, each taken as
// the client waits for the next tick; LISTING is the image's, for where
// everything is. For each screen of a hole the model draws the picture
// from its classes, and on it what the STATE, the scene's header and the
// play say should be there: the golfer, the aim mark, the ball, the
// gauge, both rows of words. A pixel or a palette that differs is a
// fault.
package main

import (
	"flag"
	"fmt"
	"log"
	"os"
	"regexp"
	"strconv"
	"strings"

	"fujigolf/internal/chf"
	"fujigolf/internal/game"
	"fujigolf/internal/look"
	"fujigolf/internal/proto"
	"fujigolf/internal/sim"
)

const ramAt = 0x8000

// rec is a screen of the record.
type rec struct {
	sym  map[string]int
	ram  []byte
	vram []byte
}

func (rc *rec) at(name string) int {
	addr, ok := rc.sym[name]
	if !ok {
		log.Fatalf("no %s in the listing", name)
	}
	return addr - ramAt
}
func (rc *rec) byte(name string, off int) int   { return int(rc.ram[rc.at(name)+off]) }
func (rc *rec) word(name string, off int) int   { return rc.byte(name, off) | rc.byte(name, off+1)<<8 }
func (rc *rec) signed(name string, off int) int { return int(int16(rc.word(name, off))) }

// the client's numbers (p_hole.inc)
const (
	modeIdle = iota
	modeAim
	modeUp
	modeDown
	modeSent
)

// lies and messages, from the catalog's own list
var lies, messages = look.CatalogNames(game.Catalog())

// model draws the screen the client should be showing; why is what the
// record itself says against its own state ("" if nothing).
func (rc *rec) model() (scr *chf.Screen, why string) {
	state := func(off int) int { return rc.byte("ST", off) }
	header := func(off int) int { return rc.byte("VHDR", off) }
	scr = chf.NewScreen()
	pix := make([]uint8, chf.PicW*chf.PicH)
	for row := 0; row < chf.PicH; row++ {
		for col := 0; col < chf.PicW; col++ {
			pix[row*chf.PicW+col] = uint8(rc.byte("PIC", row*chf.Wide+col) & 15)
		}
	}
	kind := header(proto.SnKind)
	horizon := header(proto.SnHorizon)
	if horizon == proto.NoHorizon {
		horizon = -1
	}
	scr.Picture(pix, kind, horizon)
	placed := rc.byte("PLACED", 0) != 0 && rc.byte("PLACED", 0) == rc.byte("VSV", 0)
	mode, playing := rc.byte("MODE", 0), rc.byte("PLAYNG", 0) != 0
	subject, sub := state(proto.OSubject), state(proto.OSub)
	mine := subject != proto.NoSeat && subject == rc.byte("MYSEAT", 0)
	ready := rc.byte("VWHOLE", 0) == 1 && rc.byte("VSV", 0) == state(proto.OSV) && kind != proto.SkMap
	ballX, ballY := rc.signed("VHDR", proto.SnBallX), header(proto.SnBallY)
	if placed {
		tall := header(proto.SnPinH)
		if kind == proto.SkMap {
			tall = 5
		}
		scr.Pin(rc.signed("VHDR", proto.SnPinX), header(proto.SnPinY), tall)
	}
	if pose := rc.byte("POSED", 0); pose != 0xFF {
		scr.Golfer(pose, ballX, ballY, rc.byte("POSEST", 0))
		if ready && !playing && placed && mode < modeUp && subject < proto.Seats && rc.byte("POSEST", 0) != subject {
			why = fmt.Sprintf("seat %d's golfer for seat %d's shot", rc.byte("POSEST", 0), subject)
		}
	} else if ready && placed && kind == proto.SkView && ballX >= 0 {
		why = "no golfer"
	}
	aim := rc.byte("AIMON", 0) != 0
	// (a STATE that has come before its picture leaves the last one as it was)
	if want := subject != proto.NoSeat && (sub == proto.SsAim || mode != modeIdle); ready && placed && !playing && want != aim {
		why = fmt.Sprintf("the aim mark: up %v, not %v", aim, want)
	}
	if aim {
		quarter := rc.word("AIM", 0)
		if mode == modeIdle {
			quarter = state(proto.OAimX) | state(proto.OAimX+1)<<8
		}
		scr.Aim(quarter, header(proto.SnAimRow))
	}
	if size := rc.byte("BALLSZ", 0); size > 0 {
		shadow, col := rc.byte("BALLSH", 0), rc.byte("BALLX", 0)
		if shadow == 0xFF {
			shadow = -1
		}
		scr.Ball(int(int8(col)), rc.byte("BALLY", 0), size, shadow)
	}
	if rc.byte("GAUGON", 0) != 0 {
		level, mark, falling := 0, 0, rc.byte("GAUGMK", 0) != 0xFF
		if mode == modeUp || mode == modeDown || mode == modeSent {
			level = rc.byte("BARP", 1)
		}
		for falling && mark < chf.GaugeMax && chf.GaugeRow(mark) != rc.byte("GAUGMK", 0) {
			mark++
		}
		for falling && mark > -chf.GaugeLow && chf.GaugeRow(mark) != rc.byte("GAUGMK", 0) {
			mark--
		}
		scr.Gauge(level, mark, falling)
	} else if mode == modeUp || mode == modeDown {
		why = "a swing with no gauge"
	}

	clock := -1
	if sub == proto.SsAim && state(proto.OClock) != 0xFF {
		clock = state(proto.OClock)
	}
	scr.Header(state(proto.OHole), state(proto.OPar), state(proto.OWindMph), (state(proto.OWindDir)+1)>>1&7, clock)
	club := rc.byte("CLUB", 0)
	if mode == modeIdle {
		club = state(proto.OClub)
	}
	reach, putter := int(sim.Clubs[club].Carry), false
	if state(proto.OPuttFt) != 0 && club == sim.Putter {
		reach, putter = state(proto.OPuttFt), true
	}
	dist, feet := state(proto.ODist)|state(proto.ODist+1)<<8, state(proto.OUnit) != 0
	talk := ""
	for i := 0; i < 24 && rc.byte("TALK", i) != 0; i++ {
		talk += string(rune(rc.byte("TALK", i)))
	}
	switch {
	case placed && kind == proto.SkMap:
		scr.WordsMap()
	case mode == modeUp || mode == modeDown:
		scr.WordsPower(sim.Clubs[club].Name, reach, putter, rc.byte("POWER", 0))
	case talk != "" && mode != modeAim && (rc.byte("TALKJ", 0) != 0 || subject == proto.NoSeat):
		scr.WordsNone()
		scr.Text(chf.WordsTop, (chf.Cols-len(talk))/2, chf.Blue, talk)
	case talk == "" && rc.byte("MSGJ", 0) != 0:
		num, yards := state(proto.OMsg), 0
		if num < proto.MsgGimme {
			yards = state(proto.OMsgVal) | state(proto.OMsgVal+1)<<8
		}
		scr.WordsMessage(state(proto.OMsgSeat), messages[num], yards)
	case subject == proto.NoSeat:
		scr.WordsNone()
	case mine:
		scr.WordsShot(sim.Clubs[club].Name, reach, putter, dist, feet, lies[state(proto.OLie)],
			(state(proto.OFallDir)+1)>>1&7, state(proto.OFallPct))
	default:
		at := rc.at("ST") + proto.OSeats + subject*proto.SeatRec
		name := strings.TrimRight(string(rc.ram[at:at+proto.NameLen]), "\x00 ")
		scr.WordsOther(subject, strings.ToUpper(name), dist, feet, lies[state(proto.OLie)])
	}
	return scr, why
}

func main() {
	verbose := flag.Bool("v", false, "say what every screen has on it")
	flag.Parse()
	if flag.NArg() != 2 {
		flag.Usage()
		os.Exit(2)
	}
	sym := symbols(flag.Arg(0))
	data, err := os.ReadFile(flag.Arg(1))
	if err != nil {
		log.Fatal(err)
	}
	ramLen := sym["RAMEND"] - ramAt
	size := ramLen + chf.Wide*chf.High
	if len(data) == 0 || len(data)%size != 0 {
		log.Fatalf("%s: %d bytes are no whole number of screens (%d each)", flag.Arg(1), len(data), size)
	}
	held, other, part, bad, talked := 0, 0, 0, 0, 0
	seen := map[string]int{}
	for num := 0; num < len(data)/size; num++ {
		one := data[num*size:][:size]
		rc := &rec{sym: sym, ram: one[:ramLen], vram: one[ramLen:]}
		if rc.byte("SHOWN", 0) != 2 || rc.byte("CARDUP", 0) != 0 || rc.byte("VMODE", 0) != 1 {
			other++
			continue
		}
		if rc.byte("VWHOLE", 0) == 0 { // a picture on its way
			part++
			continue
		}
		held++
		scr, why := rc.model()
		differ, first := 0, ""
		for at, want := range look.ChfMemory(scr) {
			if rc.vram[at] != want {
				if differ == 0 {
					first = fmt.Sprintf("(%d,%d) is %d, not %d", at%chf.Wide, at/chf.Wide, rc.vram[at], want)
				}
				differ++
			}
		}
		text := fmt.Sprintf("kind %d mode %d playing %d words %d golfer %d ball %d aim %d gauge %d", rc.byte("VHDR", proto.SnKind),
			rc.byte("MODE", 0), rc.byte("PLAYNG", 0), rc.byte("WORDSW", 0), rc.byte("POSED", 0),
			rc.byte("BALLSZ", 0), rc.byte("AIMON", 0), rc.byte("GAUGON", 0))
		seen[text]++
		if rc.byte("WORDSW", 0) == 6 {
			talked++
		}
		if differ > 0 || why != "" {
			bad++
			if bad <= 20 {
				fmt.Printf("screen %d (jiffy %d): %d differ, %s %s [%s]\n", num, rc.word("JIFFY", 0), differ, first, why, text)
			}
		} else if *verbose {
			fmt.Printf("screen %d: ok [%s]\n", num, text)
		}
	}
	fmt.Printf("chfcheck: %d screens of a hole held to the model, %d wrong; %d of a picture on its way, %d of words; %d different states\n",
		held, bad, part, other, len(seen))
	fmt.Printf("chfcheck: %d of them with the commentary\n", talked)
	if bad > 0 || held == 0 {
		os.Exit(1)
	}
}

var entry = regexp.MustCompile(`([A-Z_][A-Z0-9_]*)\s*:\s*([0-9A-F]+)\s+\S\s*\|`)

// symbols reads the table at the end of an AS listing.
func symbols(name string) map[string]int {
	data, err := os.ReadFile(name)
	if err != nil {
		log.Fatal(err)
	}
	out := map[string]int{}
	_, table, _ := strings.Cut(string(data), "Symbol Table")
	for _, found := range entry.FindAllStringSubmatch(table, -1) {
		if val, err := strconv.ParseInt(found[2], 16, 32); err == nil {
			out[found[1]] = int(val)
		}
	}
	return out
}
