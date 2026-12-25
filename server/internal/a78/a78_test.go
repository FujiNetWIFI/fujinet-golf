package a78

import "testing"

import "fujigolf/internal/proto"

// TestWrites: an interrupt between two zones has few enough colors to change.
func TestWrites(t *testing.T) {
	for _, kind := range []int{proto.SkView, proto.SkPutt, proto.SkMap} {
		pal := Palette(kind)
		for zone := 1; zone < Zones; zone++ {
			num := 0
			for ink := range pal[zone] {
				if pal[zone][ink] != pal[zone-1][ink] {
					num++
				}
			}
			if num > Writes {
				t.Errorf("picture %d: %d colors change at zone %d", kind, num, zone)
			}
		}
	}
}
