package a78

import (
	"fmt"
	"strings"

	"fujigolf/internal/proto"
)

// Late says, a line each, which colors the first line of a zone may still
// have of the zone above: the interrupt that changes them came a line late
// (tools/a78sim's checks): the zone, the color it should be, the one above.
func Late(pal bool) string {
	inc := &strings.Builder{}
	colors := Palette(proto.SkView)
	for _, chg := range Changes() {
		fmt.Fprintln(inc, chg.Zone, Hue(colors[chg.Zone][chg.Ink], pal), Hue(colors[chg.Zone-1][chg.Ink], pal))
	}
	return inc.String()
}
