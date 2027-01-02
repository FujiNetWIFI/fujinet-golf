// Package web serves the course editor and the course library over HTTP:
//
//	GET  /                          the editor
//	GET  /view.html                 the viewer: every published course and hole
//	GET  /api/courses               the published courses
//	GET  /api/courses/{num}         one of them, as a course's JSON
//	GET  /api/presets               the machines a preview can be drawn as
//	POST /api/drafts                start a course: its id and its key
//	GET  /api/drafts/{id}           a course's working copy
//	PUT  /api/drafts/{id}           save it
//	POST /api/drafts/{id}/publish   make it the version rooms play
//	POST /api/check                 what is wrong with a course (?play=1: a bot tries it too)
//	POST /api/preview               a hole as a machine draws it: a PNG
//
// Nobody has an account: whoever holds a course's key may change it. The
// key comes in the X-Golf-Key header (the editor's way: a header is in no
// server's access log) or as ?key=. Every address is relative, so the
// editor works behind a proxy at any path.
package web

import (
	"bytes"
	"embed"
	"encoding/json"
	"errors"
	"fmt"
	"image/png"
	"io"
	"io/fs"
	"log"
	"math"
	"net"
	"net/http"
	"sort"
	"strconv"
	"strings"
	"sync"
	"time"

	"fujigolf/internal/course"
	"fujigolf/internal/library"
	"fujigolf/internal/look"
	"fujigolf/internal/project"
	"fujigolf/internal/view"
)

//go:embed static
var static embed.FS

// TrustProxy says the server sits behind a proxy that sets
// X-Forwarded-For: the limits then count by the address in it.
var TrustProxy bool

// limiter is a token bucket for each client address.
type limiter struct {
	mu    sync.Mutex
	rate  float64 // tokens a second
	burst float64
	seen  map[string]*bucket
}

type bucket struct {
	tokens float64
	last   time.Time
}

func newLimiter(rate, burst float64) *limiter {
	return &limiter{rate: rate, burst: burst, seen: map[string]*bucket{}}
}

func (l *limiter) allow(who string) bool {
	l.mu.Lock()
	defer l.mu.Unlock()
	now := time.Now()
	if len(l.seen) > 10000 { // forget everyone rather than grow without end
		l.seen = map[string]*bucket{}
	}
	b := l.seen[who]
	if b == nil {
		b = &bucket{tokens: l.burst, last: now}
		l.seen[who] = b
	}
	b.tokens = math.Min(l.burst, b.tokens+now.Sub(b.last).Seconds()*l.rate)
	b.last = now
	if b.tokens < 1 {
		return false
	}
	b.tokens--
	return true
}

func who(r *http.Request) string {
	if TrustProxy {
		if f := r.Header.Get("X-Forwarded-For"); f != "" {
			parts := strings.Split(f, ",")
			return strings.TrimSpace(parts[len(parts)-1])
		}
	}
	host, _, err := net.SplitHostPort(r.RemoteAddr)
	if err != nil {
		return r.RemoteAddr
	}
	return host
}

// editKey is the key a request carries for a course's working copy.
func editKey(r *http.Request) string {
	if k := r.Header.Get("X-Golf-Key"); k != "" {
		return k
	}
	return r.URL.Query().Get("key")
}

// Handler is the editor and the library's API.
func Handler(lib *library.Library) http.Handler {
	files, err := fs.Sub(static, "static")
	if err != nil {
		panic(err)
	}
	reads := newLimiter(20, 60)
	draws := newLimiter(12, 40) // a preview being dragged asks for ten a second
	writes := newLimiter(1, 12)
	publishes := newLimiter(0.1, 3)
	mux := http.NewServeMux()
	mux.Handle("GET /", http.FileServerFS(files))
	mux.HandleFunc("GET /manifest.webmanifest", func(w http.ResponseWriter, r *http.Request) {
		w.Header().Set("Content-Type", "application/manifest+json") // the file server may not know it
		http.ServeFileFS(w, r, files, "manifest.webmanifest")
	})

	fail := func(w http.ResponseWriter, code int, err error) {
		w.Header().Set("Content-Type", "application/json")
		w.WriteHeader(code)
		json.NewEncoder(w).Encode(map[string]string{"error": err.Error()})
	}
	send := func(w http.ResponseWriter, v any) {
		w.Header().Set("Content-Type", "application/json")
		w.Header().Set("Cache-Control", "no-store")
		json.NewEncoder(w).Encode(v)
	}
	limited := func(l *limiter, h http.HandlerFunc) http.HandlerFunc {
		return func(w http.ResponseWriter, r *http.Request) {
			if !l.allow(who(r)) {
				fail(w, http.StatusTooManyRequests, errors.New("slow down a little"))
				return
			}
			h(w, r)
		}
	}
	body := func(w http.ResponseWriter, r *http.Request) ([]byte, bool) {
		b, err := io.ReadAll(http.MaxBytesReader(w, r.Body, library.MaxDraft+1024))
		if err != nil {
			fail(w, http.StatusRequestEntityTooLarge, errors.New("too big"))
			return nil, false
		}
		return b, true
	}
	libErr := func(w http.ResponseWriter, err error) {
		switch {
		case errors.Is(err, library.ErrNotFound):
			fail(w, http.StatusNotFound, err)
		case errors.Is(err, library.ErrKey):
			fail(w, http.StatusForbidden, err)
		case errors.Is(err, library.ErrFull):
			fail(w, http.StatusInsufficientStorage, err)
		default:
			fail(w, http.StatusBadRequest, err)
		}
	}

	mux.HandleFunc("GET /api/courses", limited(reads, func(w http.ResponseWriter, r *http.Request) {
		send(w, lib.List())
	}))
	mux.HandleFunc("GET /api/courses/{num}", limited(reads, func(w http.ResponseWriter, r *http.Request) {
		num, _ := strconv.Atoi(r.PathValue("num"))
		b, info, ok := lib.Published(num)
		if !ok {
			fail(w, http.StatusNotFound, library.ErrNotFound)
			return
		}
		w.Header().Set("Content-Type", "application/json")
		w.Header().Set("X-Course-Version", strconv.Itoa(info.Version))
		w.Write(b)
	}))
	mux.HandleFunc("GET /api/presets", limited(reads, func(w http.ResponseWriter, r *http.Request) {
		send(w, presets())
	}))
	mux.HandleFunc("POST /api/drafts", limited(writes, func(w http.ResponseWriter, r *http.Request) {
		b, ok := body(w, r)
		if !ok {
			return
		}
		id, key, err := lib.Create(b)
		if err != nil {
			libErr(w, err)
			return
		}
		send(w, map[string]any{"id": id, "key": key})
	}))
	mux.HandleFunc("GET /api/drafts/{id}", limited(reads, func(w http.ResponseWriter, r *http.Request) {
		draft, num, version, err := lib.Draft(r.PathValue("id"), editKey(r))
		if err != nil {
			libErr(w, err)
			return
		}
		send(w, map[string]any{"draft": json.RawMessage(draft), "num": num, "version": version})
	}))
	mux.HandleFunc("PUT /api/drafts/{id}", limited(writes, func(w http.ResponseWriter, r *http.Request) {
		b, ok := body(w, r)
		if !ok {
			return
		}
		if err := lib.Save(r.PathValue("id"), editKey(r), b); err != nil {
			libErr(w, err)
			return
		}
		send(w, map[string]any{"saved": true})
	}))
	mux.HandleFunc("POST /api/drafts/{id}/publish", limited(publishes, func(w http.ResponseWriter, r *http.Request) {
		num, version, err := lib.Publish(r.PathValue("id"), editKey(r))
		if err != nil {
			libErr(w, err)
			return
		}
		log.Printf("library: course %d published, version %d", num, version)
		send(w, map[string]any{"num": num, "version": version})
	}))
	mux.HandleFunc("POST /api/check", limited(writes, func(w http.ResponseWriter, r *http.Request) {
		b, ok := body(w, r)
		if !ok {
			return
		}
		var c *course.Course
		var err error
		if r.URL.Query().Get("play") != "" {
			if !publishes.allow(who(r)) {
				fail(w, http.StatusTooManyRequests, errors.New("slow down a little"))
				return
			}
			c, err = library.Vet(b)
		} else {
			c, err = course.Parse(b)
		}
		if err != nil {
			send(w, map[string]any{"ok": false, "error": err.Error()})
			return
		}
		yards := make([]int, len(c.Holes))
		for i := range c.Holes {
			yards[i] = c.Holes[i].Yards()
		}
		send(w, map[string]any{"ok": true, "par": c.Par(), "yards": yards})
	}))
	mux.HandleFunc("POST /api/preview", limited(draws, func(w http.ResponseWriter, r *http.Request) {
		b, ok := body(w, r)
		if !ok {
			return
		}
		img, err := preview(b)
		if err != nil {
			fail(w, http.StatusBadRequest, err)
			return
		}
		w.Header().Set("Content-Type", "image/png")
		w.Header().Set("Cache-Control", "no-store")
		w.Write(img)
	}))
	return mux
}

// Preset is a machine a preview can be drawn as.
type Preset struct {
	Name  string `json:"name"`
	Label string `json:"label"`
	W     int    `json:"w"`
	H     int    `json:"h"`
}

var presetLabels = map[string]string{
	"a2hgr": "Apple II (hi-res)", "a2mono": "Apple II (hi-res, one-colour screen)", "a2dhgr": "Apple II (double hi-res)", "a2gs": "Apple IIgs",
	"atari": "Atari 8-bit / 5200", "mono": "Monochrome bitmap", "intv": "Intellivision",
	"zx": "ZX Spectrum", "nes": "NES", "sms": "Sega Master System", "atari7800": "Atari 7800", "vcs": "Atari 2600 (playfield)", "blocks": "Block graphics, 1 bit",
	"chf": "Fairchild Channel F", "arcadia": "Emerson Arcadia 2001", "o2": "Odyssey 2 / Videopac",
	"coco2": "Color Computer 1/2", "coco3": "Color Computer 3",
	"tms": "Coleco Adam / ColecoVision", "astro": "Bally Astrocade", "studio2": "RCA Studio II", "h19": "Heathkit H89",
	"osi24": "OSI Challenger 1P (24x24)", "osi48": "OSI Challenger 1P (48x12)",
	"pmd85": "Tesla PMD 85 (one colour)", "pmd85rgbm": "Tesla PMD 85 (RGBM)", "pmd85ace": "Tesla PMD 85 (ColorACE)",
	"vcspal": "Atari 2600 (playfield, PAL)",
	"cga":    "IBM PC (CGA)", "pcjr": "IBM PCjr / Tandy 1000", "vga": "IBM PC (VGA / MCGA)",
}

func presets() []Preset {
	var out []Preset
	for name, cp := range project.Presets {
		if name == "o2pal" {
			continue // the same picture as o2's, at fifty frames
		}
		if !look.Ready(name) {
			continue // its picture needs a character ROM this server has not got
		}
		out = append(out, Preset{name, presetLabels[name], cp.W, cp.H})
	}
	sort.Slice(out, func(a, b int) bool {
		if (out[a].Name == "atari") != (out[b].Name == "atari") {
			return out[a].Name == "atari"
		}
		return out[a].Label < out[b].Label
	})
	return out
}

// preview draws what the request asks for:
//
//	{"hole": {...}, "as": "atari", "kind": "view", "at": [x,y], "turn": 0}
//
// kind is view, putt or map; at is the ball (the tee when left out; for a
// putt, eight yards short of the pin); turn is degrees right of the pin.
func preview(b []byte) ([]byte, error) {
	var req struct {
		Hole course.Hole `json:"hole"`
		As   string      `json:"as"`
		Kind string      `json:"kind"`
		At   *course.Pt  `json:"at"`
		Turn float64     `json:"turn"`
	}
	if err := json.Unmarshal(b, &req); err != nil {
		return nil, fmt.Errorf("not a preview request: %w", err)
	}
	h := &req.Hole
	if err := h.Sane(); err != nil {
		return nil, err
	}
	cp, ok := project.Presets[req.As]
	if !ok || !look.Ready(req.As) {
		return nil, fmt.Errorf("no machine called %q", req.As)
	}
	ball := h.Tee
	if req.Kind == "putt" {
		ball = h.Pin.Add(course.Dir(h.Pin.Heading(h.Tee)).Mul(8))
	}
	if req.At != nil {
		ball = *req.At
		if math.IsNaN(ball.X) || math.IsNaN(ball.Y) || ball.X < 0 || ball.Y < 0 || ball.X > h.W || ball.Y > h.L {
			return nil, errors.New("that spot is outside the hole")
		}
	}
	if math.IsNaN(req.Turn) || math.Abs(req.Turn) > 360 {
		return nil, errors.New("turn is in degrees")
	}
	var cam *project.Camera
	switch req.Kind {
	case "putt":
		cam = project.Putt(cp, ball, h.Pin)
	case "map":
		cam = project.Map(cp, h)
	default:
		cam = project.View(cp, ball, ball.Heading(h.Pin)+req.Turn*math.Pi/180)
	}
	fit := project.Fit(project.Render(h, cam, cp, ball.Heading(h.Pin)), cp)
	sc, err := view.Decode(fit.Scene(), cp)
	if err != nil {
		return nil, err
	}
	tall := max(1, int(math.Round(640/(float64(cp.W)*float64(cp.Par)/64))))
	var out bytes.Buffer
	if err := png.Encode(&out, look.Paint(req.As, "", sc, cp, tall)); err != nil {
		return nil, err
	}
	return out.Bytes(), nil
}

// Listen serves the editor on addr in the background.
func Listen(addr string, lib *library.Library) (net.Addr, error) {
	ln, err := net.Listen("tcp", addr)
	if err != nil {
		return nil, err
	}
	srv := &http.Server{Handler: Handler(lib), ReadHeaderTimeout: 10 * time.Second, ReadTimeout: 30 * time.Second,
		WriteTimeout: 60 * time.Second, IdleTimeout: 2 * time.Minute, MaxHeaderBytes: 16 << 10}
	log.Printf("editor on http://%s/", ln.Addr())
	go func() { log.Println("web:", srv.Serve(ln)) }()
	return ln.Addr(), nil
}
