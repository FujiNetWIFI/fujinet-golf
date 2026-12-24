package project

import (
	"math"

	"fujigolf/internal/proto"
	"fujigolf/internal/sim"
)

// The script's fixed numbers.
const (
	fitTol   = 0.7 // a played frame is never farther than this from the true path, pixels
	topRows  = 2   // the ball never flies above this row
	endPause = 0.6 // seconds the ball rests before the script ends
)

// frame is the ball as one client frame should show it.
type frame struct {
	x, y, sy     float64 // pixels: the ball, and its shadow's row
	size         int     // 0 hidden
	shadow       bool
	sounds       []byte
	hidden, both bool
}

var eventSound = map[int]byte{
	sim.EvBounce: proto.SndBounce, sim.EvSand: proto.SndSand, sim.EvSplash: proto.SndSplash,
	sim.EvTree: proto.SndTree, sim.EvCup: proto.SndCup, sim.EvRoll: proto.SndRoll,
}

// frames is the shot as the client's frames, through pic's camera.
func frames(pic *Picture, res *sim.Result, cp Caps) []frame {
	cam := pic.Cam
	n := int(math.Ceil(float64(len(res.Track)-1)*sim.Dt*float64(cp.Hz))) + 1
	out := make([]frame, n)
	type raw struct {
		sx, sy, gy, depth float64
		ok                bool
		z                 float64
	}
	raws := make([]raw, n)
	squash := 1.0
	for i := range raws {
		t := float64(i) / float64(cp.Hz) / sim.Dt
		k := min(int(t), len(res.Track)-1)
		a := res.Track[k]
		b := res.Track[min(k+1, len(res.Track)-1)]
		u := t - float64(k)
		x := float64(a.X) + (float64(b.X)-float64(a.X))*u
		y := float64(a.Y) + (float64(b.Y)-float64(a.Y))*u
		z := float64(a.Z) + (float64(b.Z)-float64(a.Z))*u
		r := &raws[i]
		r.z = z
		_, r.gy, r.depth, r.ok = cam.Project(x, y, 0)
		if !r.ok {
			continue
		}
		r.sx, r.sy, _, _ = cam.Project(x, y, z)
		if rise := r.gy - r.sy; rise > 0 && r.gy > topRows {
			squash = math.Min(squash, (r.gy-topRows)/rise)
		}
	}
	near := func(x, y int) float32 {
		if x < 0 || y < 0 || x >= pic.W || y >= pic.H {
			return 0
		}
		return pic.Near[y*pic.W+x]
	}
	for i, r := range raws {
		f := &out[i]
		if !r.ok {
			f.hidden, f.both = true, true
			continue
		}
		f.x, f.sy = r.sx, r.gy
		f.y = r.gy - (r.gy-r.sy)*squash
		f.size = max(1, min(3, int(math.Round(0.32*cam.FX/r.depth))))
		if cam.Kind == proto.SkPutt {
			f.size = max(f.size, 2)
		}
		on := f.x >= 0 && f.x < float64(pic.W)
		f.shadow = on && r.z > 0.3 && f.sy >= 0 && f.sy < float64(pic.H)
		if d := near(int(f.x), int(f.sy)); d > 0 && float64(d) < r.depth-0.5 {
			f.shadow = false
		}
		if !on || f.y < 0 || f.y >= float64(pic.H) {
			f.hidden = true
		} else if d := near(int(f.x), int(f.y)); d > 0 && float64(d) < r.depth-0.5 {
			f.hidden = true
		}
		f.both = f.hidden && !f.shadow
		// what is not shown still has numbers: keep them in the picture
		f.x = math.Max(0, math.Min(f.x, float64(pic.W)-0.01))
		f.y = math.Max(0, math.Min(f.y, float64(pic.H)-0.01))
		f.sy = math.Max(0, math.Min(f.sy, float64(pic.H)-0.01))
	}
	for _, e := range res.Events {
		if s, ok := eventSound[e.Kind]; ok {
			i := min(n-1, int(float64(e.I)*sim.Dt*float64(cp.Hz)))
			out[i].sounds = append(out[i].sounds, s)
		}
	}
	return out
}

func fix(v float64) int { return int(math.Round(v * 256)) }

// Script is the shot as SCRIPT segments for a client of shape cp: each
// fits the client's buffer and ends in OpEnd. putt says the putter swung.
func Script(pic *Picture, res *sim.Result, cp Caps, putt bool) [][]byte {
	fr := frames(pic, res, cp)
	var ops [][]byte
	add := func(b ...byte) { ops = append(ops, b) }
	add(proto.OpSwing)
	if putt {
		add(proto.OpSound, proto.SndPutt)
	} else {
		add(proto.OpSound, proto.SndHit)
	}
	// the client's numbers, as it will have them
	var cx, cy, cs int
	set := func(f *frame) {
		cx, cy, cs = fix(f.x), fix(f.y), fix(f.sy)
		add(proto.OpSet, byte(cx), byte(cx>>8), byte(cx>>16), byte(cy), byte(cy>>8), byte(cs), byte(cs>>8))
	}
	look := func(f *frame) byte {
		v := byte(f.size)
		if f.hidden {
			v = 0
		}
		if !f.shadow {
			v |= proto.SizeNoShadow
		}
		return v
	}
	cur := byte(0xFF)
	placed := false
	wait := 0
	flush := func() {
		for wait > 0 {
			n := min(wait, 255)
			add(proto.OpWait, byte(n))
			wait -= n
		}
	}
	for i := 0; i < len(fr); {
		f := &fr[i]
		for _, s := range f.sounds {
			flush()
			add(proto.OpSound, s)
		}
		if lk := look(f); lk != cur {
			flush()
			add(proto.OpSize, lk)
			cur = lk
		}
		if f.both {
			placed = false
			wait++
			i++
			continue
		}
		if !placed {
			flush()
			set(f)
			placed = true
			wait++ // this frame shows where it was put
			i++
			continue
		}
		// fly: the longest run of frames one set of speeds keeps true
		limit := 1
		for limit < 255 && i+limit < len(fr) {
			g := &fr[i+limit]
			if g.both || len(g.sounds) > 0 || look(g) != cur {
				break
			}
			limit++
		}
		// frames i..i+limit-1 are alike; the client is at frame i-1
		best, bvx, bvy, bvs := 0, 0, 0, 0
		for n := 1; n <= limit; n++ {
			g := &fr[i+n-1]
			vx := int(math.Round(float64(fix(g.x)-cx) / float64(n)))
			vy := int(math.Round(float64(fix(g.y)-cy) / float64(n)))
			vs := int(math.Round(float64(fix(g.sy)-cs) / float64(n)))
			if vx < -32768 || vx > 32767 || vy < -32768 || vy > 32767 || vs < -32768 || vs > 32767 {
				break
			}
			ok := true
			x, y, s := cx, cy, cs
			for k := 0; k < n && ok; k++ {
				x, y, s = x+vx, y+vy, s+vs
				h := &fr[i+k]
				// the client's numbers stay in the picture, shown or not
				if x < 0 || y < 0 || s < 0 || x >= pic.W<<8 || y >= pic.H<<8 || s >= pic.H<<8 {
					ok = false
				}
				if math.Abs(float64(x)/256-h.x) > fitTol {
					ok = false
				}
				if !h.hidden && math.Abs(float64(y)/256-h.y) > fitTol {
					ok = false
				}
				if h.shadow && math.Abs(float64(s)/256-h.sy) > fitTol {
					ok = false
				}
			}
			if ok {
				best, bvx, bvy, bvs = n, vx, vy, vs
			} else if n > best+24 {
				break
			}
		}
		if best == 0 {
			// no speed does it (a jump): put the ball there
			flush()
			set(f)
			wait++
			i++
			continue
		}
		flush()
		add(proto.OpFly, byte(best), byte(bvx), byte(bvx>>8), byte(bvy), byte(bvy>>8), byte(bvs), byte(bvs>>8))
		cx, cy, cs = cx+best*bvx, cy+best*bvy, cs+best*bvs
		i += best
	}
	flush()
	if res.Holed || res.Water || res.Out {
		add(proto.OpSize, proto.SizeNoShadow) // gone
	}
	add(proto.OpWait, byte(endPause*float64(cp.Hz)))

	// cut into segments that fit the client's buffer
	var segs [][]byte
	var seg []byte
	for _, op := range ops {
		if len(seg)+len(op)+1 > cp.Buf {
			segs = append(segs, append(seg, proto.OpEnd))
			seg = nil
		}
		seg = append(seg, op...)
	}
	return append(segs, append(seg, proto.OpEnd))
}

// ScriptFrames cuts a segment into CS_SCRIPT payloads: sid, seg, flags,
// off16, bytes.
func ScriptFrames(sid, seg byte, last bool, script []byte) [][]byte {
	var out [][]byte
	const room = proto.MaxPayload - 5
	for off := 0; off < len(script); off += room {
		n := min(room, len(script)-off)
		var flags byte
		if off+n == len(script) {
			flags = proto.SLastFrame
			if last {
				flags |= proto.SLastSeg
			}
		}
		out = append(out, append([]byte{sid, seg, flags, byte(off), byte(off >> 8)}, script[off:off+n]...))
	}
	return out
}

// OpLen is each op's length with its arguments.
var OpLen = [...]int{proto.OpEnd: 1, proto.OpSet: 8, proto.OpFly: 8, proto.OpSize: 2, proto.OpSound: 2, proto.OpWait: 2, proto.OpSwing: 1}

// TrueFrame is where the ball truly is on one client frame (for tests and
// tools: what a script's frames are held to).
type TrueFrame struct {
	X, Y, SY       float64
	Hidden, Shadow bool
}

// Truth is the shot's frames before they are fitted to a script.
func Truth(pic *Picture, res *sim.Result, cp Caps) []TrueFrame {
	fr := frames(pic, res, cp)
	out := make([]TrueFrame, len(fr))
	for i, f := range fr {
		out[i] = TrueFrame{f.x, f.y, f.sy, f.hidden, f.shadow}
	}
	return out
}
