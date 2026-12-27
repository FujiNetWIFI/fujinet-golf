// Package client speaks the stream protocol from the player's side, as the
// 8-bit clients do (docs/PROTOCOL.md): for the tests and the test players.
// What it decodes is what a real client draws (package view).
package client

import (
	"bufio"
	"errors"
	"net"
	"strings"
	"time"

	"fujigolf/internal/project"
	"fujigolf/internal/proto"
	"fujigolf/internal/view"
)

// Segment is a whole SCRIPT segment, ready to play.
type Segment struct {
	SID, Seg byte
	Last     bool
	B        []byte
}

// Client is one connection.
type Client struct {
	nc    net.Conn
	br    *bufio.Reader
	buf   []byte
	stage [proto.StateLen]byte
	owed  int
	seq   byte
	seg   []byte
	segID [2]byte
	raw   []byte // the scene being received

	Taken    uint8
	Caps     project.Caps
	State    [proto.StateLen]byte // the last whole STATE
	Commits  int
	Acked    byte
	Rooms    [][]byte // CS_ROOM records, as listed
	Courses  [][]byte // CS_COURSE records, as listed
	NCourses int      // how many the server has
	Err      byte
	BytesIn  int
	Catalog  []byte
	SV       byte        // the scene being received or held
	Scene    *view.Scene // whole and decoded (nil while it arrives)
	SceneErr error
	SceneLen int       // the whole scene's bytes
	Scenes   int       // whole scenes so far
	Ready    []Segment // segments whole and not played yet
	Garbled  int
	Text     [proto.NTexts]string // the rows of words
	Texts    int                  // how many came

	swung byte      // Auto: the swing not yet answered
	spoke time.Time // when it last sent anything
}

// Dial connects to a server's stream port.
func Dial(addr string) (*Client, error) {
	nc, err := net.DialTimeout("tcp", addr, 5*time.Second)
	if err != nil {
		return nil, err
	}
	return &Client{nc: nc, br: bufio.NewReader(nc)}, nil
}

func (c *Client) Close() error { return c.nc.Close() }

func (c *Client) send(typ byte, p []byte) error {
	c.spoke = time.Now()
	c.nc.SetWriteDeadline(time.Now().Add(5 * time.Second))
	_, err := c.nc.Write(proto.Frame(typ, p))
	return err
}

func pad(s string, n int) []byte {
	b := make([]byte, n)
	copy(b, strings.ToUpper(s))
	return b
}

// Hello sits down in a room (or watches it) as a client of shape cp.
func (c *Client) Hello(room, name string, cp project.Caps, watch bool) error {
	p := make([]byte, cp.HelloLen())
	p[0] = proto.Version
	if watch {
		p[proto.HFlags] = proto.HelloWatch
	}
	copy(p[proto.HRoom:], pad(room, proto.RoomLen))
	copy(p[proto.HName:], pad(name, proto.NameLen))
	cp.Hello(p)
	c.Caps = cp
	c.Scene, c.raw, c.SV, c.Ready, c.seg = nil, nil, 0, nil, nil
	return c.send(proto.SCHello, p)
}

// ListRooms asks for the rooms (dev: the dev rooms too).
func (c *Client) ListRooms(dev bool) error {
	c.Rooms = nil
	var p []byte
	if dev {
		p = []byte{1}
	}
	return c.send(proto.SCRooms, p)
}

// ListCourses asks for the courses from place first in the list.
func (c *Client) ListCourses(first int) error {
	c.Courses = nil
	return c.send(proto.SCCourses, []byte{byte(first), byte(first >> 8)})
}

// Act sends an action; the STATE that answers it has Acked == the seq
// returned.
func (c *Client) Act(act byte, args ...byte) (byte, error) {
	if c.seq++; c.seq == 0 {
		c.seq = 1
	}
	c.swung = 0
	return c.seq, c.send(proto.SCAct, append([]byte{c.seq, act}, args...))
}

// Swing sends a swing made in the scene the client holds.
func (c *Client) Swing(club, aimX, power, snap int) (byte, error) {
	return c.Act(proto.ActSwing, byte(club), byte(aimX), byte(aimX>>8), byte(power), byte(int8(snap)), c.SV)
}

// Done says a segment was played.
func (c *Client) Done(sid, seg byte) error {
	return c.send(proto.SCDone, []byte{sid, seg, c.Taken})
}

func (c *Client) Ping() error { return c.send(proto.SCPing, nil) }
func (c *Client) Bye() error  { return c.send(proto.SCBye, nil) }

// Resync asks for everything again.
func (c *Client) Resync() error {
	c.Scene, c.raw, c.Ready, c.seg = nil, nil, nil, nil
	n := len(c.Catalog)
	return c.send(proto.SCResync, []byte{c.Taken, byte(n), byte(n >> 8)})
}

// ResyncState asks for the STATE alone again, as a client that keeps none
// whole does when it puts a new screen up: what it holds of it is
// forgotten here too, so the next commit's STATE is what the server sent.
func (c *Client) ResyncState() error {
	c.stage, c.State = [proto.StateLen]byte{}, [proto.StateLen]byte{}
	have := len(c.Catalog)
	return c.send(proto.SCResync, []byte{c.Taken, byte(have), byte(have >> 8), proto.ResyncState})
}

var errTimeout = errors.New("client: timeout")

// Step reads and applies one frame (waiting at most d) and returns its
// type. A garbled frame is skipped (type 0).
func (c *Client) Step(d time.Duration) (byte, error) {
	if time.Since(c.spoke) > 10*time.Second { // a quiet client says it is still there
		if err := c.Ping(); err != nil {
			return 0, err
		}
	}
	c.nc.SetReadDeadline(time.Now().Add(d))
	for {
		b, err := c.br.ReadByte()
		if err != nil {
			var ne net.Error
			if errors.As(err, &ne) && ne.Timeout() {
				return 0, errTimeout
			}
			return 0, err
		}
		c.BytesIn++
		c.Taken++
		if c.owed++; c.owed >= 48 {
			c.owed = 0
			if err := c.send(proto.SCCredit, []byte{c.Taken}); err != nil {
				return 0, err
			}
		}
		if b != 0 {
			c.buf = append(c.buf, b)
			continue
		}
		raw, ok := proto.COBSDecode(c.buf)
		c.buf = c.buf[:0]
		if !ok {
			c.Garbled++
			return 0, nil
		}
		typ, p, ok := proto.Unframe(raw)
		if !ok {
			c.Garbled++
			return 0, nil
		}
		c.apply(typ, p)
		return typ, nil
	}
}

func (c *Client) apply(typ byte, p []byte) {
	switch typ {
	case proto.CSPatch:
		proto.ApplyPatch(c.stage[:], p)
	case proto.CSCommit:
		c.State = c.stage
		c.Commits++
		if len(p) > 0 && p[0] != 0 {
			c.Acked = p[0]
		}
	case proto.CSRoom:
		if len(p) >= 2+proto.RoomRec {
			c.Rooms = append(c.Rooms, append([]byte(nil), p[2:]...))
		}
	case proto.CSCourse:
		if len(p) >= 4 {
			c.NCourses = int(p[2]) | int(p[3])<<8
		}
		if len(p) >= 4+proto.CourseRec {
			c.Courses = append(c.Courses, append([]byte(nil), p[4:]...))
		}
	case proto.CSError:
		if len(p) > 0 {
			c.Err = p[0]
		}
	case proto.CSCatalog:
		if len(p) >= 2 {
			off := int(p[0]) | int(p[1])<<8
			if off <= len(c.Catalog) {
				c.Catalog = append(c.Catalog[:off], p[2:]...)
			}
		}
	case proto.CSText:
		if len(p) > 0 && int(p[0]) < len(c.Text) {
			c.Text[p[0]] = string(p[1:])
			c.Texts++
		}
	case proto.CSScene:
		if len(p) < 4 {
			return
		}
		sv, flags, off := p[0], p[1], int(p[2])|int(p[3])<<8
		if off == 0 { // a new scene: whatever was arriving is dropped
			c.SV, c.raw, c.Scene, c.SceneErr = sv, nil, nil, nil
		}
		if sv != c.SV || off != len(c.raw) {
			return // a piece was lost: wait for the next scene
		}
		c.raw = append(c.raw, p[4:]...)
		if flags&proto.VLast != 0 {
			c.Scene, c.SceneErr = view.Decode(c.raw, c.Caps)
			c.SceneLen = len(c.raw)
			c.Scenes++
		}
	case proto.CSScript:
		if len(p) < 5 {
			return
		}
		off := int(p[3]) | int(p[4])<<8
		if off == 0 {
			c.seg, c.segID = nil, [2]byte{p[0], p[1]}
		}
		if c.segID != [2]byte{p[0], p[1]} || off != len(c.seg) {
			return
		}
		c.seg = append(c.seg, p[5:]...)
		if p[2]&proto.SLastFrame != 0 {
			c.Ready = append(c.Ready, Segment{SID: p[0], Seg: p[1], Last: p[2]&proto.SLastSeg != 0, B: c.seg})
			c.seg = nil
		}
	}
}

// Until steps until cond is true (or d passes).
func (c *Client) Until(d time.Duration, cond func() bool) error {
	end := time.Now().Add(d)
	for !cond() {
		left := time.Until(end)
		if left <= 0 {
			return errTimeout
		}
		if _, err := c.Step(min(left, 200*time.Millisecond)); err != nil && err != errTimeout {
			return err
		}
	}
	return nil
}

// The STATE's fields a player goes by.
func (c *Client) Phase() int   { return int(c.State[proto.OPhase]) }
func (c *Client) Seat() int    { return int(c.State[proto.OSeat]) }
func (c *Client) Subject() int { return int(c.State[proto.OSubject]) }
func (c *Client) Sub() int     { return int(c.State[proto.OSub]) }
func (c *Client) Get16(off int) int {
	return int(c.State[off]) | int(c.State[off+1])<<8
}

// CatClubs reads the clubs' carries out of the CATALOG.
func (c *Client) CatClubs() []int {
	b := c.Catalog
	if len(b) < 2 {
		return nil
	}
	n := int(b[1])
	b = b[2:]
	var out []int
	for i := 0; i < n && len(b) >= 3; i++ {
		out = append(out, int(b[0])|int(b[1])<<8)
		b = b[3+int(b[2]):]
	}
	return out
}

// Auto plays this client's part of a game for one step: it watches
// whatever script is ready, and when it is its shot (and it holds the
// scene it is to shoot in) swings the club it was offered along the line
// it was offered, as hard as the distance asks. It reports what it did:
// "swing", "watch", or "".
func (c *Client) Auto() (string, error) {
	if len(c.Ready) > 0 {
		s := c.Ready[0]
		c.Ready = c.Ready[1:]
		if _, err := view.Play([][]byte{s.B}); err != nil {
			return "", err
		}
		return "watch", c.Done(s.SID, s.Seg)
	}
	if c.Phase() == proto.PhCard || c.Phase() == proto.PhOver {
		return "", nil
	}
	if c.swung != 0 && c.Acked != c.swung {
		return "", nil // the last swing is not answered yet
	}
	if c.Phase() != proto.PhPlay || c.Subject() != c.Seat() || c.Sub() != proto.SsAim ||
		c.Scene == nil || c.SV != c.State[proto.OSV] || c.Scene.Kind == proto.SkMap {
		return "", nil
	}
	club := int(c.State[proto.OClub])
	power := 100
	dist := c.Get16(proto.ODist)
	if ft := int(c.State[proto.OPuttFt]); ft > 0 && club == len(c.CatClubs())-1 {
		power = min(120, (dist*100+150)/ft)
	} else if carries := c.CatClubs(); club < len(carries) && carries[club] > 0 {
		power = min(100, dist*100/carries[club])
	}
	seq, err := c.Swing(club, c.Get16(proto.OAimX), max(power, 4), 0)
	c.swung = seq
	return "swing", err
}
