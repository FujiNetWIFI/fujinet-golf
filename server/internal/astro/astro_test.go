package astro

import (
	"testing"

	"fujigolf/internal/proto"
)

// TestLook: no two classes share a colour, nor any class one with what the
// client draws itself.
func TestLook(t *testing.T) {
	names := []string{"sky", "rough", "fairway", "green", "sand", "water", "leaf", "dark", "trunk", "cup"}
	for _, lk := range []*Look{Client} {
		for class := uint8(0); class < proto.NClasses; class++ {
			total := 0.0
			line := ""
			for step, colour := range lk.Ramp[class] {
				total += Diff(ToLab(Target(class, step)), paletteLab[colour])
				line += " " + string("0123456789ABCDEF"[colour>>4]) + string("0123456789ABCDEF"[colour&15])
			}
			t.Logf("%-6s %-8s%s  mean diff %.1f, %d shades", lk.Name, names[class], line, total/Steps, len(lk.Shades(class)))
		}
	}
	seen := map[uint8]string{White: "white", Client.Flag: "the flag"}
	for seat, colour := range Client.Seat {
		if was, ok := seen[colour]; ok {
			t.Errorf("seat %d has %s's colour %02X", seat, was, colour)
		}
		seen[colour] = "a seat"
	}
	for class := uint8(0); class < proto.NClasses; class++ {
		for _, colour := range Client.Shades(class) {
			if was, ok := seen[colour]; ok && was != names[class] {
				t.Errorf("%s has %s's colour %02X", names[class], was, colour)
			}
			seen[colour] = names[class]
		}
	}
}
