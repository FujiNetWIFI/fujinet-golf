package server

import (
	"io"
	"math/rand/v2"
	"net"
	"sync/atomic"
	"testing"
	"time"

	"fujigolf/internal/arcadia"
	"fujigolf/internal/chf"
	"fujigolf/internal/client"
	"fujigolf/internal/game"
	"fujigolf/internal/intv"
	"fujigolf/internal/library"
	"fujigolf/internal/look"
	"fujigolf/internal/project"
	"fujigolf/internal/proto"
	"fujigolf/internal/vcs"
)

// rig is a server on a loopback port whose clock the test drives: a game
// second passes every few real milliseconds.
type rig struct {
	t    *testing.T
	s    *Server
	addr string
	now  atomic.Int64 // nanoseconds
	stop chan struct{}
}

func newRig(t *testing.T, set map[int]int) *rig {
	t.Helper()
	PushEvery = time.Millisecond
	game.BotThink, game.BotPace = 4, 8
	DevSettings = set
	lib, err := library.Open("")
	if err != nil {
		t.Fatal(err)
	}
	r := &rig{t: t, stop: make(chan struct{})}
	r.now.Store(time.Now().UnixNano())
	r.s = New(1, lib)
	r.s.Now = func() time.Time { return time.Unix(0, r.now.Load()) }
	for _, room := range r.s.rooms {
		room.t0 = r.s.Now()
	}
	ln, err := net.Listen("tcp", "127.0.0.1:0")
	if err != nil {
		t.Fatal(err)
	}
	r.addr = ln.Addr().String()
	go r.s.Serve(ln)
	go func() {
		tk := time.NewTicker(time.Millisecond)
		defer tk.Stop()
		for {
			select {
			case <-r.stop:
				ln.Close()
				return
			case <-tk.C:
				r.now.Add(int64(200 * time.Millisecond))
				r.s.Update()
			}
		}
	}()
	t.Cleanup(func() { close(r.stop) })
	return r
}

func (r *rig) dial(room, name string, cp project.Caps, watch bool) *client.Client {
	r.t.Helper()
	c, err := client.Dial(r.addr)
	if err != nil {
		r.t.Fatal(err)
	}
	r.t.Cleanup(func() { c.Close() })
	if err := c.Hello(room, name, cp, watch); err != nil {
		r.t.Fatal(err)
	}
	if err := c.Until(5*time.Second, func() bool { return c.Commits > 0 && len(c.Catalog) == c.Get16(proto.OCatLen) }); err != nil {
		r.t.Fatalf("%s: no state: %v", name, err)
	}
	return c
}

// TestRoundOverTheWire: two people on different machines and a bot play
// three holes in turn; a third person only watches. Every scene a client
// is sent is the picture the server fitted for it, every script plays, and
// the cards fill.
func TestRoundOverTheWire(t *testing.T) {
	r := newRig(t, map[int]int{proto.SetHoles: proto.HolesThree, proto.SetBots: 1, proto.SetClock: 0})
	a := r.dial("dev1", "ann", project.Presets["atari"], false)
	b := r.dial("dev1", "bob", project.Presets["intv"], false)
	w := r.dial("dev1", "", project.Presets["mono"], true)
	if a.Seat() != 0 || b.Seat() != 1 || w.Seat() != proto.NoSeat {
		t.Fatalf("seats %d %d %d", a.Seat(), b.Seat(), w.Seat())
	}
	if sum1, sum2 := proto.Fletcher16(a.Catalog); a.State[proto.OCatSum] != sum1 || a.State[proto.OCatSum+1] != sum2 {
		t.Fatal("the catalog's sum is wrong")
	}
	// the list of courses, and the host picks the second
	if err := a.ListCourses(0); err != nil {
		t.Fatal(err)
	}
	if err := a.Until(5*time.Second, func() bool { return len(a.Courses) == 2 }); err != nil || a.NCourses != 2 {
		t.Fatalf("%d courses listed of %d: %v", len(a.Courses), a.NCourses, err)
	}
	if string(a.Courses[1][2:17]) != "CARTRIDGE CREEK" {
		t.Fatalf("course 2 is %q", a.Courses[1][2:18])
	}
	a.Act(proto.ActCourse, 2, 0)
	b.Act(proto.ActStart) // not the host: nothing
	seq, _ := a.Act(proto.ActStart)
	if err := a.Until(5*time.Second, func() bool { return a.Acked == seq }); err != nil || a.Phase() != proto.PhPlay {
		t.Fatalf("start: phase %d: %v", a.Phase(), err)
	}
	if a.Get16(proto.OCourse) != 2 || a.State[proto.ORoundOf] != 3 {
		t.Fatalf("course %d, %d holes", a.Get16(proto.OCourse), a.State[proto.ORoundOf])
	}

	room := r.s.Room("dev1")
	all := []*client.Client{a, b, w}
	swings, watched, scenes := 0, 0, 0
	deadline := time.Now().Add(120 * time.Second)
	checked := map[*client.Client]int{}
	for a.Phase() != proto.PhOver {
		if time.Now().After(deadline) {
			t.Fatalf("still playing: phase %d hole %d turn %d sub %d", a.Phase(), a.State[proto.OHole], a.State[proto.OTurn], a.Sub())
		}
		for _, c := range all {
			if _, err := c.Step(2 * time.Millisecond); err != nil && err.Error() != "client: timeout" {
				for i, d := range all {
					t.Logf("client %d: phase %d subject %d sub %d turn %d osv %d sv %d scene %v sid %d ready %d commits %d swings %d", i, d.Phase(), d.Subject(), d.Sub(),
						d.State[proto.OTurn], d.State[proto.OSV], d.SV, d.Scene != nil, d.State[proto.OSID], len(d.Ready), d.Commits, swings)
				}
				room.mu.Lock()
				for i := range room.g.Seats {
					if sh := room.g.Seats[i].Shot; sh != nil {
						t.Logf("seat %d shot %d waits %v end %d now %d", i, sh.SID, sh.Wait, sh.End, room.g.J)
					}
				}
				for cn := range room.conns {
					t.Logf("conn seat %d: sv %d key %q sid %d seg %d sent %v played %d q %d inflight %d", cn.seat, cn.sv, cn.scKey, cn.sid, cn.seg, cn.segSent, cn.played, len(cn.q), cn.sent-cn.taken)
				}
				room.mu.Unlock()
				t.Fatal(err)
			}
			if c.SceneErr != nil {
				t.Fatalf("scene: %v", c.SceneErr)
			}
			// a whole scene is the server's picture for this client
			if c.Scene != nil && c.Scenes != checked[c] {
				checked[c] = c.Scenes
				scenes++
				room.mu.Lock()
				var want *scene
				for _, sc := range room.cache {
					if len(sc.pic.Pix) == len(c.Scene.Pix) && sc.cam.W == c.Caps.W && same(sc.pic.Pix, c.Scene.Pix) {
						want = sc
					}
				}
				room.mu.Unlock()
				if want == nil {
					t.Fatalf("a client holds a scene (sv %d) the server never drew", c.SV)
				}
			}
			switch did, err := c.Auto(); {
			case err != nil:
				t.Fatal(err)
			case did == "swing":
				swings++
			case did == "watch":
				watched++
			}
			if c.Phase() == proto.PhCard && c.Seat() != proto.NoSeat {
				c.Act(proto.ActDone)
			}
		}
	}
	for _, c := range []*client.Client{a, b} {
		if err := c.Until(5*time.Second, func() bool { return c.Phase() == proto.PhOver }); err != nil {
			t.Fatal(err)
		}
		for seat := 0; seat < 3; seat++ {
			for hole := 0; hole < 3; hole++ {
				if n := c.State[proto.OCard+seat*proto.MaxHoles+hole]; n < 1 || n > 12 {
					t.Errorf("card: seat %d hole %d: %d", seat, hole+1, n)
				}
			}
		}
	}
	if swings < 12 || watched < 3*swings/2 || scenes < swings {
		t.Errorf("%d swings, %d shots watched, %d scenes", swings, watched, scenes)
	}
	t.Logf("%d swings, %d shots watched, %d scenes; bytes in: atari %d, intv %d, mono %d", swings, watched, scenes, a.BytesIn, b.BytesIn, w.BytesIn)
}

func same(a, b []uint8) bool {
	for i := range a {
		if a[i] != b[i] {
			return false
		}
	}
	return true
}

// TestTogetherAndMap: everyone plays at once; a client may look at the
// map, and is brought back when it is its shot's flight.
func TestTogetherAndMap(t *testing.T) {
	r := newRig(t, map[int]int{proto.SetHoles: proto.HolesThree, proto.SetBots: 2, proto.SetPlay: proto.PlayTogether})
	a := r.dial("dev2", "ann", project.Presets["atari"], false)
	a.Act(proto.ActStart)
	if err := a.Until(5*time.Second, func() bool { return a.Phase() == proto.PhPlay && a.Scene != nil }); err != nil {
		t.Fatal(err)
	}
	if a.Scene.Kind != proto.SkView || a.Subject() != 0 || a.State[proto.OTurn] != proto.NoSeat {
		t.Fatalf("kind %d subject %d turn %d", a.Scene.Kind, a.Subject(), a.State[proto.OTurn])
	}
	sv := a.SV
	a.Act(proto.ActView, proto.SkMap)
	if err := a.Until(5*time.Second, func() bool { return a.Scene != nil && a.SV != sv }); err != nil || a.Scene.Kind != proto.SkMap {
		t.Fatalf("the map: %v", err)
	}
	// its own ball is on the map, at the tee
	rec := a.State[proto.OSeats:]
	x, y := int(rec[proto.SMapX])|int(rec[proto.SMapX+1])<<8, int(rec[proto.SMapY])
	if x <= 0 || y <= 0 || x >= a.Caps.W || y >= a.Caps.H {
		t.Errorf("ball on the map at %d,%d", x, y)
	}
	a.Act(proto.ActView, proto.SkView)
	turned := false
	deadline := time.Now().Add(120 * time.Second)
	for a.Phase() != proto.PhOver {
		if time.Now().After(deadline) {
			t.Fatalf("still playing: hole %d sub %d", a.State[proto.OHole], a.Sub())
		}
		if _, err := a.Step(2 * time.Millisecond); err != nil && err.Error() != "client: timeout" {
			t.Fatal(err)
		}
		if !turned && a.Scene != nil && a.Scene.Kind == proto.SkView && a.Sub() == proto.SsAim && a.SV == a.State[proto.OSV] {
			// turn the view: a new scene comes, and the swing waits for it
			sv := a.SV
			a.Act(proto.ActTurn, 1)
			if err := a.Until(5*time.Second, func() bool { return a.SV != sv && a.Scene != nil && a.SV == a.State[proto.OSV] }); err != nil {
				t.Fatalf("turning the view: %v", err)
			}
			a.Act(proto.ActTurn, 0)
			if err := a.Until(5*time.Second, func() bool { return a.Scene != nil && a.SV == a.State[proto.OSV] && a.SV != sv+1 }); err != nil {
				t.Fatalf("turning back: %v", err)
			}
			turned = true
		}
		if _, err := a.Auto(); err != nil {
			t.Fatal(err)
		}
		if a.Phase() == proto.PhCard {
			a.Act(proto.ActDone)
		}
	}
	if !turned {
		t.Error("never turned the view")
	}
}

// TestRooms: the list of rooms, a room that is not there, a bad hello.
func TestRooms(t *testing.T) {
	r := newRig(t, nil)
	c, err := client.Dial(r.addr)
	if err != nil {
		t.Fatal(err)
	}
	defer c.Close()
	c.ListRooms(false)
	if err := c.Until(5*time.Second, func() bool { return len(c.Rooms) == len(roomDefs) }); err != nil {
		t.Fatalf("%d rooms: %v", len(c.Rooms), err)
	}
	if string(c.Rooms[0][:5]) != "room1" || string(c.Rooms[0][8:17]) != "FIRST TEE" || c.Rooms[0][21] != proto.Seats {
		t.Errorf("room record % x", c.Rooms[0])
	}
	c.Hello("nowhere", "x", project.Presets["atari"], false)
	if err := c.Until(5*time.Second, func() bool { return c.Err == proto.ErrNoRoom }); err != nil {
		t.Errorf("no room: err %d", c.Err)
	}
	bad := project.Presets["atari"]
	bad.W = 7
	c.Hello("room1", "x", bad, false)
	if err := c.Until(5*time.Second, func() bool { return c.Err == proto.ErrCaps }); err != nil {
		t.Errorf("bad caps: err %d", c.Err)
	}
}

// TestGarbage: a client that sends nonsense (random frames of every type,
// random bytes, absurd hellos) does not bring the server down: someone else
// can still list the rooms and sit down afterwards.
func TestGarbage(t *testing.T) {
	r := newRig(t, map[int]int{proto.SetHoles: proto.HolesThree, proto.SetBots: 2, proto.SetClock: 0})
	rnd := rand.New(rand.NewPCG(1, 2))
	types := []byte{proto.SCHello, proto.SCRooms, proto.SCAct, proto.SCDone, proto.SCResync, proto.SCCredit,
		proto.SCPing, proto.SCCourses, 'x', 0x7F}
	for round := 0; round < 6; round++ {
		nc, err := net.Dial("tcp", r.addr)
		if err != nil {
			t.Fatal(err)
		}
		go io.Copy(io.Discard, nc)
		// a real hello first, so the nonsense reaches a seated client's code
		hello := make([]byte, proto.HelloLen)
		hello[0] = proto.Version
		copy(hello[proto.HRoom:], "DEV3")
		copy(hello[proto.HName:], "FUZZ")
		names := []string{"atari", "intv", "zx", "mono", "vcs", "vga"}
		project.Presets[names[round%len(names)]].Hello(hello)
		nc.Write(proto.Frame(proto.SCHello, hello))
		nc.Write(proto.Frame(proto.SCAct, []byte{1, proto.ActStart}))
		for i := 0; i < 1500; i++ {
			p := make([]byte, rnd.IntN(40))
			for k := range p {
				p[k] = byte(rnd.IntN(256))
			}
			switch rnd.IntN(12) {
			case 0: // noise, not a frame
				nc.Write(p)
			case 1: // an action with a real code and random arguments
				if len(p) < 2 {
					p = []byte{1, 0}
				}
				p[0] = byte(1 + rnd.IntN(255))
				p[1] = byte(rnd.IntN(12))
				nc.Write(proto.Frame(proto.SCAct, p))
			case 2: // a swing in whatever scene it has
				nc.Write(proto.Frame(proto.SCAct, []byte{byte(1 + rnd.IntN(255)), proto.ActSwing, byte(rnd.IntN(13)),
					byte(rnd.IntN(256)), byte(rnd.IntN(3)), byte(rnd.IntN(130)), byte(rnd.IntN(256)), byte(rnd.IntN(8))}))
			case 3: // a hello with random caps
				h := append([]byte(nil), hello...)
				for k := proto.HW; k < proto.HelloLen; k++ {
					if rnd.IntN(3) == 0 {
						h[k] = byte(rnd.IntN(256))
					}
				}
				nc.Write(proto.Frame(proto.SCHello, h))
			default:
				nc.Write(proto.Frame(types[rnd.IntN(len(types))], p))
			}
			if i%100 == 0 {
				time.Sleep(time.Millisecond)
			}
		}
		time.Sleep(300 * time.Millisecond) // (let the server chew on it all)
		nc.Close()
	}
	c := r.dial("dev2", "after", project.Presets["atari"], false)
	c.ListRooms(false)
	if err := c.Until(5*time.Second, func() bool { return len(c.Rooms) == len(roomDefs) }); err != nil {
		t.Fatalf("after the nonsense: %d rooms: %v", len(c.Rooms), err)
	}
}

// TestTMSAgainstBots: a TMS9918A machine (the Coleco Adam, the ColecoVision:
// two classes in each 8x1 cell of a 256x136 picture) plays three holes
// against two bots. Every scene it is sent is one the server drew, small
// enough for its link, and obeys its cells.
func TestTMSAgainstBots(t *testing.T) {
	r := newRig(t, map[int]int{proto.SetHoles: proto.HolesThree, proto.SetBots: 2, proto.SetClock: 0})
	cp := project.Presets["tms"]
	for _, plat := range []int{proto.PlatAdam, proto.PlatColeco} {
		cp.Plat = plat
		c := r.dial(map[int]string{proto.PlatAdam: "dev1", proto.PlatColeco: "dev2"}[plat], "tms", cp, false)
		seq, _ := c.Act(proto.ActStart)
		if err := c.Until(5*time.Second, func() bool { return c.Acked == seq }); err != nil || c.Phase() != proto.PhPlay {
			t.Fatalf("start: phase %d: %v", c.Phase(), err)
		}
		swings, scenes, checked, biggest := 0, 0, 0, 0
		deadline := time.Now().Add(120 * time.Second)
		for c.Phase() != proto.PhOver {
			if time.Now().After(deadline) {
				t.Fatalf("still playing: phase %d hole %d", c.Phase(), c.State[proto.OHole])
			}
			if _, err := c.Step(2 * time.Millisecond); err != nil && err.Error() != "client: timeout" {
				t.Fatal(err)
			}
			if c.SceneErr != nil {
				t.Fatalf("scene: %v", c.SceneErr)
			}
			if c.Scene != nil && c.Scenes != checked {
				checked = c.Scenes
				scenes++
				biggest = max(biggest, c.SceneLen)
				for y := 0; y < cp.H; y++ {
					for x := 0; x < cp.W; x += 8 {
						a, n := c.Scene.Pix[y*cp.W+x], 1
						b := a
						for i := 1; i < 8; i++ {
							if p := c.Scene.Pix[y*cp.W+x+i]; p != a && p != b {
								if n == 2 {
									t.Fatalf("scene %d: three classes in the cell at %d,%d", c.SV, x, y)
								}
								b, n = p, 2
							}
						}
					}
				}
			}
			if did, err := c.Auto(); err != nil {
				t.Fatal(err)
			} else if did == "swing" {
				swings++
			}
			if c.Phase() == proto.PhCard {
				c.Act(proto.ActDone)
			}
		}
		for hole := 0; hole < 3; hole++ {
			if n := c.State[proto.OCard+hole]; n < 1 || n > 12 {
				t.Errorf("card: hole %d: %d", hole+1, n)
			}
		}
		if swings < 6 || scenes < swings || biggest > 2000 {
			t.Errorf("%d swings, %d scenes, the biggest %d bytes", swings, scenes, biggest)
		}
		t.Logf("platform %d: %d swings, %d scenes, the biggest %d bytes, %d bytes in", plat, swings, scenes, biggest, c.BytesIn)
		c.Bye()
	}
}

// TestApple2AgainstBots: an Apple II in hi-res (a byte's seven dots are of
// one palette half: its HELLO is two bytes longer and names the halves)
// and in double hi-res each play three holes against two bots. Every scene
// is one the server drew, small enough for the link, and in hi-res no byte
// holds a class of each half.
func TestApple2AgainstBots(t *testing.T) {
	r := newRig(t, map[int]int{proto.SetHoles: proto.HolesThree, proto.SetBots: 2, proto.SetClock: 0})
	for room, name := range map[string]string{"dev1": "a2hgr", "dev2": "a2dhgr"} {
		cp := project.Presets[name]
		c := r.dial(room, name, cp, false)
		seq, _ := c.Act(proto.ActStart)
		if err := c.Until(5*time.Second, func() bool { return c.Acked == seq }); err != nil || c.Phase() != proto.PhPlay {
			t.Fatalf("%s: start: phase %d: %v", name, c.Phase(), err)
		}
		swings, scenes, checked, biggest := 0, 0, 0, 0
		deadline := time.Now().Add(120 * time.Second)
		for c.Phase() != proto.PhOver {
			if time.Now().After(deadline) {
				t.Fatalf("%s: still playing: phase %d hole %d", name, c.Phase(), c.State[proto.OHole])
			}
			if _, err := c.Step(2 * time.Millisecond); err != nil && err.Error() != "client: timeout" {
				t.Fatal(err)
			}
			if c.SceneErr != nil {
				t.Fatalf("%s: scene: %v", name, c.SceneErr)
			}
			if c.Scene != nil && c.Scenes != checked {
				checked = c.Scenes
				scenes++
				biggest = max(biggest, c.SceneLen)
				for i := 0; cp.Family == proto.FamPal && i < cp.W*cp.H; i += 7 {
					seen := 0
					for _, v := range c.Scene.Pix[i : i+7] {
						seen |= 1 << v
					}
					if seen&^cp.Fg != 0 && seen&^cp.Fg2 != 0 {
						t.Fatalf("%s: scene %d: the byte at %d,%d holds classes %b", name, c.SV, i%cp.W, i/cp.W, seen)
					}
				}
			}
			if did, err := c.Auto(); err != nil {
				t.Fatal(err)
			} else if did == "swing" {
				swings++
			}
			if c.Phase() == proto.PhCard {
				c.Act(proto.ActDone)
			}
		}
		if swings < 6 || scenes < swings || biggest > 2400 {
			t.Errorf("%s: %d swings, %d scenes, the biggest %d bytes", name, swings, scenes, biggest)
		}
		t.Logf("%s: %d swings, %d scenes, the biggest %d bytes, %d bytes in", name, swings, scenes, biggest, c.BytesIn)
		c.Bye()
	}
}

// TestCocoAgainstBots: a CoCo 1/2 (128 pixels of four colours) and a CoCo 3
// (320 of sixteen) each play three holes against two bots. Every scene is
// one the server drew, whole, and small enough for the link.
func TestCocoAgainstBots(t *testing.T) {
	r := newRig(t, map[int]int{proto.SetHoles: proto.HolesThree, proto.SetBots: 2, proto.SetClock: 0})
	for room, name := range map[string]string{"dev1": "coco2", "dev2": "coco3"} {
		cp := project.Presets[name]
		c := r.dial(room, name, cp, false)
		seq, _ := c.Act(proto.ActStart)
		if err := c.Until(5*time.Second, func() bool { return c.Acked == seq }); err != nil || c.Phase() != proto.PhPlay {
			t.Fatalf("%s: start: phase %d: %v", name, c.Phase(), err)
		}
		swings, scenes, checked, biggest := 0, 0, 0, 0
		deadline := time.Now().Add(120 * time.Second)
		for c.Phase() != proto.PhOver {
			if time.Now().After(deadline) {
				t.Fatalf("%s: still playing: phase %d hole %d", name, c.Phase(), c.State[proto.OHole])
			}
			if _, err := c.Step(2 * time.Millisecond); err != nil && err.Error() != "client: timeout" {
				t.Fatal(err)
			}
			if c.SceneErr != nil {
				t.Fatalf("%s: scene: %v", name, c.SceneErr)
			}
			if c.Scene != nil && c.Scenes != checked {
				checked = c.Scenes
				scenes++
				biggest = max(biggest, c.SceneLen)
				if len(c.Scene.Pix) != cp.W*cp.H {
					t.Fatalf("%s: scene %d has %d pixels", name, c.SV, len(c.Scene.Pix))
				}
			}
			if did, err := c.Auto(); err != nil {
				t.Fatal(err)
			} else if did == "swing" {
				swings++
			}
			if c.Phase() == proto.PhCard {
				c.Act(proto.ActDone)
			}
		}
		if swings < 6 || scenes < swings || biggest > 3200 {
			t.Errorf("%s: %d swings, %d scenes, the biggest %d bytes", name, swings, scenes, biggest)
		}
		t.Logf("%s: %d swings, %d scenes, the biggest %d bytes, %d bytes in", name, swings, scenes, biggest, c.BytesIn)
		c.Bye()
	}
}

// TestMsdosAgainstBots: the IBM PC's three programs (CGA, the PCjr's and
// the Tandy's sixteen colours, VGA: one picture shape, 320x168 free) each
// play three holes against two bots. Every scene is one the server drew
// and small enough for the client to keep (src/msdos/view.c keeps a
// scene's bytes, to draw it again when a screen of words gives way); every
// one becomes each program's screen bytes; and the three are sent the same
// bytes, their shape being one.
func TestMsdosAgainstBots(t *testing.T) {
	r := newRig(t, map[int]int{proto.SetHoles: proto.HolesThree, proto.SetBots: 2, proto.SetClock: 0})
	if a, b, c := project.Presets["cga"], project.Presets["pcjr"], project.Presets["vga"]; a.Key() != b.Key() || b.Key() != c.Key() {
		t.Fatalf("the three shapes differ: %s, %s, %s", a.Key(), b.Key(), c.Key())
	}
	for room, name := range map[string]string{"dev1": "cga", "dev2": "pcjr", "dev3": "vga"} {
		cp := project.Presets[name]
		m := look.PCMode(name, "")
		c := r.dial(room, name, cp, false)
		seq, _ := c.Act(proto.ActStart)
		if err := c.Until(5*time.Second, func() bool { return c.Acked == seq }); err != nil || c.Phase() != proto.PhPlay {
			t.Fatalf("%s: start: phase %d: %v", name, c.Phase(), err)
		}
		swings, scenes, checked, biggest := 0, 0, 0, 0
		deadline := time.Now().Add(120 * time.Second)
		for c.Phase() != proto.PhOver {
			if time.Now().After(deadline) {
				t.Fatalf("%s: still playing: phase %d hole %d", name, c.Phase(), c.State[proto.OHole])
			}
			if _, err := c.Step(2 * time.Millisecond); err != nil && err.Error() != "client: timeout" {
				t.Fatal(err)
			}
			if c.SceneErr != nil {
				t.Fatalf("%s: scene: %v", name, c.SceneErr)
			}
			if c.Scene != nil && c.Scenes != checked {
				checked = c.Scenes
				scenes++
				biggest = max(biggest, c.SceneLen)
				if n := len(look.PCBytes(m, c.Scene.Pix, c.Scene.Horizon, c.Scene.Kind)); n != cp.H*m.Ver.RowBytes() {
					t.Fatalf("%s: scene %d is %d screen bytes", name, c.SV, n)
				}
			}
			if did, err := c.Auto(); err != nil {
				t.Fatal(err)
			} else if did == "swing" {
				swings++
			}
			if c.Phase() == proto.PhCard {
				c.Act(proto.ActDone)
			}
		}
		for hole := 0; hole < 3; hole++ {
			if n := c.State[proto.OCard+hole]; n < 1 || n > 12 {
				t.Errorf("%s: card: hole %d: %d", name, hole+1, n)
			}
		}
		// (4096: the client's kept scene)
		if swings < 6 || scenes < swings || biggest > 4096 {
			t.Errorf("%s: %d swings, %d scenes, the biggest %d bytes", name, swings, scenes, biggest)
		}
		t.Logf("%s: %d swings, %d scenes, the biggest %d bytes, %d bytes in", name, swings, scenes, biggest, c.BytesIn)
		c.Bye()
	}
}

// TestIntvAgainstBots: an Intellivision (twenty cards by ten, each one
// class or one of forty two-class patterns whose set bits are a primary
// colour's class) plays three holes against two bots. Every scene it is
// sent is one the server drew, small enough for its link, within its GRAM,
// and goes onto its screen as the display words its client would write.
func TestIntvAgainstBots(t *testing.T) {
	rigged := newRig(t, map[int]int{proto.SetHoles: proto.HolesThree, proto.SetBots: 2, proto.SetClock: 0})
	caps := project.Presets["intv"]
	player := rigged.dial("dev1", "intv", caps, false)
	seq, _ := player.Act(proto.ActStart)
	if err := player.Until(5*time.Second, func() bool { return player.Acked == seq }); err != nil || player.Phase() != proto.PhPlay {
		t.Fatalf("start: phase %d: %v", player.Phase(), err)
	}
	swings, scenes, checked, biggest, most := 0, 0, 0, 0, 0
	deadline := time.Now().Add(120 * time.Second)
	for player.Phase() != proto.PhOver {
		if time.Now().After(deadline) {
			t.Fatalf("still playing: phase %d hole %d", player.Phase(), player.State[proto.OHole])
		}
		if _, err := player.Step(2 * time.Millisecond); err != nil && err.Error() != "client: timeout" {
			t.Fatal(err)
		}
		if player.SceneErr != nil {
			t.Fatalf("scene: %v", player.SceneErr)
		}
		if player.Scene != nil && player.Scenes != checked {
			checked = player.Scenes
			scenes++
			biggest = max(biggest, player.SceneLen)
			most = max(most, player.Scene.Cards)
			if player.Scene.Cards > intv.PoolCards {
				t.Fatalf("scene %d: %d patterns", player.SV, player.Scene.Cards)
			}
			for _, cell := range player.Scene.Cells {
				if cell.Card != 0 && caps.Fg&(1<<cell.Fg) == 0 {
					t.Fatalf("scene %d: a pattern's set bits are class %d", player.SV, cell.Fg)
				}
			}
			scr, err := look.IntvScreen(player.Scene)
			if err != nil {
				t.Fatalf("scene %d: %v", player.SV, err)
			}
			scr.Mobs = [8]intv.Mob{} // (the cards alone: no pin, no ball)
			pix := scr.Pixels(nil)
			for spot, class := range player.Scene.Pix {
				if got := pix[(spot/caps.W+intv.PicRow*8)*2*caps.W+spot%caps.W]; got != intv.Class[class] {
					t.Fatalf("scene %d: pixel %d,%d is colour %d", player.SV, spot%caps.W, spot/caps.W, got)
				}
			}
		}
		if did, err := player.Auto(); err != nil {
			t.Fatal(err)
		} else if did == "swing" {
			swings++
		}
		if player.Phase() == proto.PhCard {
			player.Act(proto.ActDone)
		}
	}
	for hole := 0; hole < 3; hole++ {
		if strokes := player.State[proto.OCard+hole]; strokes < 1 || strokes > 12 {
			t.Errorf("card: hole %d: %d", hole+1, strokes)
		}
	}
	if swings < 6 || scenes < swings || biggest > 1000 {
		t.Errorf("%d swings, %d scenes, the biggest %d bytes", swings, scenes, biggest)
	}
	t.Logf("%d swings, %d scenes, the biggest %d bytes, at most %d patterns, %d bytes in", swings, scenes, biggest, most, player.BytesIn)
	player.Bye()
}

// TestArcadiaAgainstBots: an Emerson Arcadia 2001 (a picture of 48 by 48
// blocks, any class on any block, no ornament) plays three holes against
// two bots. Every scene it is sent is one the server drew, small enough for
// its link, and becomes cells that leave the screen's mode alone.
func TestArcadiaAgainstBots(t *testing.T) {
	rigged := newRig(t, map[int]int{proto.SetHoles: proto.HolesThree, proto.SetBots: 2, proto.SetClock: 0})
	caps := project.Presets["arcadia"]
	player := rigged.dial("dev1", "arcadia", caps, false)
	seq, _ := player.Act(proto.ActStart)
	if err := player.Until(5*time.Second, func() bool { return player.Acked == seq }); err != nil || player.Phase() != proto.PhPlay {
		t.Fatalf("start: phase %d: %v", player.Phase(), err)
	}
	swings, scenes, checked, biggest := 0, 0, 0, 0
	deadline := time.Now().Add(120 * time.Second)
	for player.Phase() != proto.PhOver {
		if time.Now().After(deadline) {
			t.Fatalf("still playing: phase %d hole %d", player.Phase(), player.State[proto.OHole])
		}
		if _, err := player.Step(2 * time.Millisecond); err != nil && err.Error() != "client: timeout" {
			t.Fatal(err)
		}
		if player.SceneErr != nil {
			t.Fatalf("scene: %v", player.SceneErr)
		}
		if player.Scene != nil && player.Scenes != checked {
			checked = player.Scenes
			scenes++
			biggest = max(biggest, player.SceneLen)
			scene := player.Scene
			scr := arcadia.NewScreen()
			scr.Picture(scene.Pix, scene.Kind)
			for spot, code := range scr.Cells {
				if code&arcadia.Blocks == 0 && code&arcadia.InYellow != 0 {
					t.Fatalf("scene %d: cell %d is %02X", player.SV, spot, code)
				}
			}
			if scene.Kind == proto.SkView && scene.Horizon > 0 && scene.Horizon%arcadia.CellH != 0 {
				t.Fatalf("scene %d: the horizon is row %d", player.SV, scene.Horizon)
			}
		}
		if did, err := player.Auto(); err != nil {
			t.Fatal(err)
		} else if did == "swing" {
			swings++
		}
		if player.Phase() == proto.PhCard {
			player.Act(proto.ActDone)
		}
	}
	for hole := 0; hole < 3; hole++ {
		if strokes := player.State[proto.OCard+hole]; strokes < 1 || strokes > 12 {
			t.Errorf("card: hole %d: %d", hole+1, strokes)
		}
	}
	if swings < 6 || scenes < swings || biggest > 400 {
		t.Errorf("%d swings, %d scenes, the biggest %d bytes", swings, scenes, biggest)
	}
	t.Logf("%d swings, %d scenes, the biggest %d bytes, %d bytes in", swings, scenes, biggest, player.BytesIn)
	player.Bye()
}

// TestChfAgainstBots: a Fairchild Channel F (a picture of 102 by 46, any
// class on any pixel) plays three holes against two bots. Every scene it is
// sent is one the server drew, small enough for its link, with the sky over
// the horizon and the ground from it down, and its video memory is that
// picture in its fills.
func TestChfAgainstBots(t *testing.T) {
	rigged := newRig(t, map[int]int{proto.SetHoles: proto.HolesThree, proto.SetBots: 2, proto.SetClock: 0})
	caps := project.Presets["chf"]
	player := rigged.dial("dev1", "chf", caps, false)
	seq, _ := player.Act(proto.ActStart)
	if err := player.Until(5*time.Second, func() bool { return player.Acked == seq }); err != nil || player.Phase() != proto.PhPlay {
		t.Fatalf("start: phase %d: %v", player.Phase(), err)
	}
	swings, scenes, checked, biggest := 0, 0, 0, 0
	deadline := time.Now().Add(120 * time.Second)
	for player.Phase() != proto.PhOver {
		if time.Now().After(deadline) {
			t.Fatalf("still playing: phase %d hole %d", player.Phase(), player.State[proto.OHole])
		}
		if _, err := player.Step(2 * time.Millisecond); err != nil && err.Error() != "client: timeout" {
			t.Fatal(err)
		}
		if player.SceneErr != nil {
			t.Fatalf("scene: %v", player.SceneErr)
		}
		if player.Scene != nil && player.Scenes != checked {
			checked = player.Scenes
			scenes++
			biggest = max(biggest, player.SceneLen)
			scene := player.Scene
			scr := chf.NewScreen()
			scr.Picture(scene.Pix, scene.Kind, scene.Horizon)
			fills := chf.Fills(scene.Kind)
			for spot, class := range scene.Pix {
				col, row := spot%caps.W, spot/caps.W
				if class == proto.CSky && scene.Kind != proto.SkMap && row >= scene.Horizon {
					t.Fatalf("scene %d: sky at %d,%d, the horizon %d", player.SV, col, row, scene.Horizon)
				}
				if got := scr.Vram[(chf.PicTop+row)*chf.Wide+chf.PicLeft+col]; got != fills[class].At(col, row) {
					t.Fatalf("scene %d: pixel %d,%d is %d", player.SV, col, row, got)
				}
			}
		}
		if did, err := player.Auto(); err != nil {
			t.Fatal(err)
		} else if did == "swing" {
			swings++
		}
		if player.Phase() == proto.PhCard {
			player.Act(proto.ActDone)
		}
	}
	for hole := 0; hole < 3; hole++ {
		if strokes := player.State[proto.OCard+hole]; strokes < 1 || strokes > 12 {
			t.Errorf("card: hole %d: %d", hole+1, strokes)
		}
	}
	if swings < 6 || scenes < swings || biggest > 700 {
		t.Errorf("%d swings, %d scenes, the biggest %d bytes", swings, scenes, biggest)
	}
	t.Logf("%d swings, %d scenes, the biggest %d bytes, %d bytes in", swings, scenes, biggest, player.BytesIn)
	player.Bye()
}

// TestVcsAgainstBots: an Atari 2600 (a picture of forty by eighty, two
// classes a row which may change on any row, no ornament) plays three
// holes against two bots. Every scene it is sent is one the server drew,
// small enough for its link, and becomes rows of its playfield that paint
// that picture. Its script segments fit the buffer it has, and a ball at
// rest is where its kernel draws one.
func TestVcsAgainstBots(t *testing.T) {
	rigged := newRig(t, map[int]int{proto.SetHoles: proto.HolesThree, proto.SetBots: 2, proto.SetClock: 0})
	caps := project.Presets["vcs"]
	player := rigged.dial("dev1", "vcs", caps, false)
	seq, _ := player.Act(proto.ActStart)
	if err := player.Until(5*time.Second, func() bool { return player.Acked == seq }); err != nil || player.Phase() != proto.PhPlay {
		t.Fatalf("start: phase %d: %v", player.Phase(), err)
	}
	swings, scenes, checked, biggest, maps := 0, 0, 0, 0, 0
	deadline := time.Now().Add(120 * time.Second)
	for player.Phase() != proto.PhOver {
		if time.Now().After(deadline) {
			t.Fatalf("still playing: phase %d hole %d", player.Phase(), player.State[proto.OHole])
		}
		if _, err := player.Step(2 * time.Millisecond); err != nil && err.Error() != "client: timeout" {
			t.Fatal(err)
		}
		if player.SceneErr != nil {
			t.Fatalf("scene: %v", player.SceneErr)
		}
		for _, seg := range player.Ready {
			if len(seg.B) > vcs.ScriptLen {
				t.Fatalf("a script segment of %d bytes", len(seg.B))
			}
		}
		if player.Scene != nil && player.Scenes != checked {
			checked = player.Scenes
			scenes++
			biggest = max(biggest, player.SceneLen)
			scene := player.Scene
			if scene.Kind == proto.SkMap {
				maps++
			}
			if len(scene.Bands) > vcs.PicH || 3*len(scene.Bands) > 255 {
				t.Fatalf("scene %d: %d bands", player.SV, len(scene.Bands))
			}
			scr, err := look.VcsScreen(scene, vcs.NTSC)
			if err != nil {
				t.Fatalf("scene %d: %v", player.SV, err)
			}
			for spot, class := range scene.Pix {
				row, col := spot/vcs.PicW, spot%vcs.PicW
				got := scr.Rows[row][vcs.RowBack]
				if vcs.Lit(&scr.Rows[row], col) {
					got = scr.Rows[row][vcs.RowInk]
				}
				if got != vcs.Code(vcs.NTSC, vcs.Class[class]) {
					t.Fatalf("scene %d: pixel %d,%d is colour %02X", player.SV, col, row, got)
				}
			}
			if scene.BallX >= 0 && scene.Kind != proto.SkMap && scene.BallY != vcs.RestRow {
				t.Fatalf("scene %d: the ball at rest is on row %d", player.SV, scene.BallY)
			}
			if scene.AimLo < 0 || scene.AimHi > 255 || scene.AimX > scene.AimHi {
				t.Fatalf("scene %d: the aim mark goes from %d to %d", player.SV, scene.AimLo, scene.AimHi)
			}
		}
		if did, err := player.Auto(); err != nil {
			t.Fatal(err)
		} else if did == "swing" {
			swings++
			if swings == 2 { // a look at the map, and back
				player.Act(proto.ActView, proto.SkMap)
			} else if swings == 3 {
				player.Act(proto.ActView, proto.SkView)
			}
		}
		if player.Phase() == proto.PhCard {
			player.Act(proto.ActDone)
		}
	}
	for hole := 0; hole < 3; hole++ {
		if strokes := player.State[proto.OCard+hole]; strokes < 1 || strokes > 12 {
			t.Errorf("card: hole %d: %d", hole+1, strokes)
		}
	}
	if swings < 6 || scenes < swings || biggest > 700 {
		t.Errorf("%d swings, %d scenes, the biggest %d bytes", swings, scenes, biggest)
	}
	t.Logf("%d swings, %d scenes (%d maps), the biggest %d bytes, %d bytes in", swings, scenes, maps, biggest, player.BytesIn)
	player.Bye()
}

// TestStateAlone: a client that keeps no whole STATE asks for it again as
// it puts a screen up (a RESYNC flagged RESYNC_STATE). The STATE comes
// again whole; its scene and its script are not sent again, nothing it is
// owed is dropped, and the server does not count a lost frame.
func TestStateAlone(t *testing.T) {
	rigged := newRig(t, map[int]int{proto.SetHoles: proto.HolesThree, proto.SetBots: 1, proto.SetClock: 0})
	caps := project.Presets["vcs"]
	player := rigged.dial("dev1", "vcs", caps, false)
	seq, _ := player.Act(proto.ActStart)
	if err := player.Until(5*time.Second, func() bool {
		return player.Acked == seq && player.Phase() == proto.PhPlay && player.Scene != nil
	}); err != nil {
		t.Fatalf("start: %v", err)
	}
	// quiet: nothing more is on its way
	player.Until(300*time.Millisecond, func() bool { return false })
	held, scenes, version, commits := player.State, player.Scenes, player.SV, player.Commits
	if err := player.ResyncState(); err != nil {
		t.Fatal(err)
	}
	if err := player.Until(5*time.Second, func() bool { return player.Commits > commits }); err != nil {
		t.Fatalf("no state came: %v", err)
	}
	player.Until(300*time.Millisecond, func() bool { return false })
	got := player.State
	// (the shot clock is off and nobody has moved: the STATE is as it was)
	held[proto.OAimX], held[proto.OAimX+1], got[proto.OAimX], got[proto.OAimX+1] = 0, 0, 0, 0
	if got != held {
		for off := range got {
			if got[off] != held[off] {
				t.Errorf("the STATE's byte %d is %d, was %d", off, got[off], held[off])
			}
		}
	}
	if player.Scenes != scenes || player.SV != version {
		t.Errorf("the scene came again: %d scenes, version %d (were %d, %d)", player.Scenes, player.SV, scenes, version)
	}
	rigged.s.mu.Lock()
	lost := 0
	for _, room := range rigged.s.rooms {
		room.mu.Lock()
		for member := range room.conns {
			member.mu.Lock()
			lost += member.resyncs
			member.mu.Unlock()
		}
		room.mu.Unlock()
	}
	rigged.s.mu.Unlock()
	if lost != 0 {
		t.Errorf("the server counted %d lost frames", lost)
	}
	player.Bye()
}
