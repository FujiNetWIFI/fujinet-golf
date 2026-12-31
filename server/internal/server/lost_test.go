package server

import (
	"testing"

	"fujigolf/internal/project"
	"fujigolf/internal/proto"
)

// alone is a room in play with one client in it whose connection nobody
// reads: what the server queues for it is looked at in place.
func alone(t *testing.T) (*Room, *conn) {
	t.Helper()
	rigged := newRig(t, map[int]int{proto.SetHoles: proto.HolesThree, proto.SetBots: 1, proto.SetClock: 0})
	room := rigged.s.Room("dev1")
	caps := project.Presets["atari"]
	member := &conn{s: rigged.s, seat: -1, name: "ANN", caps: caps, room: room, kick: make(chan struct{}, 1)}
	room.join(member)
	room.mu.Lock()
	room.g.Start(member.seat)
	room.mu.Unlock()
	return room, member
}

// look is push without the sending: what is stale goes, and what is lacking
// is built if there is room for it.
func (c *conn) look(r *Room, room bool) {
	r.mu.Lock()
	defer r.mu.Unlock()
	c.mu.Lock()
	defer c.mu.Unlock()
	c.stale(r)
	if room {
		c.build(r)
	}
}

func (c *conn) count(kind byte) (n int) {
	for _, f := range c.q {
		if f.kind == kind {
			n++
		}
	}
	return n
}

// TestViewThereAndBack: a client whose picture is on its way asks for the
// map and, before that is built, for the view again. The rest of the
// picture was thrown away with the first; it must not count as sent.
func TestViewThereAndBack(t *testing.T) {
	room, member := alone(t)
	member.look(room, true)
	whole, version := member.count('v'), member.sv
	if whole < 3 {
		t.Fatalf("the picture is %d frames", whole)
	}
	member.q = nil // the first of it has gone out...
	for _, p := range project.SceneFrames(member.sv, member.sc.bytes)[1:] {
		member.queue('v', proto.CSScene, p)
	}
	member.wantMap = true
	member.look(room, false) // ...the client is behind: nothing new is built
	member.wantMap = false
	member.look(room, true)
	if got := member.count('v'); got != whole || member.sv == version {
		t.Errorf("%d frames of the view queued (version %d, was %d), want all %d again", got, member.sv, version, whole)
	}
}
