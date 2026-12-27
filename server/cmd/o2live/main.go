// Command o2live holds the real Odyssey 2 client to the server's model of
// its screen (internal/look O2Live), pixel for pixel.
//
//	o2live -feed :9914 -tap DIR -scenario FILE [-every N] [-shots]
//
// is a server that plays no game: it sends each of the built-in courses'
// views with a STATE made up for it, and the next one when the client's M key
// asks for it; with -shots, some views and a shot in each; with -hard N, N
// scenes nobody drew, at the limits of what a server may send. FILE is the
// tools/o2sim scenario that goes with it, written at once.
//
//	o2live -check -tap DIR -sim LOG -shots-in DIR -lst golf_p4.lst
//
// reads what tools/o2sim said (its RAM lines: each shot's memory) and holds
// every picture to what the client's memory says it should be, and that
// memory to what was sent. DIR is the feed's, or cmd/vcstap's of a live round.
//
// With -live the log is o2sim's `record`, four frames now and then of a whole
// game: its text screens and the title are read too, and nothing is said of a
// ball's flight between them.
//
//	o2live -read SHOT.png...
//
// says what a text screen's shots read, and how many half dots of each are
// neither letters nor its two marks.
package main

import (
	"bufio"
	"bytes"
	"encoding/hex"
	"flag"
	"fmt"
	"image"
	"image/color"
	"image/png"
	"io"
	"log"
	"math/rand"
	"net"
	"os"
	"path/filepath"
	"sort"
	"strings"
	"sync"
	"time"

	"fujigolf/internal/course"
	"fujigolf/internal/game"
	"fujigolf/internal/look"
	"fujigolf/internal/o2"
	"fujigolf/internal/project"
	"fujigolf/internal/proto"
	"fujigolf/internal/sim"
	"fujigolf/internal/view"
)

// trial is a view to show, and the shot played in it.
type trial struct {
	name  string
	scene []byte
	kind  int
	aim   int
	segs  [][]byte
	long  int // the shot's frames
	swing bool
}

func put16(state []byte, off, val int) { state[off], state[off+1] = byte(val), byte(val>>8) }

// hard makes scenes at the limits of what the server may send: changes as
// near as they may be, every load, every character, in any colours. fit is a
// real view, for the rest of the scene.
func hard(count int, cp project.Caps, fit *project.Fitted) (all []trial) {
	rnd := rand.New(rand.NewSource(8244))
	for num := 0; num < count; num++ {
		var pic o2.Picture
		row, loads := 0, 1
		for len(pic.Bands) < o2.MaxBands && row <= o2.PicH-o2.AfterInk {
			band := o2.Band{Row: row, Back: uint8(rnd.Intn(8)), Grid: uint8(rnd.Intn(16)), Load: row == 0}
			if row > 0 && loads < o2.MaxLoads && rnd.Intn(2) == 0 && row <= o2.PicH-o2.AfterGrd {
				band.Load = true
				loads++
			}
			if band.Load {
				for col := range band.Cols {
					band.Cols[col] = uint8(rnd.Intn(64))
				}
			}
			pic.Bands = append(pic.Bands, band)
			switch {
			case row == 0:
				row = 2 + 2*rnd.Intn(8)
				if num%3 == 0 { // (down to the picture's very end)
					row = o2.PicH - 2*rnd.Intn(4) - 9*o2.AfterInk
				}
			case band.Load:
				row += o2.AfterGrd
			default:
				row += o2.AfterInk
			}
			if num%2 == 0 {
				row += 2 * rnd.Intn(4)
			}
		}
		for at := 0; at < o2.MaxQuads; at++ {
			qd := o2.Quad{X: 88 - 8*(at&1), Y: 4 + 30*at}
			for spot := range qd.At {
				qd.At[spot] = o2.Char{X: qd.X + 16*spot, Y: qd.Y, Glyph: uint8(rnd.Intn(64)), Ink: uint8(8 + rnd.Intn(8))}
			}
			pic.Quads = append(pic.Quads, qd)
		}
		for at := 0; at < cp.VdcSingles(proto.SkView); at++ {
			pic.Singles = append(pic.Singles, o2.Char{X: 24 + 8*(at&3), Y: 2 + 18*at, Glyph: uint8(rnd.Intn(64)), Ink: uint8(8 + rnd.Intn(8))})
		}
		fit.Vdc = &pic
		all = append(all, trial{name: fmt.Sprintf("hard-%03d", num), scene: fit.Scene(), kind: proto.SkView, aim: fit.AimX})
	}
	return
}

func trials(every, made int, shots bool, shape string) (all []trial) {
	cp := project.Presets[shape]
	num := 0
	for _, name := range []string{"sio-springs", "cartridge-creek"} {
		data, err := os.ReadFile("courses/" + name + ".json")
		if err != nil {
			log.Fatal(err)
		}
		crs, err := course.Parse(data)
		if err != nil {
			log.Fatal(err)
		}
		for hi := range crs.Holes {
			h := &crs.Holes[hi]
			mid := h.Tee.Add(h.Pin.Sub(h.Tee).Mul(0.6))
			near := h.Pin.Add(course.Dir(h.Pin.Heading(h.Tee)).Mul(40))
			far := h.Pin.Add(course.Pt{X: 6, Y: -3})
			for _, one := range []struct {
				tag  string
				cam  *project.Camera
				from course.Pt
				lie  sim.Lie
				sw   sim.Swing
			}{
				{"tee", project.View(cp, h.Tee, h.Tee.Heading(h.Pin)), h.Tee, sim.LieTee,
					sim.Swing{Club: 0, Heading: h.Tee.Heading(h.Pin), Power: 1, Snap: float64(hi%3-1) * 0.7}},
				{"mid", project.View(cp, mid, mid.Heading(h.Pin)+0.3), mid, sim.LieRough,
					sim.Swing{Club: 6, Heading: mid.Heading(h.Pin) + 0.2, Power: 0.8}},
				{"near", project.View(cp, near, near.Heading(h.Pin)), near, sim.LieFairway,
					sim.Swing{Club: 11, Heading: near.Heading(h.Pin), Power: 0.45}},
				{"pin", project.View(cp, h.Pin, 2.5), h.Pin, sim.LieFairway, sim.Swing{Club: 9, Heading: 2.5, Power: 1}},
				{"putt", project.Putt(cp, far, h.Pin), far, sim.LieGreen,
					sim.Swing{Club: sim.Putter, Heading: far.Heading(h.Pin) + 0.05, Power: 0.8, PuttMax: 12}},
				{"map", project.Map(cp, h), h.Tee, 0, sim.Swing{}},
			} {
				if num++; num%every != 0 || shots && one.tag == "map" {
					continue
				}
				fit := project.Fit(project.Render(h, one.cam, cp, h.Tee.Heading(h.Pin)), cp)
				if made > 0 && one.tag == "tee" {
					return hard(made, cp, fit)
				}
				got := trial{name: fmt.Sprintf("%s-%02d-%s", name[:3], hi+1, one.tag), scene: fit.Scene(), kind: one.cam.Kind}
				sc, err := view.Decode(got.scene, cp)
				if err != nil {
					log.Fatal(err)
				}
				got.aim = sc.AimX
				if shots {
					res := sim.Shot(h, one.from, one.lie, one.sw, sim.Cond{Seed: uint64(num), Wind: course.Pt{X: 3, Y: -2}})
					got.segs = project.Script(fit.Picture, res, cp, one.tag == "putt")
					frames, err := view.Play(got.segs)
					if err != nil {
						log.Fatal(err)
					}
					got.long = len(frames)
					got.swing = one.tag != "putt" && len(all)%3 == 1
				}
				all = append(all, got)
			}
		}
	}
	return
}

// feed is a client being shown the trials.
type feed struct {
	conn  net.Conn
	mu    sync.Mutex
	all   []trial
	tap   string
	at    int // the trial on the screen
	num   byte
	seg   int // ...its shot's segment that was sent; -1: none
	last  []byte
	state []byte
	queue [][]byte
	sent  uint8
	taken uint8
}

func (fd *feed) keep(name string, data []byte) {
	if err := os.WriteFile(filepath.Join(fd.tap, name), data, 0o644); err != nil {
		log.Fatal(err)
	}
}

func (fd *feed) say(typ byte, body []byte) { fd.queue = append(fd.queue, proto.Frame(typ, body)) }

func (fd *feed) flush() {
	for len(fd.queue) > 0 && int(uint8(fd.sent-fd.taken))+len(fd.queue[0]) <= proto.Window {
		if _, err := fd.conn.Write(fd.queue[0]); err != nil {
			return
		}
		fd.sent += uint8(len(fd.queue[0]))
		fd.queue = fd.queue[1:]
	}
}

func (fd *feed) commit(seq byte) {
	for _, body := range proto.Patches(fd.last, fd.state) {
		fd.say(proto.CSPatch, body)
	}
	fd.last = append([]byte(nil), fd.state...)
	fd.say(proto.CSCommit, []byte{seq})
}

// show queues trial `at`: its STATE, then its scene.
func (fd *feed) show(seq byte) {
	one, num := fd.all[fd.at], fd.at
	fd.num++
	if fd.num == 0 {
		fd.num = 1
	}
	fd.seg = -1
	st := fd.state
	subject := byte(num % 5 % 4) // ours twice in five
	st[proto.OPhase], st[proto.OSeat], st[proto.OHole] = proto.PhPlay, 0, byte(num%18+1)
	st[proto.OPar], st[proto.OSubject], st[proto.OSub], st[proto.OSV] = byte(3+num%3), subject, proto.SsAim, fd.num
	put16(st, proto.OYards, 80+num*5)
	st[proto.OLie], st[proto.OUnit], st[proto.OClub], st[proto.OStroke] = byte(num%4), 0, byte(num%13), byte(1+num%9)
	put16(st, proto.ODist, []int{7, 45, 142, 412, 600, 99, 100, 255, 256}[num%9])
	st[proto.OWindDir], st[proto.OWindMph] = byte(num*3%16), byte(num%21)
	put16(st, proto.OAimX, one.aim)
	st[proto.OPuttFt], st[proto.OFallDir], st[proto.OFallPct] = byte(10+num), byte(num*5%16), byte(num*7%40)
	st[proto.OClock] = 0xFF
	if num%4 == 3 {
		st[proto.OClock] = byte(num)
	}
	switch one.kind {
	case proto.SkPutt:
		st[proto.OUnit], st[proto.OClub], st[proto.OLie] = 1, byte(sim.Putter), proto.LieGreen
		put16(st, proto.ODist, 1+num%120)
	case proto.SkMap:
		if num%12 == 5 {
			st[proto.OSubject] = proto.NoSeat
		}
	}
	if num%3 == 2 { // what the last shot did
		st[proto.OMsg], st[proto.OMsgSeat] = byte(1+num/3%(proto.NMessages-1)), byte(num/3%8)
		put16(st, proto.OMsgVal, num%4*77)
		st[proto.OMsgN]++
	}
	for seat, name := range []string{"THOM", "ANNABELL", "A", "bob 2", "X-Y", "", "ZED", "Q.Q"} {
		rec := st[proto.OSeats+seat*proto.SeatRec:]
		copy(rec, append([]byte(name), make([]byte, proto.NameLen)...)[:proto.NameLen])
		rec[proto.SFlags] = proto.SfUsed | proto.SfHuman
		if num%24 == 11 {
			rec[proto.SFlags] = 0
		}
		put16(rec, proto.SMapX, (num*7+seat*20)%160)
		rec[proto.SMapY] = byte((num*11 + seat*9) % 144)
	}
	fd.commit(seq)
	for _, body := range project.SceneFrames(fd.num, one.scene) {
		fd.say(proto.CSScene, body)
	}
	fd.keep(fmt.Sprintf("scene-%d.bin", fd.num), one.scene)
	fd.keep(fmt.Sprintf("state-%05d.bin", fd.num), st)
	log.Printf("trial %d %s: scene %d", num, one.name, fd.num)
}

// next goes on: the trial's shot, else the next trial.
func (fd *feed) next(seq byte) {
	one := fd.all[fd.at]
	if len(one.segs) > 0 && fd.seg < 0 {
		fd.state[proto.OSub] = proto.SsFly
		fd.commit(seq)
		fd.keep(fmt.Sprintf("state-%05d.bin", 1000+int(fd.num)), fd.state)
		fd.script(0)
		return
	}
	if fd.at+1 < len(fd.all) {
		fd.at++
		fd.show(seq)
		return
	}
	fd.commit(seq)
}

func (fd *feed) script(seg int) {
	fd.seg = seg
	segs := fd.all[fd.at].segs
	for _, body := range project.ScriptFrames(fd.num, byte(seg), seg == len(segs)-1, segs[seg]) {
		fd.say(proto.CSScript, body)
	}
	fd.keep(fmt.Sprintf("script-%d-%d.bin", fd.num, seg), segs[seg])
}

func (fd *feed) take(typ byte, body []byte) {
	log.Printf("from the client: %c % x", typ, body)
	switch typ {
	case proto.SCHello:
		cat := game.Catalog()
		for off := 0; off < len(cat); off += proto.MaxPayload - 2 {
			fd.say(proto.CSCatalog, append([]byte{byte(off), byte(off >> 8)}, cat[off:min(off+proto.MaxPayload-2, len(cat))]...))
		}
		fd.at, fd.last = 0, nil
		fd.show(0)
	case proto.SCAct:
		switch body[1] {
		case proto.ActView, proto.ActSwing:
			fd.next(body[0])
		default:
			fd.commit(body[0])
		}
	case proto.SCDone:
		fd.taken = body[2]
		if segs := fd.all[fd.at].segs; int(body[1]) == fd.seg && fd.seg+1 < len(segs) {
			fd.script(fd.seg + 1)
		}
	case proto.SCResync:
		log.Printf("RESYNC")
		fd.taken = body[0]
	case proto.SCCredit:
		fd.taken = body[0]
	case proto.SCPing:
		fd.commit(0)
	}
}

func (fd *feed) run() {
	defer fd.conn.Close()
	rd := bufio.NewReader(fd.conn)
	for {
		raw, err := rd.ReadBytes(0)
		if err != nil {
			return
		}
		plain, ok := proto.COBSDecode(raw[:len(raw)-1])
		typ, body, good := proto.Unframe(plain)
		if !ok || !good {
			log.Printf("a bad frame: % x", raw)
			continue
		}
		fd.take(typ, body)
		fd.flush()
	}
}

func scenario(all []trial, shots bool, out io.Writer) {
	fmt.Fprintln(out, "# GENERATED by server/cmd/o2live")
	fmt.Fprintln(out, "wait 200") // (it has sat down)
	for num, one := range all {
		scene := num%255 + 1
		fmt.Fprintf(out, "until PLACED %d 1200\nuntil SHOWT 0 120\nuntil HUDD 0 120\nwait 2\nshot %s\n", scene, one.name)
		if !shots {
			fmt.Fprintln(out, "key M 3")
			continue
		}
		if one.swing && num%5%4 == 0 { // by hand: the aim along, the gauge
			fmt.Fprintf(out, "logstick %s-aim 40 1 right\npress fire\nlog %s-up 45 1\npress fire\nlog %s-down 30 1\npress fire\n", one.name, one.name, one.name)
		} else {
			fmt.Fprintln(out, "key M 3")
		}
		fmt.Fprintf(out, "log %s-shot %d 1\nshot %s-end\nkey M 3\n", one.name, one.long+12*len(one.segs)+80, one.name)
	}
}

// ram is a shot's memory.
type ram struct {
	name  string
	frame int
	ext   []byte // external RAM
	fixed []byte // the cartridge's $400-$7FF
	scene []byte // the scene it shows, if not the newest of its number
}

var syms map[string]int

func (mem *ram) at(name string) int {
	addr, ok := syms[name]
	if !ok {
		log.Fatalf("the listing has no %s", name)
	}
	if addr >= 0x400 {
		return int(mem.fixed[addr-0x400])
	}
	return int(mem.ext[addr])
}
func (mem *ram) block(name string, size int) []byte {
	addr := syms[name] - 0x400
	return mem.fixed[addr : addr+size]
}

// place is what the script makes of the ball and the golfer on one frame.
type place struct {
	flown         bool
	col, row, low int
	size, pose    int
}

func (at place) onto(loc look.O2Local) look.O2Local {
	loc.Flown, loc.X, loc.Y, loc.ShadowY, loc.Size, loc.Pose = at.flown, at.col, at.row, at.low, at.size, at.pose
	return loc
}

// flight is a shot frame by frame, as a client has to show it: its golfer's
// swing first, then view.Play's frames. rests are the places it may stay at:
// before it, where a segment ends (a size its last ops set shows already), and
// after it.
func flight(tap string, sid int, swing int) (all []place, rests map[int]place, err error) {
	now := place{pose: 0}
	all, rests = append(all, now), map[int]place{0: now}
	var segs [][]byte
	for seg := 0; ; seg++ {
		data, err := os.ReadFile(filepath.Join(tap, fmt.Sprintf("script-%d-%d.bin", sid, seg)))
		if err != nil {
			break
		}
		before := 0
		if len(segs) > 0 {
			old, err := view.Play(segs)
			if err != nil {
				return nil, nil, err
			}
			before = len(old)
		}
		segs = append(segs, data)
		frames, err := view.Play(segs)
		if err != nil {
			return nil, nil, err
		}
		for _, one := range frames[before:] {
			if one.Swing {
				for tick := swing; tick >= 0; tick-- {
					switch tick {
					case swing:
						now.pose = 2
					case swing / 2:
						now.pose = 3
					case 0:
						now.pose = 4
					}
					all = append(all, now)
				}
			}
			now.flown, now.col, now.row, now.low, now.size = true, one.X, one.Y, one.SY, one.Size
			if !one.Shadow {
				now.low = -1
			}
			all = append(all, now)
		}
		held := now
		for at := 0; at < len(data); at += project.OpLen[data[at]] {
			if data[at] == proto.OpSize {
				held.size = int(data[at+1] &^ proto.SizeNoShadow)
				if held.low = -1; data[at+1]&proto.SizeNoShadow == 0 {
					held.low = frames[len(frames)-1].SY
				}
			}
		}
		rests[len(all)-1] = held
	}
	return all, rests, nil
}

// moved says whether the script has put the ball somewhere yet: until it does
// (the golfer swings first) the ball lies where the scene has it.
func (mem *ram) moved() bool {
	if mem.at("SEGNO") > 0 {
		return true
	}
	script := mem.block("SCRIPT", 64)
	for at, end := 0, mem.at("PPC"); at < end && int(script[at]) < len(project.OpLen); at += project.OpLen[script[at]] {
		if script[at] == proto.OpSet {
			return true
		}
	}
	return false
}

// local is the client's own part of its screen, out of its memory.
func (mem *ram) local() look.O2Local {
	bark := mem.at("BARK")
	loc := look.O2Local{Mode: mem.at("PMODE"), Aim: mem.at("AIML") | mem.at("AIMH")<<8, Club: min(mem.at("CLUB"), sim.Putter),
		Rows: bark + bark/2, Mark: bark + bark/2, Late: mem.at("FALLT") - bark, Level: mem.at("LEVEL"), Gauge: mem.at("VFLAGS")&mem.at2("VF_GUT") != 0,
		Message: mem.at("MSGT") > 0, Flown: mem.at("HFLAGS")&(mem.at2("HF_PLAY")|mem.at2("HF_SWUNG")) != 0, Pose: mem.at("POSE"),
		X: mem.at("PXL"), Y: mem.at("PYL"), ShadowY: mem.at("PSL"), Size: mem.at("PSIZE") & 3}
	if mem.at("PSIZE")&proto.SizeNoShadow != 0 {
		loc.ShadowY = -1
	}
	loc.Flown = loc.Flown && mem.moved()
	talk, _, _ := strings.Cut(string(mem.block("TALK", 16)), "\x00")
	loc.Talk = talk
	if seat := int(mem.block("ST", 43)[proto.OSeat]); seat < proto.Seats {
		loc.Used = mem.block("SEATFL", 8)[seat]&proto.SfUsed != 0
		xy := mem.block("MAPXY", 16)
		loc.MapX, loc.MapY = int(xy[2*seat]), int(xy[2*seat+1])
	}
	return loc
}

// at2 is a constant's value.
func (mem *ram) at2(name string) int {
	val, ok := syms[name]
	if !ok {
		log.Fatalf("the listing has no %s", name)
	}
	return val
}

func (mem *ram) screen(tap string, cp project.Caps, at *place, parts ...look.O2Local) (*o2.Screen, error) {
	var sc *view.Scene
	if num := mem.at("PLACED"); num != 0 {
		data := mem.scene
		var err error
		if data == nil {
			if data, err = os.ReadFile(filepath.Join(tap, fmt.Sprintf("scene-%d.bin", num))); err != nil {
				return nil, err
			}
		}
		if sc, err = view.Decode(data, cp); err != nil {
			return nil, err
		}
	}
	var names [proto.Seats]string
	all := mem.block("NAMES", proto.Seats*proto.NameLen)
	for seat := range names {
		text := all[seat*proto.NameLen : (seat+1)*proto.NameLen]
		if end := bytes.IndexByte(text, 0); end >= 0 {
			text = text[:end]
		}
		names[seat] = string(text)
	}
	loc := mem.local()
	if at != nil {
		loc = at.onto(loc)
	}
	if len(parts) == 3 { // the gauge, its mark and the golfer of other frames
		loc.Rows, loc.Mark, loc.Late, loc.Pose = parts[0].Rows, parts[1].Mark, parts[1].Late, parts[2].Pose
	}
	return look.O2Live(sc, mem.block("ST", 43), names, loc), nil
}

// between says whether each of the STATE's kept bytes is one of two STATEs sent
// one after the other: the second is on its way in.
func between(mem *ram, tap string) bool {
	files, _ := filepath.Glob(filepath.Join(tap, "state-*.bin"))
	sort.Strings(files)
	was := make([]byte, proto.StateLen)
	for _, name := range files {
		now, err := os.ReadFile(name)
		if err != nil {
			log.Fatal(err)
		}
		good := true
		for at, val := range mem.block("ST", 43) {
			good = good && (val == now[at] || val == was[at])
		}
		if good {
			return true
		}
		was = now
	}
	return false
}

// sameState says whether the STATE's kept bytes are as one the server sent.
func sameState(mem *ram, tap string) bool {
	files, _ := filepath.Glob(filepath.Join(tap, "state-*.bin"))
	head := mem.block("ST", 43)
	for _, name := range files {
		data, err := os.ReadFile(name)
		if err != nil || !bytes.Equal(data[:43], head) {
			continue
		}
		good := true
		for seat := 0; seat < proto.Seats; seat++ {
			rec := data[proto.OSeats+seat*proto.SeatRec:]
			good = good && bytes.Equal(rec[:8], mem.block("NAMES", 64)[seat*8:seat*8+8]) && rec[proto.SFlags] == mem.block("SEATFL", 8)[seat] &&
				rec[proto.SMapX] == mem.block("MAPXY", 16)[2*seat] && rec[proto.SMapY] == mem.block("MAPXY", 16)[2*seat+1]
		}
		if good {
			return true
		}
	}
	return false
}

// saveModel writes the model's picture as MAME's shots are: beside a wrong one.
func saveModel(name string, scr *o2.Screen) {
	pix := scr.Pixels()
	img := image.NewRGBA(image.Rect(0, 0, 360, 243))
	for row := 0; row < 243; row++ {
		for col := 0; col < 360; col++ {
			ink := uint32(0x400040)
			seenX, seenY := col/2-13+o2.SeenLeft, row-o2.PicLine+o2.SeenTop
			if seenX >= 0 && seenX < o2.SeenW && seenY >= 0 && seenY < o2.SeenH {
				ink = o2.Palette[pix[seenY*o2.SeenW+seenX]]
			}
			img.Set(col, row, color.RGBA{uint8(ink >> 16), uint8(ink >> 8), uint8(ink), 255})
		}
	}
	file, err := os.Create(name)
	if err != nil {
		log.Fatal(err)
	}
	defer file.Close()
	if err := png.Encode(file, img); err != nil {
		log.Fatal(err)
	}
}

func check(tap, simlog, shotdir, shape string, live, verbose bool) {
	cp := project.Presets[shape]
	file, err := os.Open(simlog)
	if err != nil {
		log.Fatal(err)
	}
	scan := bufio.NewScanner(file)
	scan.Buffer(make([]byte, 1<<20), 1<<20)
	var past []*ram
	var shot []place // the shot being played, and how far it is
	var rests map[int]place
	sid, step, flew, stood, skipped, paused := -1, 0, 0, 0, 0, 0
	shots, bad, words, starts, apart, states, odd := 0, 0, 0, 0, 0, 0, map[int]int{}
	texts, titles, dark, going, dirty, said := 0, 0, 0, 0, 0, ""
	title, err := look.O2Title()
	if err != nil {
		log.Fatal(err)
	}
	for scan.Scan() {
		part := strings.Fields(scan.Text())
		if len(part) != 6 || part[0] != "RAM" {
			continue
		}
		mem := &ram{name: part[1]}
		fmt.Sscan(part[2], &mem.frame)
		mem.ext, _ = hex.DecodeString(part[3])
		mem.fixed, _ = hex.DecodeString(part[4])
		if len(past) > 0 && past[0].frame != mem.frame-1 {
			past = nil
		}
		past = append([]*ram{mem}, past...)
		past = past[:min(len(past), 4)]
		have, err := o2.ReadShot(filepath.Join(shotdir, mem.name+".png"))
		if err != nil {
			log.Fatal(err)
		}
		if live && len(past) < 4 {
			continue
		}
		if live && mem.at("TXTM") != 0 {
			txt := o2.Read(have)
			off, lines := txt.Wrong(have)
			if off > 0 && past[1].at("TXTM") == 0 {
				going++ // (the frame it begins on: the hole still shows)
				continue
			}
			if texts++; off > 0 {
				dirty++
				fmt.Printf("%s: a text screen, %d half dots off; lines%s\n", mem.name, off, lines)
			}
			now := ""
			for row := range txt.Rows {
				now += strings.TrimRight(txt.Text(row), " ") + "/"
			}
			if verbose && now != said {
				fmt.Printf("%s: %s\n", mem.name, strings.TrimRight(now, "/"))
			}
			said = now
			continue
		}
		if live { // the title, or nothing between two screens
			if off, _ := title.WrongPic(have); off == 0 {
				titles++
				continue
			}
			if o2.PlainPic(have) {
				dark++
				continue
			}
		}
		shots++
		best, where, lag := 1<<30, "", 0
		var at *place
		try := func(spot *place) {
			for back, old := range past {
				if best == 0 {
					return
				}
				scr, err := old.screen(tap, cp, spot)
				if err != nil {
					log.Fatal(mem.name, ": ", err)
				}
				if off, lines := scr.Wrong(have); off < best {
					best, where, lag, at = off, lines, back, spot
				}
			}
		}
		if !live && mem.at("HFLAGS")&mem.at2("HF_PLAY") != 0 && len(past) > 1 && mem.at("SEGSID") != sid {
			sid, step = mem.at("SEGSID"), 0
			if shot, rests, err = flight(tap, sid, mem.at2("SWING_T")); err != nil {
				log.Fatal(err)
			}
			shot[0].pose = past[len(past)-1].at("POSE")
			rests[0] = shot[0]
		}
		if live {
			num := mem.at("PLACED")
			for _, old := range past { // (0: it goes on the next frame)
				if num == 0 {
					num = old.at("PLACED")
				}
			}
			names, _ := filepath.Glob(filepath.Join(tap, fmt.Sprintf("scene-%d.*bin", num)))
			for _, name := range names { // (a new seat counts its scenes from 1 again)
				data, err := os.ReadFile(name)
				for _, old := range past {
					old.scene = data
				}
				if try(nil); err == nil && best > 0 && mem.at("HFLAGS")&(mem.at2("HF_PLAY")|mem.at2("HF_SWUNG")) != 0 {
					if all, _, err := flight(tap, mem.at("SEGSID"), mem.at2("SWING_T")); err == nil {
						for num := range all {
							try(&all[num])
						}
					}
				}
			}
		} else if len(past) < 2 || mem.at("HFLAGS")&(mem.at2("HF_PLAY")|mem.at2("HF_SWUNG")) == 0 {
			shot = nil
			if len(past) < 2 {
				sid = -1
			}
			try(nil)
		} else { // the script's next frame, or the one it rests at
			was := step
			for _, next := range []int{was + 1, was, was + 2, was + 3} {
				if next < len(shot) && best > 0 {
					had := best
					if try(&shot[next]); best < had {
						step = next
					}
				}
			}
			held, rest := rests[was]
			if rest && best > 0 {
				had := best
				if try(&held); best < had {
					step = was
				}
			}
			switch {
			case step == was && !rest:
				stood++
			case step == was && was > 0 && was < len(shot)-1:
				paused++
			case step > was+1:
				skipped += step - was - 1
				if verbose {
					fmt.Printf("%s: shot %d goes from frame %d to %d\n", mem.name, sid, was, step)
				}
			}
			if step != was {
				flew++
			}
		}
		odd[lag]++
		if !sameState(mem, tap) && !(live && between(mem, tap)) {
			states++
			if verbose {
				fmt.Printf("%s: a STATE the server never sent: % X\n", mem.name, mem.block("ST", 43))
			}
		}
		if best > 0 {
			busy := false
			for _, old := range past {
				busy = busy || old.at("HUDD") != 0 || old.at("SHOWT") != 0
			}
			if past[0].local().Gauge { // what moves is poked when it is worked out: a frame apart
				for back := 0; back < 256 && best > 0; back++ {
					var part [4]*ram
					for num := range part {
						part[num] = past[min(back>>(2*num)&3, len(past)-1)]
					}
					scr, err := part[0].screen(tap, cp, nil, part[1].local(), part[2].local(), part[3].local())
					if err != nil {
						log.Fatal(err)
					}
					if off, lines := scr.Wrong(have); off < best {
						best, where = off, lines
					}
				}
				if best == 0 {
					apart++
					continue
				}
			}
			first := 0
			fmt.Sscanf(strings.TrimSpace(where), "%d:", &first)
			switch {
			case !live && len(past) < 3:
				starts++ // (a log's first two: what the memory was before is not known)
			case past[len(past)-1].local().Gauge && !past[0].local().Gauge:
				starts++ // (the gauge goes: its characters, then its mark)
			case busy && (live || first >= o2.PicLine+o2.PicH):
				words++
			default:
				bad++
			}
			if verbose || !busy || first < o2.PicLine+o2.PicH {
				if scr, err := past[lag].screen(tap, cp, at); err == nil {
					saveModel(filepath.Join(shotdir, mem.name+"-model.png"), scr)
				}
				fmt.Printf("%s: %d half dots off; lines%s (busy %v)\n", mem.name, best, where, busy)
			}
		}
	}
	var lags []string
	for lag, count := range odd {
		lags = append(lags, fmt.Sprintf("%d:%d", lag, count))
	}
	sort.Strings(lags)
	fmt.Printf("%d pictures: %d wrong; %d with words half written; %d with the gauge's parts a frame apart; %d first of a log or the gauge's last; %d with a STATE that was never sent; frames behind memory %s\n",
		shots, bad, words, apart, starts, states, strings.Join(lags, " "))
	if live {
		fmt.Printf("live: %d of text screens, %d of the title, %d empty, %d before a text screen; %d wrong\n", texts, titles, dark, going, dirty)
	}
	if flew > 0 {
		fmt.Printf("shots: %d of their frames shown in step, %d held for a frame too long, %d left out; %d frames' wait between segments\n", flew, stood, skipped, paused)
	}
	if bad > 0 || dirty > 0 || shots == 0 && !live {
		os.Exit(1)
	}
}

// read says what the shots of a text screen say.
func read(files []string) {
	for _, file := range files {
		have, err := o2.ReadShot(file)
		if err != nil {
			log.Fatal(err)
		}
		txt := o2.Read(have)
		off, where := txt.Wrong(have)
		fmt.Printf("%s: %d wrong%s\n", filepath.Base(file), off, where)
		if off > 2000 { // (it is not one)
			continue
		}
		for row := range txt.Rows {
			mark := " "
			if row == txt.Pick {
				mark = "o"
			}
			fmt.Printf("  %s|%s|%s|", mark, txt.Text(row), txt.Inks(row))
			if row == txt.Pick && txt.Right {
				fmt.Print("o")
			}
			fmt.Println()
		}
	}
}

func main() {
	listen := flag.String("feed", "", "serve the trials here")
	tap := flag.String("tap", "", "the folder for what is sent")
	scen := flag.String("scenario", "", "write the tools/o2sim scenario here")
	every := flag.Int("every", 1, "each Nth view only")
	made := flag.Int("hard", 0, "so many made-up scenes at the server's limits instead")
	shots := flag.Bool("shots", false, "a shot in each view")
	shape := flag.String("as", "o2", "the client's shape: o2, o2pal")
	doCheck := flag.Bool("check", false, "hold a run's pictures to the model")
	simlog := flag.String("sim", "", "...what tools/o2sim said")
	shotdir := flag.String("shots-in", "", "...its pictures")
	lst := flag.String("lst", "../build/o2-rig/golf_p4.lst", "...the client's page 4's listing")
	live := flag.Bool("live", false, "...which are of a game, by o2sim's record")
	verbose := flag.Bool("v", false, "say more")
	doRead := flag.Bool("read", false, "say what these shots of a text screen read")
	flag.Parse()
	if *doRead {
		if err := o2.Charset(); err != nil {
			log.Fatal(err)
		}
		read(flag.Args())
		return
	}
	if *doCheck {
		if err := o2.Charset(); err != nil {
			log.Fatal(err)
		}
		var err error
		if syms, err = o2.Symbols(*lst); err != nil {
			log.Fatal(err)
		}
		check(*tap, *simlog, *shotdir, *shape, *live, *verbose)
		return
	}
	all := trials(*every, *made, *shots, *shape)
	if *scen != "" {
		file, err := os.Create(*scen)
		if err != nil {
			log.Fatal(err)
		}
		scenario(all, *shots, file)
		file.Close()
	}
	if *listen == "" {
		long := 0
		for _, one := range all {
			long += one.long
		}
		fmt.Printf("%d views, %d frames of shots\n", len(all), long)
		return
	}
	if err := os.MkdirAll(*tap, 0o755); err != nil {
		log.Fatal(err)
	}
	door, err := net.Listen("tcp", *listen)
	if err != nil {
		log.Fatal(err)
	}
	for {
		conn, err := door.Accept()
		if err != nil {
			log.Fatal(err)
		}
		log.Printf("%s: a client", time.Now().Format("15:04:05.000"))
		fd := &feed{conn: conn, all: all, tap: *tap, state: make([]byte, proto.StateLen)}
		go fd.run()
	}
}
