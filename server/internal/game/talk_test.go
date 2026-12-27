package game

import (
	"strings"
	"testing"

	"fujigolf/internal/proto"
)

// TestTalkFits: every line there is, with the longest names and numbers,
// has a form for every width a client may have, and uses only letters every
// machine's font has.
func TestTalkFits(t *testing.T) {
	const long, other = "MULLIGAN", "WWWWWWWW"
	var all [][]string
	for _, yards := range []int{1, 88, 288, 640} {
		all = append(all, sayHole(18, 5, yards))
		for lie := 0; lie < proto.NLies; lie++ {
			for msg := 0; msg < proto.NMessages; msg++ {
				for k := 0; k < 4; k++ {
					all = append(all, sayShot(long, msg, lie, k&1 != 0, k&2 != 0, yards, yards))
				}
			}
		}
	}
	for msg := 0; msg < proto.NMessages; msg++ {
		all = append(all, sayIn(long, 18, 12, 8, msg), sayIn(long, 1, 1, -4, msg), sayIn(long, 9, 4, 0, msg))
	}
	for d := -4; d < 4; d++ {
		if f := sayPutt(long, d, 188); f != nil {
			all = append(all, f)
		}
	}
	names := []string{long, other, long, other, long, other, long, other}
	for n := 1; n <= len(names); n++ {
		for _, at := range []int{-18, 0, 99} {
			for _, by := range []int{0, 1, 88} {
				all = append(all, sayLead(names[:n], at, by, false), sayLead(names[:n], at, by, true))
			}
		}
		all = append(all, SayWatching(names[:n], n), SayWatching(names[:n], 250))
	}
	all = append(all, SayWatching(nil, 250), sayJoin(long), sayWatch(long))
	for _, forms := range all {
		for i, f := range forms {
			if i > 0 && len(f) > len(forms[i-1]) {
				t.Errorf("%q is longer than the form before it, %q", f, forms[i-1])
			}
			if s := strings.Trim(f, "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 ,.:'+-"); s != "" {
				t.Errorf("%q has %q", f, s)
			}
		}
		for w := proto.TextMin; w <= proto.TextMax; w++ {
			if got := Fit(forms, w); got == "" || len(got) > w {
				t.Errorf("nothing of %q fits %d letters (%q)", forms, w, got)
			}
		}
	}
	t.Logf("%d lines", len(all))
}
