// Package library keeps the courses: the built-in ones, and the ones people
// make in the editor, each a JSON file in a folder. A course has a draft
// (what its author is working on) and, once published, the version rooms
// play, which never changes under a round: publishing again makes a new
// version.
package library

import (
	"crypto/rand"
	"crypto/subtle"
	"encoding/json"
	"errors"
	"fmt"
	"io"
	mrand "math/rand/v2"
	"net/http"
	"os"
	"path/filepath"
	"sort"
	"strings"
	"sync"
	"time"

	"fujigolf/courses"
	"fujigolf/internal/bot"
	"fujigolf/internal/course"
	"fujigolf/internal/game"
)

// FirstNum is the first number given to a course made in the editor; the
// built-in ones count from 1.
const FirstNum = 100

// MaxCourses is how many records a library holds.
const MaxCourses = 5000

// Record is one course on disk.
type Record struct {
	ID      string          `json:"id"`
	Key     string          `json:"key"` // whoever has it may change the course
	Num     int             `json:"num"` // what a host types (0: not published)
	Version int             `json:"version"`
	Hidden  bool            `json:"hidden,omitempty"` // taken off the list
	Updated time.Time       `json:"updated"`
	Draft   json.RawMessage `json:"draft"`
	Public  json.RawMessage `json:"published,omitempty"`
}

// Info is a published course in the list.
type Info struct {
	Num     int       `json:"num"`
	Name    string    `json:"name"`
	Author  string    `json:"author"`
	Holes   int       `json:"holes"`
	Par     int       `json:"par"`
	Yards   int       `json:"yards"`
	Version int       `json:"version"`
	Updated time.Time `json:"updated"`
}

// Library is the courses a server knows.
type Library struct {
	dir string // "": nothing is saved (tests, a game server fed from elsewhere)

	mu      sync.Mutex
	recs    map[string]*Record
	entries map[int]*game.Entry
	infos   map[int]Info
	raw     map[int][]byte
}

var (
	ErrNotFound = errors.New("no such course")
	ErrKey      = errors.New("that is not this course's edit link")
	ErrFull     = errors.New("the library is full")
)

// Open loads the built-in courses and those in dir (made if missing; ""
// keeps everything in memory).
func Open(dir string) (*Library, error) {
	l := &Library{dir: dir, recs: map[string]*Record{}, entries: map[int]*game.Entry{}, infos: map[int]Info{}, raw: map[int][]byte{}}
	for i, name := range courses.Order {
		b, err := courses.FS.ReadFile(name)
		if err != nil {
			return nil, err
		}
		c, err := course.Parse(b)
		if err != nil {
			return nil, fmt.Errorf("%s: %w", name, err)
		}
		l.put(i+1, 1, time.Time{}, c, b)
	}
	if dir == "" {
		return l, nil
	}
	if err := os.MkdirAll(dir, 0o755); err != nil {
		return nil, err
	}
	files, err := filepath.Glob(filepath.Join(dir, "*.json"))
	if err != nil {
		return nil, err
	}
	for _, f := range files {
		b, err := os.ReadFile(f)
		if err != nil {
			return nil, err
		}
		var r Record
		if err := json.Unmarshal(b, &r); err != nil || r.ID == "" || r.ID+".json" != filepath.Base(f) {
			return nil, fmt.Errorf("%s: not a course record", f)
		}
		l.recs[r.ID] = &r
		if r.Num > 0 && !r.Hidden && len(r.Public) > 0 {
			c, err := course.Parse(r.Public)
			if err != nil {
				return nil, fmt.Errorf("%s: %w", f, err)
			}
			l.put(r.Num, r.Version, r.Updated, c, r.Public)
		}
	}
	return l, nil
}

func (l *Library) put(num, version int, when time.Time, c *course.Course, raw []byte) {
	yards := 0
	for i := range c.Holes {
		yards += c.Holes[i].Yards()
	}
	l.entries[num] = &game.Entry{Num: num, Name: c.Name, Author: c.Author, C: c}
	l.infos[num] = Info{Num: num, Name: c.Name, Author: c.Author, Holes: len(c.Holes), Par: c.Par(), Yards: yards, Version: version, Updated: when}
	l.raw[num] = raw
}

// Course is game.Library's: the published course numbered num.
func (l *Library) Course(num int) *game.Entry {
	l.mu.Lock()
	defer l.mu.Unlock()
	return l.entries[num]
}

// First is game.Library's: course 1.
func (l *Library) First() *game.Entry { return l.Course(1) }

// List is the published courses, by number.
func (l *Library) List() []Info {
	l.mu.Lock()
	defer l.mu.Unlock()
	out := make([]Info, 0, len(l.infos))
	for _, i := range l.infos {
		out = append(out, i)
	}
	sort.Slice(out, func(a, b int) bool { return out[a].Num < out[b].Num })
	return out
}

// Published is a published course's JSON.
func (l *Library) Published(num int) ([]byte, Info, bool) {
	l.mu.Lock()
	defer l.mu.Unlock()
	b, ok := l.raw[num]
	return b, l.infos[num], ok
}

func token(n int) string {
	const letters = "abcdefghjkmnpqrstuvwxyz23456789"
	b := make([]byte, n)
	rand.Read(b)
	for i := range b {
		b[i] = letters[int(b[i])%len(letters)]
	}
	return string(b)
}

// draftOK checks a draft enough to keep it: it must be a course's JSON and
// not huge; it need not be playable yet.
func draftOK(draft []byte) error {
	if len(draft) > MaxDraft {
		return fmt.Errorf("a course is at most %d bytes", MaxDraft)
	}
	var c course.Course
	if err := json.Unmarshal(draft, &c); err != nil {
		return fmt.Errorf("not a course: %w", err)
	}
	if len(c.Holes) > course.MaxHoles {
		return fmt.Errorf("a course has at most %d holes", course.MaxHoles)
	}
	return nil
}

// MaxDraft is the largest course the library takes, bytes.
const MaxDraft = 256 << 10

// Create starts a new course from a draft and returns its id and its key.
func (l *Library) Create(draft []byte) (id, key string, err error) {
	if err := draftOK(draft); err != nil {
		return "", "", err
	}
	l.mu.Lock()
	defer l.mu.Unlock()
	if len(l.recs) >= MaxCourses {
		return "", "", ErrFull
	}
	r := &Record{ID: token(12), Key: token(24), Updated: time.Now().UTC(), Draft: append([]byte(nil), draft...)}
	l.recs[r.ID] = r
	return r.ID, r.Key, l.save(r)
}

func (l *Library) rec(id, key string) (*Record, error) {
	r := l.recs[id]
	if r == nil {
		return nil, ErrNotFound
	}
	if subtle.ConstantTimeCompare([]byte(r.Key), []byte(key)) != 1 {
		return nil, ErrKey
	}
	return r, nil
}

// Draft is a course's working copy and where it stands.
func (l *Library) Draft(id, key string) (draft []byte, num, version int, err error) {
	l.mu.Lock()
	defer l.mu.Unlock()
	r, err := l.rec(id, key)
	if err != nil {
		return nil, 0, 0, err
	}
	return r.Draft, r.Num, r.Version, nil
}

// Save replaces a course's working copy.
func (l *Library) Save(id, key string, draft []byte) error {
	if err := draftOK(draft); err != nil {
		return err
	}
	l.mu.Lock()
	defer l.mu.Unlock()
	r, err := l.rec(id, key)
	if err != nil {
		return err
	}
	r.Draft, r.Updated = append([]byte(nil), draft...), time.Now().UTC()
	return l.save(r)
}

// free is the lowest number no course has: a deleted course's is given
// again, a hidden one's is not. l.mu is held.
func (l *Library) free() int {
	used := map[int]bool{}
	for _, rec := range l.recs {
		used[rec.Num] = true
	}
	num := FirstNum
	for used[num] {
		num++
	}
	return num
}

// Publish makes a course's working copy the version rooms play, if it is
// playable (Vet). It keeps its number; the first time, it is given one.
func (l *Library) Publish(id, key string) (num, version int, err error) {
	l.mu.Lock()
	r, err := l.rec(id, key)
	var draft []byte
	if err == nil {
		draft = r.Draft
	}
	l.mu.Unlock()
	if err != nil {
		return 0, 0, err
	}
	c, err := Vet(draft)
	if err != nil {
		return 0, 0, err
	}
	l.mu.Lock()
	defer l.mu.Unlock()
	if r.Num == 0 {
		r.Num = l.free()
	}
	r.Version++
	r.Public, r.Updated, r.Hidden = draft, time.Now().UTC(), false
	l.put(r.Num, r.Version, r.Updated, c, draft)
	return r.Num, r.Version, l.save(r)
}

// Hide takes a published course off the list (the admin's: a course that
// should not be there). Rooms already playing it finish.
func (l *Library) Hide(num int) error {
	l.mu.Lock()
	defer l.mu.Unlock()
	for _, r := range l.recs {
		if r.Num == num {
			r.Hidden = true
			delete(l.entries, num)
			delete(l.infos, num)
			delete(l.raw, num)
			return l.save(r)
		}
	}
	return ErrNotFound
}

func (l *Library) save(r *Record) error {
	if l.dir == "" {
		return nil
	}
	b, err := json.Marshal(r)
	if err != nil {
		return err
	}
	tmp := filepath.Join(l.dir, "."+r.ID+".tmp")
	if err := os.WriteFile(tmp, b, 0o644); err != nil {
		return err
	}
	return os.Rename(tmp, filepath.Join(l.dir, r.ID+".json"))
}

// Vet says whether a course can be published: it must pass the course's
// own checks, and a good player must be able to finish every hole.
func Vet(draft []byte) (*course.Course, error) {
	c, err := course.Parse(draft)
	if err != nil {
		return nil, err
	}
	errs := make([]error, len(c.Holes))
	var wg sync.WaitGroup
	for i := range c.Holes {
		wg.Add(1)
		go func() {
			defer wg.Done()
			h := &c.Holes[i]
			done := 0
			for try := uint64(1); try <= 3; try++ {
				if _, ok := bot.PlayHole(h, 3, course.Pt{}, mrand.New(mrand.NewPCG(try, uint64(i))), 2*h.Par+2); ok {
					done++
				}
			}
			if done < 2 {
				errs[i] = fmt.Errorf("hole %d: a good player cannot finish it (is the green reachable?)", i+1)
			}
		}()
	}
	wg.Wait()
	for _, e := range errs {
		if e != nil {
			return nil, e
		}
	}
	return c, nil
}

// Follow keeps l in step with the library served at url (a golfd -web
// elsewhere): its published courses become l's, checked again every
// `every`, until stop closes. The built-in courses stay as they are.
func (l *Library) Follow(url string, every time.Duration, stop <-chan struct{}, logf func(string, ...any)) {
	url = strings.TrimRight(url, "/")
	client := &http.Client{Timeout: 20 * time.Second}
	get := func(path string, into any) error {
		resp, err := client.Get(url + path)
		if err != nil {
			return err
		}
		defer resp.Body.Close()
		if resp.StatusCode != 200 {
			return fmt.Errorf("%s: %s", path, resp.Status)
		}
		b, err := io.ReadAll(io.LimitReader(resp.Body, 4<<20))
		if err != nil {
			return err
		}
		if raw, ok := into.(*[]byte); ok {
			*raw = b
			return nil
		}
		return json.Unmarshal(b, into)
	}
	pull := func() {
		var list []Info
		if err := get("/api/courses", &list); err != nil {
			logf("library %s: %v", url, err)
			return
		}
		seen := map[int]bool{}
		for _, in := range list {
			seen[in.Num] = true
			if in.Num < FirstNum {
				continue
			}
			l.mu.Lock()
			have, ok := l.infos[in.Num]
			l.mu.Unlock()
			// (the time too: a deleted course's number may be another's now)
			if ok && have.Version == in.Version && have.Updated.Equal(in.Updated) {
				continue
			}
			var raw []byte
			if err := get(fmt.Sprintf("/api/courses/%d", in.Num), &raw); err != nil {
				logf("library %s: %v", url, err)
				continue
			}
			c, err := course.Parse(raw)
			if err != nil {
				logf("library %s: course %d: %v", url, in.Num, err)
				continue
			}
			l.mu.Lock()
			l.put(in.Num, in.Version, in.Updated, c, raw)
			l.mu.Unlock()
			logf("library: course %d %q v%d", in.Num, c.Name, in.Version)
		}
		l.mu.Lock()
		for num := range l.infos {
			if num >= FirstNum && !seen[num] {
				delete(l.entries, num)
				delete(l.infos, num)
				delete(l.raw, num)
			}
		}
		l.mu.Unlock()
	}
	pull()
	tk := time.NewTicker(every)
	defer tk.Stop()
	for {
		select {
		case <-stop:
			return
		case <-tk.C:
			pull()
		}
	}
}
