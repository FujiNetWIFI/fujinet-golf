package osi

var (
	black = Cell{Blank, Plain}
	white = Cell{Full, Plain}
	grey  = Cell{Checker, Plain}
	cup   = Cell{'O', Plain}
)

func lit(hue uint8) Cell { return Cell{Full, hue} }
func dim(hue uint8) Cell { return Cell{Blank, hue} }

// Looks are the 630's colours, and the picture with no 630.
var Looks = []Look{
	// the green cyan, the sky black, trees of leaves
	{Name: "night", Color: true, Fill: [3][10]Cell{
		fills(black, dim(Green), lit(Green), lit(Cyan), lit(Yellow), lit(Blue), Cell{0xE8, Green}, Cell{Checker, Green}, Cell{0x95, Yellow}, black),
		fills(black, dim(Green), lit(Green), lit(Cyan), lit(Yellow), lit(Blue), Cell{0xE8, Green}, Cell{Checker, Green}, Cell{0x95, Yellow}, black),
		fills(black, dim(Green), lit(Green), lit(Cyan), lit(Yellow), lit(Blue), Cell{0x0D, Green}, Cell{0x0D, Green}, Cell{0x0D, Green}, black),
	}},
	// no 630
	{Name: "mono", Fill: [3][10]Cell{
		fills(black, black, white, grey, Cell{':', 0}, Cell{0x84, 0}, Cell{0xE8, 0}, Cell{0xE8, 0}, Cell{0x95, 0}, cup),
		fills(black, Cell{'.', 0}, white, black, Cell{':', 0}, Cell{0x84, 0}, Cell{0xE8, 0}, Cell{0xE8, 0}, Cell{0x95, 0}, grey),
		fills(black, black, white, grey, Cell{':', 0}, Cell{0x84, 0}, Cell{0x0D, 0}, Cell{0x0D, 0}, Cell{0x0D, 0}, cup),
	}},
}

// LookNamed finds a look (nil: none).
func LookNamed(name string) *Look {
	for idx := range Looks {
		if Looks[idx].Name == name {
			return &Looks[idx]
		}
	}
	return nil
}
