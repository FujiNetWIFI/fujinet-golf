package bot

import (
	"math/rand/v2"
	"testing"

	"fujigolf/courses"
	"fujigolf/internal/course"
)

func load(t testing.TB, name string) *course.Course {
	b, err := courses.FS.ReadFile(name + ".json")
	if err != nil {
		t.Fatal(err)
	}
	c, err := course.Parse(b)
	if err != nil {
		t.Fatal(err)
	}
	return c
}

// TestTiersImprove: every tier finishes every hole of both courses, and a
// better tier scores lower.
func TestTiersImprove(t *testing.T) {
	for _, name := range []string{"sio-springs", "cartridge-creek"} {
		c := load(t, name)
		var totals []float64
		for tier := range Tiers {
			r := rand.New(rand.NewPCG(uint64(tier)+1, 99))
			sum, rounds, worst := 0, 2, 0
			if testing.Short() {
				rounds = 1
			}
			for round := 0; round < rounds; round++ {
				for hi := range c.Holes {
					h := &c.Holes[hi]
					n, ok := PlayHole(h, tier, course.Pt{X: 2, Y: -1}, r, 2*h.Par+4)
					if !ok {
						t.Errorf("%s hole %d: a %s gave up after %d strokes", name, hi+1, Tiers[tier].Name, n)
					}
					sum += n
					worst = max(worst, n-h.Par)
				}
			}
			avg := float64(sum) / float64(rounds)
			totals = append(totals, avg)
			t.Logf("%s (par %d): %-10s averages %.1f, worst hole +%d", name, c.Par(), Tiers[tier].Name, avg, worst)
		}
		for i := 1; i < len(totals); i++ {
			if totals[i] >= totals[i-1] {
				t.Errorf("%s: %s scores %.1f, %s %.1f", name, Tiers[i].Name, totals[i], Tiers[i-1].Name, totals[i-1])
			}
		}
		if best := totals[len(totals)-1]; best > float64(c.Par())+2 {
			t.Errorf("%s: the best tier averages %.1f on a par %d", name, best, c.Par())
		}
	}
}

func BenchmarkPlan(b *testing.B) {
	c := load(b, "sio-springs")
	h := &c.Holes[1]
	for i := 0; i < b.N; i++ {
		Plan(h, h.Tee, 0, course.Pt{}, 2)
	}
}
