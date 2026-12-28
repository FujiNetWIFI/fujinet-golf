package library

import (
	"encoding/json"
	"net/http"
	"net/http/httptest"
	"os"
	"path/filepath"
	"strings"
	"testing"
	"time"

	"fujigolf/courses"
)

func publish(t *testing.T, lib *Library, name string) (id string, num int) {
	t.Helper()
	raw, _ := courses.FS.ReadFile("cartridge-creek.json")
	id, key, err := lib.Create([]byte(strings.Replace(string(raw), "CARTRIDGE CREEK", name, 1)))
	if err != nil {
		t.Fatal(err)
	}
	num, _, err = lib.Publish(id, key)
	if err != nil {
		t.Fatal(err)
	}
	return id, num
}

// TestNumbers: a deleted course's number is the next one given, a gap
// before the end; a hidden course keeps its own.
func TestNumbers(t *testing.T) {
	dir := t.TempDir()
	lib, err := Open(dir)
	if err != nil {
		t.Fatal(err)
	}
	var ids []string
	for want, name := range []string{"ONE", "TWO", "THREE"} {
		id, num := publish(t, lib, name)
		if num != FirstNum+want {
			t.Fatalf("%s is %d", name, num)
		}
		ids = append(ids, id)
	}
	if err := lib.Hide(FirstNum); err != nil {
		t.Fatal(err)
	}
	if err := os.Remove(filepath.Join(dir, ids[1]+".json")); err != nil {
		t.Fatal(err)
	}
	if lib, err = Open(dir); err != nil {
		t.Fatal(err)
	}
	if _, num := publish(t, lib, "FOUR"); num != FirstNum+1 {
		t.Errorf("after 101 was deleted: %d", num)
	}
	if _, num := publish(t, lib, "FIVE"); num != FirstNum+3 {
		t.Errorf("and the one after: %d", num)
	}
}

// TestFollowReused: a game server takes the new course when a number was
// deleted and given again between two looks, though both are version 1.
func TestFollowReused(t *testing.T) {
	raw, _ := courses.FS.ReadFile("cartridge-creek.json")
	names := []string{"OLD LINKS", "NEW LINKS"}
	looks := 0
	srv := httptest.NewServer(http.HandlerFunc(func(w http.ResponseWriter, req *http.Request) {
		if req.URL.Path == "/api/courses" {
			looks++
			json.NewEncoder(w).Encode([]Info{{Num: FirstNum, Version: 1, Updated: time.Unix(int64(min(looks, 2)), 0)}})
			return
		}
		w.Write([]byte(strings.Replace(string(raw), "CARTRIDGE CREEK", names[min(looks, 2)-1], 1)))
	}))
	defer srv.Close()
	lib, _ := Open("")
	stop := make(chan struct{})
	defer close(stop)
	go lib.Follow(srv.URL, 20*time.Millisecond, stop, t.Logf)
	for end := time.Now().Add(5 * time.Second); time.Now().Before(end); time.Sleep(10 * time.Millisecond) {
		if got := lib.Course(FirstNum); got != nil && got.Name == "NEW LINKS" {
			return
		}
	}
	t.Error("the old course is still played")
}
