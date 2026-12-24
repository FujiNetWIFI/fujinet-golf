package web

import (
	"bytes"
	"encoding/json"
	"image/png"
	"io"
	"net/http"
	"net/http/httptest"
	"strings"
	"testing"

	"fujigolf/courses"
	"fujigolf/internal/library"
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
