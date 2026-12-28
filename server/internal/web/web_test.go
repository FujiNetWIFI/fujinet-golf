package web

import (
	"bytes"
	"encoding/json"
	"fmt"
	"image/png"
	"io"
	"net/http"
	"net/http/httptest"
	"regexp"
	"strings"
	"testing"

	"fujigolf/courses"
	"fujigolf/internal/library"
	"fujigolf/internal/look"
	"fujigolf/internal/project"
)

type site struct {
	t   *testing.T
	srv *httptest.Server
}

func (s *site) do(method, path string, body []byte) (int, []byte) {
	s.t.Helper()
	req, _ := http.NewRequest(method, s.srv.URL+path, bytes.NewReader(body))
	resp, err := http.DefaultClient.Do(req)
	if err != nil {
		s.t.Fatal(err)
	}
	defer resp.Body.Close()
	b, _ := io.ReadAll(resp.Body)
	return resp.StatusCode, b
}

// keyed is do with the course's key in the header, as the editor sends it.
func (s *site) keyed(method, path, key string, body []byte) int {
	s.t.Helper()
	req, _ := http.NewRequest(method, s.srv.URL+path, bytes.NewReader(body))
	req.Header.Set("X-Golf-Key", key)
	resp, err := http.DefaultClient.Do(req)
	if err != nil {
		s.t.Fatal(err)
	}
	resp.Body.Close()
	return resp.StatusCode
}

func (s *site) json(method, path string, body []byte, want int) map[string]any {
	s.t.Helper()
	code, b := s.do(method, path, body)
	if code != want {
		s.t.Fatalf("%s %s: %d %s", method, path, code, b)
	}
	var m map[string]any
	json.Unmarshal(b, &m)
	return m
}

// TestLibraryOverHTTP: the editor's whole path: a draft, a save, a check, a
// preview, publishing, and the list; a wrong key opens nothing; the courses
// survive a restart.
func TestLibraryOverHTTP(t *testing.T) {
	dir := t.TempDir()
	lib, err := library.Open(dir)
	if err != nil {
		t.Fatal(err)
	}
	s := &site{t, httptest.NewServer(Handler(lib))}
	defer s.srv.Close()

	if code, b := s.do("GET", "/", nil); code != 200 || !strings.Contains(string(b), "course editor") {
		t.Fatalf("the editor: %d", code)
	}
	if code, b := s.do("GET", "/editor.js", nil); code != 200 || len(b) < 5000 {
		t.Fatalf("editor.js: %d, %d bytes", code, len(b))
	}
	var list []library.Info
	_, b := s.do("GET", "/api/courses", nil)
	if json.Unmarshal(b, &list); len(list) != 2 || list[0].Name != "SIO SPRINGS" || list[0].Holes != 18 || list[0].Par != 72 {
		t.Fatalf("list: %s", b)
	}
	if code, b := s.do("GET", "/api/presets", nil); code != 200 || !strings.Contains(string(b), `"atari"`) {
		t.Fatalf("presets: %d %s", code, b)
	}

	// a course of our own: the built-in nine with another name
	raw, _ := courses.FS.ReadFile("cartridge-creek.json")
	mine := bytes.Replace(raw, []byte("CARTRIDGE CREEK"), []byte("TEST LINKS"), 1)
	d := s.json("POST", "/api/drafts", mine, 200)
	id, key := d["id"].(string), d["key"].(string)
	if len(id) != 12 || len(key) != 24 {
		t.Fatalf("id %q key %q", id, key)
	}
	s.json("GET", "/api/drafts/"+id+"?key=wrong", nil, 403)
	s.json("PUT", "/api/drafts/"+id+"?key=wrong", mine, 403)
	s.json("POST", "/api/drafts/"+id+"/publish?key=wrong", nil, 403)
	s.json("GET", "/api/drafts/nosuch?key="+key, nil, 404)
	if got := s.json("GET", "/api/drafts/"+id+"?key="+key, nil, 200); got["num"].(float64) != 0 {
		t.Fatalf("draft: %v", got["num"])
	}
	s.json("PUT", "/api/drafts/"+id+"?key="+key, mine, 200)
	s.json("PUT", "/api/drafts/"+id+"?key="+key, []byte("not json"), 400)
	// the key in a header, the editor's way (and a wrong one there opens nothing,
	// whatever the address says)
	if c := s.keyed("GET", "/api/drafts/"+id, key, nil); c != 200 {
		t.Fatalf("key in the header: %d", c)
	}
	if c := s.keyed("PUT", "/api/drafts/"+id, key, mine); c != 200 {
		t.Fatalf("save, key in the header: %d", c)
	}
	if c := s.keyed("GET", "/api/drafts/"+id+"?key="+key, "wrong", nil); c != 403 {
		t.Fatalf("a wrong key in the header: %d", c)
	}
	if c, _ := s.do("GET", "/api/drafts/"+id, nil); c != 403 {
		t.Fatalf("no key: %d", c)
	}

	if got := s.json("POST", "/api/check", mine, 200); got["ok"] != true || got["par"].(float64) != 35 {
		t.Fatalf("check: %v", got)
	}
	broken := bytes.Replace(mine, []byte(`"par":4`), []byte(`"par":9`), 1)
	if got := s.json("POST", "/api/check", broken, 200); got["ok"] != false || !strings.Contains(got["error"].(string), "par") {
		t.Fatalf("check of a broken course: %v", got)
	}

	// previews: every kind, as two machines
	var c struct {
		Holes []json.RawMessage `json:"holes"`
	}
	json.Unmarshal(mine, &c)
	for _, as := range []string{"atari", "intv"} {
		for _, kind := range []string{"view", "putt", "map"} {
			req, _ := json.Marshal(map[string]any{"hole": c.Holes[2], "as": as, "kind": kind})
			code, b := s.do("POST", "/api/preview", req)
			if code != 200 {
				t.Fatalf("preview %s %s: %d %s", as, kind, code, b)
			}
			img, err := png.Decode(bytes.NewReader(b))
			if err != nil || img.Bounds().Dx() < 300 {
				t.Fatalf("preview %s %s: %v", as, kind, err)
			}
		}
	}
	req, _ := json.Marshal(map[string]any{"hole": c.Holes[0], "as": "nothing"})
	s.json("POST", "/api/preview", req, 400)
	req, _ = json.Marshal(map[string]any{"hole": map[string]any{"w": 1e9, "l": 100}, "as": "atari"})
	s.json("POST", "/api/preview", req, 400)

	// publish: it gets number 100, and the list has it
	p := s.json("POST", "/api/drafts/"+id+"/publish?key="+key, nil, 200)
	if p["num"].(float64) != library.FirstNum || p["version"].(float64) != 1 {
		t.Fatalf("published as %v", p)
	}
	_, b = s.do("GET", "/api/courses", nil)
	if json.Unmarshal(b, &list); len(list) != 3 || list[2].Name != "TEST LINKS" || list[2].Num != library.FirstNum {
		t.Fatalf("list after publishing: %s", b)
	}
	if code, b := s.do("GET", "/api/courses/100", nil); code != 200 || !bytes.Contains(b, []byte("TEST LINKS")) {
		t.Fatalf("course 100: %d", code)
	}
	if lib.Course(library.FirstNum) == nil {
		t.Fatal("the rooms cannot play course 100")
	}
	// a broken draft is not published; the published version stays
	s.json("PUT", "/api/drafts/"+id+"?key="+key, broken, 200)
	s.json("POST", "/api/drafts/"+id+"/publish?key="+key, nil, 400)
	if e := lib.Course(library.FirstNum); e == nil || e.Name != "TEST LINKS" {
		t.Fatal("a failed publish took the course away")
	}

	// a restart finds it again, and the next number is free
	again, err := library.Open(dir)
	if err != nil {
		t.Fatal(err)
	}
	if e := again.Course(library.FirstNum); e == nil || e.Name != "TEST LINKS" || len(again.List()) != 3 {
		t.Fatal("the course did not survive a restart")
	}
	id2, key2, err := again.Create(mine)
	if err != nil {
		t.Fatal(err)
	}
	if num, _, err := again.Publish(id2, key2); err != nil || num != library.FirstNum+1 {
		t.Fatalf("the second course: %d %v", num, err)
	}
	if err := again.Hide(library.FirstNum); err != nil || again.Course(library.FirstNum) != nil || len(again.List()) != 3 {
		t.Fatalf("hiding course 100: %v", err)
	}
}

// TestLimits: someone hammering the server is told to slow down.
func TestLimits(t *testing.T) {
	lib, _ := library.Open("")
	s := &site{t, httptest.NewServer(Handler(lib))}
	defer s.srv.Close()
	raw, _ := courses.FS.ReadFile("cartridge-creek.json")
	slowed := 0
	for i := 0; i < 30; i++ {
		if code, _ := s.do("POST", "/api/drafts", raw); code == 429 {
			slowed++
		}
	}
	if slowed < 10 {
		t.Errorf("30 drafts at once: %d refused", slowed)
	}
	if code, _ := s.do("POST", "/api/drafts", bytes.Repeat([]byte("x"), library.MaxDraft+5000)); code != 413 && code != 429 {
		t.Errorf("a huge draft: %d", code)
	}
}

// TestViewer: the course viewer and what it loads are served, also below
// another path (a proxy's), where every address in them must be relative.
func TestViewer(t *testing.T) {
	lib, _ := library.Open("")
	mux := http.NewServeMux()
	mux.Handle("/golf/", http.StripPrefix("/golf", Handler(lib)))
	here := &site{t, httptest.NewServer(mux)}
	defer here.srv.Close()
	for _, name := range []string{"view.html", "view.css", "view.js", "hole.js", "editor.js", "api/courses", "api/presets"} {
		if code, _ := here.do("GET", "/golf/"+name, nil); code != 200 {
			t.Errorf("%s: %d", name, code)
		}
	}
	rooted := regexp.MustCompile(`(?:href|src)="/|["'` + "`" + `]/?/api/|["'` + "`" + `]/golf`)
	for _, name := range []string{"", "view.html", "view.js", "editor.js"} {
		_, text := here.do("GET", "/golf/"+name, nil)
		if found := rooted.Find(text); found != nil {
			t.Errorf("%q has an address that is not relative: %s", name, found)
		}
	}
}

// TestInstallable: the pages name the manifest, and every icon it and they
// name is there, of the size it says.
func TestInstallable(t *testing.T) {
	lib, _ := library.Open("")
	mux := http.NewServeMux()
	mux.Handle("/golf/", http.StripPrefix("/golf", Handler(lib)))
	here := &site{t, httptest.NewServer(mux)}
	defer here.srv.Close()
	resp, err := http.Get(here.srv.URL + "/golf/manifest.webmanifest")
	if err != nil {
		t.Fatal(err)
	}
	defer resp.Body.Close()
	if kind := resp.Header.Get("Content-Type"); resp.StatusCode != 200 || kind != "application/manifest+json" {
		t.Errorf("manifest: %d, %s", resp.StatusCode, kind)
	}
	var man struct {
		Name    string `json:"name"`
		Start   string `json:"start_url"`
		Scope   string `json:"scope"`
		Display string `json:"display"`
		Icons   []struct{ Src, Sizes, Type, Purpose string }
	}
	if err := json.NewDecoder(resp.Body).Decode(&man); err != nil {
		t.Fatal(err)
	}
	if man.Name == "" || man.Start != "./" || man.Scope != "./" || man.Display != "standalone" {
		t.Errorf("manifest: %+v", man)
	}
	size := func(name string) string {
		code, b := here.do("GET", "/golf/"+name, nil)
		if code != 200 {
			t.Errorf("%s: %d", name, code)
			return ""
		}
		if strings.HasSuffix(name, ".svg") {
			return "any"
		}
		img, err := png.DecodeConfig(bytes.NewReader(b))
		if err != nil {
			t.Errorf("%s: %v", name, err)
		}
		return fmt.Sprintf("%dx%d", img.Width, img.Height)
	}
	have := map[string]bool{}
	for _, icon := range man.Icons {
		if got := size(icon.Src); got != icon.Sizes {
			t.Errorf("%s is %s, not %s", icon.Src, got, icon.Sizes)
		}
		have[icon.Sizes+icon.Purpose] = true
	}
	for _, want := range []string{"192x192", "512x512", "512x512maskable"} {
		if !have[want] {
			t.Errorf("no icon of %s", want)
		}
	}
	if got := size("icon-apple.png"); got != "180x180" {
		t.Errorf("icon-apple.png is %s", got)
	}
	for _, page := range []string{"", "view.html", "preview.html"} {
		_, text := here.do("GET", "/golf/"+page, nil)
		for _, link := range []string{`rel="manifest" href="manifest.webmanifest"`, `rel="icon" href="icon.svg"`, `rel="apple-touch-icon" href="icon-apple.png"`} {
			if !bytes.Contains(text, []byte(link)) {
				t.Errorf("%q does not have %s", page, link)
			}
		}
	}
}

// TestEveryMachine: each machine has a name of its own and draws the
// golfer's eye, turned too, and no two machines' pictures are the same
// (one that fell back to another's look would be).
func TestEveryMachine(t *testing.T) {
	raw, _ := courses.FS.ReadFile("sio-springs.json")
	var crs struct {
		Holes []json.RawMessage `json:"holes"`
	}
	if err := json.Unmarshal(raw, &crs); err != nil {
		t.Fatal(err)
	}
	ready := map[string]bool{}
	labels, seen := map[string]string{}, map[string]string{}
	for _, one := range presets() {
		ready[one.Name] = true
		if one.Label == "" || labels[one.Label] != "" {
			t.Errorf("%s: label %q (also %q)", one.Name, one.Label, labels[one.Label])
		}
		labels[one.Label] = one.Name
		var last []byte
		for _, turn := range []int{0, 30} {
			req, _ := json.Marshal(map[string]any{"hole": crs.Holes[0], "as": one.Name, "kind": "view", "at": []float64{82, 200}, "turn": turn})
			pic, err := preview(req)
			if err != nil {
				t.Fatalf("%s: %v", one.Name, err)
			}
			if bytes.Equal(pic, last) {
				t.Errorf("%s: turning changed nothing", one.Name)
			}
			if same := seen[string(pic)]; same != "" {
				t.Errorf("%s draws what %s draws", one.Name, same)
			}
			last, seen[string(pic)] = pic, one.Name
		}
	}
	for name := range project.Presets {
		if !ready[name] && name != "o2pal" && !look.H19(name) && !strings.HasPrefix(name, "osi") {
			t.Errorf("%s is not offered", name)
		} else if !ready[name] && name != "o2pal" {
			t.Logf("%s: not drawn here, no character ROM", name)
		}
	}
}
