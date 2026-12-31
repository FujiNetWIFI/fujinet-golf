package server

import (
	"bufio"
	"bytes"
	"fmt"
	"log"
	"net"
	"os"
	"strings"
	"sync"
	"time"

	"fujigolf/internal/game"
	"fujigolf/internal/project"
	"fujigolf/internal/proto"
)

// Stream timing (package vars so tests can change them).
var (
	PushEvery  = 50 * time.Millisecond  // how often to look for changes
	Idle       = 35 * time.Second       // no frame from the client: drop it
	QuietAfter = 500 * time.Millisecond // a quiet credit counts once nothing has gone out this long
)

var debug = os.Getenv("GOLF_STREAM_DEBUG") != ""

// CoursePage is how many courses one SC_COURSES asks for.
const CoursePage = 8

// MaxConns is how many clients are served at once; more are hung up on.
var MaxConns int64 = 256

// Serve accepts stream clients on ln until it fails.
func (s *Server) Serve(ln net.Listener) error {
	for {
		nc, err := ln.Accept()
		if err != nil {
			return err
		}
		if s.conns.Add(1) > MaxConns {
			s.conns.Add(-1)
			nc.Close()
			continue
		}
		go func() {
			defer s.conns.Add(-1)
			s.handle(nc)
		}()
	}
}

// Listen serves on addr (":9914") in the background.
func (s *Server) Listen(addr string) (net.Addr, error) {
	ln, err := net.Listen("tcp", addr)
	if err != nil {
		return nil, err
	}
	log.Printf("stream on %s", ln.Addr())
	go func() { log.Println("stream:", s.Serve(ln)) }()
	return ln.Addr(), nil
}

// scene is one view fitted to one client shape: every client of that
// shape looking at the same thing is sent the same bytes.
type scene struct {
	cam   *project.Camera
	pic   *project.Picture
	bytes []byte
}

// queued is a frame waiting to go out; kind lets stale ones be dropped.
type queued struct {
	kind byte // 'v' a scene's, 'x' a script's, 0 anything else
	b    []byte
}

// conn is one client. Lock order: the room's mutex, then the conn's.
type conn struct {
	s  *Server
	nc net.Conn

	mu      sync.Mutex
	room    *Room
	name    string
	watch   bool                 // it said it only watches
	full    bool                 // it would have played, but there was no seat
	id      int                  // who it is to the game when it has no seat
	text    [proto.NTexts]string // its rows of words, as sent
	caps    project.Caps
	seat    int
	last    []byte // the STATE the client has once q is out
	q       []queued
	sent    uint8 // encoded bytes sent, mod 256
	taken   uint8 // bytes the client took from its ring, mod 256
	lastSeq byte
	acked   bool
	ack     bool
	ackSeq  byte
	catSent int // CATALOG bytes queued

	sv      byte   // the scene the client was last sent (0: none)
	sc      *scene // ...and what it is
	scKey   string
	wantMap bool // the client asked to look at the map

	sid     byte // the shot whose script it is being sent
	segs    [][]byte
	seg     int
	segSent bool
	played  byte // the last shot it watched to the end

	total   int
	t0      time.Time
	wrote   time.Time // when bytes last went out
	resyncs int
	kick    chan struct{}
	done    chan struct{}
}

func (s *Server) handle(nc net.Conn) {
	if tc, ok := nc.(*net.TCPConn); ok {
		tc.SetNoDelay(true)
	}
	c := &conn{s: s, nc: nc, seat: -1, kick: make(chan struct{}, 1), done: make(chan struct{}), t0: time.Now()}
	defer nc.Close()
	go c.writer()
	c.reader()
	close(c.done)
	c.mu.Lock()
	r, total := c.room, c.total
	c.mu.Unlock()
	if r != nil {
		r.part(c)
	}
	if secs := time.Since(c.t0).Seconds(); secs > 0 {
		log.Printf("stream %s: closed, %d bytes out (%.0f B/s)", nc.RemoteAddr(), total, float64(total)/secs)
	}
}

func (c *conn) poke() {
	select {
	case c.kick <- struct{}{}:
	default:
	}
}

func (c *conn) reader() {
	br := bufio.NewReader(c.nc)
	var buf []byte
	for {
		c.nc.SetReadDeadline(time.Now().Add(Idle))
		b, err := br.ReadByte()
		if err != nil {
			return
		}
		if b != 0 {
			if len(buf) < 2*proto.MaxFrame {
				buf = append(buf, b)
			}
			continue
		}
		raw, ok := proto.COBSDecode(buf)
		if debug {
			log.Printf("stream %s: in % x", c.nc.RemoteAddr(), buf)
		}
		buf = buf[:0]
		if !ok {
			continue // noise, or a lost byte's frame
		}
		typ, p, ok := proto.Unframe(raw)
		if !ok {
			continue
		}
		if !c.frame(typ, p) {
			return
		}
	}
}

func cstr(b []byte) string {
	if i := bytes.IndexByte(b, 0); i >= 0 {
		b = b[:i]
	}
	return strings.ToUpper(strings.TrimSpace(string(b)))
}

func (c *conn) queue(kind byte, typ byte, payload []byte) {
	c.q = append(c.q, queued{kind, proto.Frame(typ, payload)})
}

// drop takes a kind of frame out of the queue (they are stale). True if
// there were any.
func (c *conn) drop(kind byte) bool {
	had := len(c.q)
	keep := c.q[:0]
	for _, f := range c.q {
		if f.kind != kind {
			keep = append(keep, f)
		}
	}
	c.q = keep
	return len(keep) < had
}

// frame handles one frame; false hangs up.
func (c *conn) frame(typ byte, p []byte) bool {
	s := c.s
	switch typ {
	case proto.SCHello:
		if len(p) < proto.HelloLen {
			return false
		}
		c.mu.Lock()
		old := c.room
		c.mu.Unlock()
		if old != nil {
			old.part(c)
		}
		if p[0] != proto.Version {
			c.mu.Lock()
			c.queue(0, proto.CSError, []byte{proto.ErrVersion})
			c.mu.Unlock()
			break
		}
		caps, err := project.ParseHello(p)
		r := s.Room(cstr(p[proto.HRoom : proto.HRoom+proto.RoomLen]))
		c.mu.Lock()
		c.last, c.q, c.acked, c.ack = nil, nil, false, false // (before an error is queued: it would go too)
		c.text = [proto.NTexts]string{}
		c.catSent, c.sv, c.sc, c.scKey, c.wantMap = 0, 0, nil, "", false
		c.sid, c.segs, c.seg, c.segSent, c.played = 0, nil, 0, false, 0
		switch {
		case err != nil:
			log.Printf("stream %s: %v", c.nc.RemoteAddr(), err)
			c.queue(0, proto.CSError, []byte{proto.ErrCaps})
			r = nil
		case r == nil:
			c.queue(0, proto.CSError, []byte{proto.ErrNoRoom})
		}
		c.room, c.caps = r, caps
		c.name = cstr(p[proto.HName : proto.HName+proto.NameLen])
		c.watch = p[proto.HFlags]&proto.HelloWatch != 0 || c.name == ""
		c.mu.Unlock()
		if r != nil {
			r.join(c)
		}
	case proto.SCRooms:
		list := s.Rooms(len(p) > 0 && p[0] == 1)
		c.mu.Lock()
		if len(list) == 0 {
			c.queue(0, proto.CSRoom, []byte{0, 0})
		}
		for i, ri := range list {
			c.queue(0, proto.CSRoom, append([]byte{byte(i), byte(len(list))}, record(ri)...))
		}
		c.mu.Unlock()
	case proto.SCCourses:
		if len(p) < 2 {
			return false
		}
		first := int(p[0]) | int(p[1])<<8
		list := s.Lib.List()
		c.mu.Lock()
		if first >= len(list) {
			c.queue(0, proto.CSCourse, []byte{byte(first), byte(first >> 8), byte(len(list)), byte(len(list) >> 8)})
		}
		for i := first; i < len(list) && i < first+CoursePage; i++ {
			c.queue(0, proto.CSCourse, append([]byte{byte(i), byte(i >> 8), byte(len(list)), byte(len(list) >> 8)}, courseRecord(list[i])...))
		}
		c.mu.Unlock()
	case proto.SCAct:
		if len(p) < 2 {
			return false
		}
		r := c.roomOf()
		if r == nil {
			return true
		}
		r.mu.Lock()
		c.mu.Lock()
		again := c.acked && p[0] == c.lastSeq
		c.lastSeq, c.acked, c.ack, c.ackSeq = p[0], true, true, p[0]
		if !again {
			r.syncLocked()
			c.act(r, int(p[1]), p[2:])
		}
		c.mu.Unlock()
		r.mu.Unlock()
	case proto.SCDone:
		if len(p) < 3 {
			return false
		}
		c.done3(p[0], int(p[1]), p[2])
	case proto.SCResync:
		if len(p) < 3 { // taken, cat16
			return false
		}
		c.mu.Lock()
		if len(p) > 3 && p[3]&proto.ResyncState != 0 {
			// the STATE alone, once what is queued has gone: nothing was
			// lost, so the scene, the script and the queue stay as they are
			c.last = nil
			if c.caps.Exact() {
				c.taken = p[0]
			}
			c.mu.Unlock()
			break
		}
		c.resyncs++
		log.Printf("stream %s: resync %d (the client lost a frame)", c.nc.RemoteAddr(), c.resyncs)
		c.last, c.q = nil, nil
		c.text = [proto.NTexts]string{"?", "?"} // (nothing the server says: both go again)
		if c.caps.Exact() {
			c.taken = p[0] // (what is still on its way stays in flight)
		} else {
			c.sent, c.taken = p[0], p[0]
		}
		c.scKey, c.sc = "", nil // its scene and its script again, whole
		c.segSent = false
		c.catSent = min(int(p[1])|int(p[2])<<8, c.catSent)
		c.mu.Unlock()
	case proto.SCCredit:
		if len(p) > 0 {
			c.mu.Lock()
			c.taken = p[0]
			if int(c.sent-c.taken) > proto.Window {
				c.taken = c.sent // credit for more than was sent: don't wedge
			}
			// A quiet credit: the client has heard nothing for a second. If
			// we have sent nothing for a while either, whatever the counts
			// still differ by was lost on the way: forget it, or the window
			// would stay that much smaller for good.
			if len(p) > 1 && p[1] == proto.CreditQuiet && c.sent != c.taken && time.Since(c.wrote) > QuietAfter {
				if n := int(c.sent - c.taken); n > 0 {
					log.Printf("stream %s: %d bytes never arrived", c.nc.RemoteAddr(), n)
				}
				c.sent = c.taken
			}
			c.mu.Unlock()
		}
	case proto.SCBye:
		if r := c.roomOf(); r != nil {
			r.mu.Lock()
			if c.seat >= 0 {
				r.g.Stand(c.seat, c.id) // (its going takes the spectator away)
			}
			c.mu.Lock()
			c.seat = -1
			c.mu.Unlock()
			r.mu.Unlock()
		}
		return false
	case proto.SCPing:
		c.mu.Lock()
		c.ack, c.ackSeq = true, 0 // answered with a commit
		c.mu.Unlock()
	default:
		return true
	}
	c.poke()
	return true
}

// act applies one action (both locks held).
func (c *conn) act(r *Room, act int, a []byte) {
	g := r.g
	get16 := func(i int) int { return int(a[i]) | int(a[i+1])<<8 }
	// the heading an aim mark at x quarter pixels stands for, in the view
	// this client has
	heading := func(x int) (float64, bool) {
		h := g.Hole()
		if c.sc == nil || h == nil || c.sc.cam.Kind == proto.SkMap {
			return 0, false
		}
		return c.sc.cam.AimHeading(float64(x)/proto.AimQuarter, h.Pin), true
	}
	switch act {
	case proto.ActAim:
		if len(a) >= 2 {
			if hd, ok := heading(get16(0)); ok {
				g.SetAim(c.seat, hd)
			}
		}
	case proto.ActClub:
		if len(a) >= 1 {
			g.SetClub(c.seat, int(a[0]))
		}
	case proto.ActTurn:
		if len(a) >= 1 {
			dir := -1
			if a[0] != 0 {
				dir = 1
			}
			g.TurnView(c.seat, dir, project.Turn)
		}
	case proto.ActSwing:
		// club, x16, power, snap, sv: a swing made in a view the client no
		// longer has is not played
		if len(a) >= 6 && a[5] == c.sv {
			if hd, ok := heading(get16(1)); ok {
				g.Swing(c.seat, int(a[0]), hd, int(a[3]), int(int8(a[4])))
			}
		}
	case proto.ActView:
		if len(a) >= 1 {
			c.wantMap = a[0] == proto.SkMap
		}
	case proto.ActSet:
		if len(a) >= 2 {
			g.SetSetting(c.seat, int(a[0]), int(a[1]))
		}
	case proto.ActCourse:
		if len(a) >= 2 {
			g.SetCourse(c.seat, get16(0))
		}
	case proto.ActStart:
		g.Start(c.seat)
	case proto.ActDone:
		g.Done(c.seat)
	case proto.ActLeave:
		if c.seat >= 0 {
			g.Stand(c.seat, c.id)
			c.seat = -1
		}
		c.full = false
	case proto.ActSit:
		if c.seat < 0 {
			c.seat = g.Sit(c.id, c.name)
			c.full = c.seat < 0
		}
	}
}

func (c *conn) roomOf() *Room {
	c.mu.Lock()
	defer c.mu.Unlock()
	return c.room
}

// done3: the client played segment seg of shot sid and has taken `taken`
// bytes: credit starts again from there (a client that does not count
// every byte may have lost some while it played).
func (c *conn) done3(sid byte, seg int, taken byte) {
	r := c.roomOf()
	if r == nil {
		return
	}
	r.mu.Lock()
	defer r.mu.Unlock()
	c.mu.Lock()
	defer c.mu.Unlock()
	if c.caps.Exact() {
		c.taken = taken
	} else {
		c.sent, c.taken = taken, taken
	}
	if sid == 0 || sid != c.sid || seg != c.seg || c.played == sid {
		return
	}
	if c.seg+1 < len(c.segs) {
		c.seg++
		c.segSent = false
		return
	}
	c.played = sid
	r.syncLocked()
	if c.seat >= 0 {
		r.g.Played(c.seat, sid)
	} else {
		r.g.Played(c.id, sid)
	}
}

func (c *conn) writer() {
	tk := time.NewTicker(PushEvery)
	defer tk.Stop()
	for {
		select {
		case <-c.done:
			return
		case <-tk.C:
		case <-c.kick:
		}
		if err := c.push(); err != nil {
			c.nc.Close()
			return
		}
	}
}

// push queues what the client lacks (catalog, state, scene, script) if
// nothing is waiting and it isn't behind, then sends as much of the queue
// as its credit allows.
func (c *conn) push() error {
	c.mu.Lock()
	r := c.room
	c.mu.Unlock()
	if r != nil {
		r.mu.Lock()
		r.syncLocked()
		c.mu.Lock()
		c.stale(r)
		behind := int(c.sent-c.taken) > proto.Window/2
		if len(c.q) == 0 && (c.ack || !behind) {
			c.build(r)
		}
		c.mu.Unlock()
		r.mu.Unlock()
	}
	return c.flush()
}

// stale throws away what is queued of a view the client need no longer see
// (both locks held). None of it was sent: should the client want that view
// again before another is built, it is made again, whole.
func (c *conn) stale(r *Room) {
	if key, _, _ := c.wants(r); key == c.scKey {
		return
	}
	if c.drop('v') {
		c.scKey, c.sc = "", nil
	}
	if c.drop('x') {
		c.segSent = false
	}
}

// wants is the scene the client should have now: its key ("" for none),
// what it is drawn from, and its kind.
func (c *conn) wants(r *Room) (key string, sp game.Spec, kind int) {
	g := r.g
	if g.Phase != proto.PhPlay {
		return "", sp, 0
	}
	sp, ok := g.Spec(g.Subject(c.seat))
	switch {
	case !ok || c.wantMap:
		return fmt.Sprintf("m/%d", sp.Epoch), sp, proto.SkMap
	case sp.Putt:
		return fmt.Sprintf("p/%d/%.3f,%.3f", sp.Epoch, sp.Ball.X, sp.Ball.Y), sp, proto.SkPutt
	}
	return fmt.Sprintf("v/%d/%.3f,%.3f/%.5f", sp.Epoch, sp.Ball.X, sp.Ball.Y, sp.Heading), sp, proto.SkView
}

// scene is a view for a client shape, drawn once for all its clients.
func (r *Room) scene(cp project.Caps, key string, sp game.Spec, kind int) *scene {
	k := cp.Key() + "|" + key
	if sc, ok := r.cache[k]; ok {
		return sc
	}
	if len(r.cache) > 64 || r.cache == nil {
		r.cache = map[string]*scene{}
	}
	var cam *project.Camera
	switch kind {
	case proto.SkMap:
		cam = project.Map(cp, sp.Hole)
	case proto.SkPutt:
		cam = project.Putt(cp, sp.Ball, sp.Hole.Pin)
	default:
		cam = project.View(cp, sp.Ball, sp.Heading)
	}
	fit := project.Fit(project.Render(sp.Hole, cam, cp, sp.Aim), cp)
	sc := &scene{cam: cam, pic: fit.Picture, bytes: fit.Scene()}
	r.cache[k] = sc
	return sc
}

// build queues the documents (both locks held).
func (c *conn) build(r *Room) {
	g := r.g
	for c.catSent < len(c.s.cat) {
		n := min(len(c.s.cat)-c.catSent, proto.MaxPayload-2)
		p := append([]byte{byte(c.catSent), byte(c.catSent >> 8)}, c.s.cat[c.catSent:c.catSent+n]...)
		c.queue(0, proto.CSCatalog, p)
		c.catSent += n
	}

	subject := g.Subject(c.seat)
	var shot *game.Shot
	if subject >= 0 {
		shot = g.Seats[subject].Shot
	}
	// a stroke is played: whoever was looking at the map looks at it
	if shot != nil && shot.SID != c.played && shot.SID != c.sid {
		c.wantMap = false
	}
	key, sp, kind := c.wants(r)
	fresh := false
	if key != c.scKey {
		c.scKey, c.sc = key, nil
		if key != "" {
			c.sc = r.scene(c.caps, key, sp, kind)
			if c.sv++; c.sv == 0 {
				c.sv = 1
			}
			fresh = true
		}
		c.sid, c.segSent = 0, false // a script is played in a scene: it is made again for this one
	}

	v := game.Viewer{Seat: c.seat, SV: c.sv, CatLen: len(c.s.cat), CatSum: c.s.sum}
	if h := g.Hole(); h != nil {
		v.Map = project.Map(c.caps, h)
		if c.sc != nil && c.sc.cam.Kind != proto.SkMap {
			v.Cam = c.sc.cam
		}
	}
	st := g.State(v)
	if c.ack || !bytes.Equal(st, c.last) {
		for _, p := range proto.Patches(c.last, st) {
			c.queue(0, proto.CSPatch, p)
		}
		var seq byte
		if c.ack {
			seq = c.ackSeq
		}
		c.queue(0, proto.CSCommit, []byte{seq})
		c.last, c.ack = st, false
	}
	if fresh {
		for _, p := range project.SceneFrames(c.sv, c.sc.bytes) {
			c.queue('v', proto.CSScene, p)
		}
	}

	switch {
	case shot == nil || shot.SID == c.played:
		c.sid, c.segs, c.seg, c.segSent = 0, nil, 0, false
	case c.sc != nil && c.sc.cam.Kind != proto.SkMap:
		if c.sid != shot.SID {
			c.sid, c.seg, c.segSent = shot.SID, 0, false
			c.segs = project.Script(c.sc.pic, shot.Res, c.caps, shot.Putter)
		}
		if !c.segSent {
			last := c.seg == len(c.segs)-1
			for _, p := range project.ScriptFrames(c.sid, byte(c.seg), last, c.segs[c.seg]) {
				c.queue('x', proto.CSScript, p)
			}
			c.segSent = true
		}
	}

	// the words last: they never hold the picture or the shot up. (The
	// queue was empty, so none of these is behind an older one.)
	if c.caps.Text > 0 {
		var text [proto.NTexts]string
		text[proto.TextTalk] = g.Talk(c.seat, c.caps.Text)
		text[proto.TextWatch] = game.Fit(r.watching(), c.caps.Text)
		if c.full {
			text[proto.TextWatch] = "THE ROOM IS FULL"
		}
		for i, now := range text {
			if now != c.text[i] {
				c.queue(0, proto.CSText, append([]byte{byte(i)}, now...))
				c.text[i] = now
			}
		}
	}
}

// flush sends the queue's head as far as the client's credit goes.
func (c *conn) flush() error {
	c.mu.Lock()
	inflight := int(c.sent - c.taken)
	var out []byte
	for len(c.q) > 0 && inflight+len(out)+len(c.q[0].b) <= proto.Window {
		out = append(out, c.q[0].b...)
		c.q = c.q[1:]
	}
	if len(out) == 0 && len(c.q) > 0 && inflight == 0 {
		out, c.q = c.q[0].b, c.q[1:] // a frame bigger than the window: alone
	}
	c.sent += uint8(len(out))
	c.total += len(out)
	if len(out) > 0 {
		c.wrote = time.Now()
	}
	c.mu.Unlock()
	if len(out) == 0 {
		return nil
	}
	if debug {
		log.Printf("stream %s: out %d bytes, in flight %d: % x", c.nc.RemoteAddr(), len(out), inflight+len(out), out)
	}
	c.nc.SetWriteDeadline(time.Now().Add(Idle))
	_, err := c.nc.Write(out)
	return err
}
