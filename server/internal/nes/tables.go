package nes

// What the client has of all this: its sprites' tiles, and where each thing
// finds its own among them.
type Tables struct {
	Tiles           [][Tile][Tile]uint8
	Ball, Shade     int // three each
	AimTile, Mark   int
	Pole            int
	PinTop, PinNext []uint8   // by the pin's length: its last sprite, and the one under that
	GaugeTile       []uint8   // twelve sprites from the top, by how many of their rows are filled (0 to 8); four under the line
	Golfer          [][]Part  // by pose
	GolferTile      [][]uint8 // the same parts' tiles
}

func MakeTables() *Tables {
	tab := &Tables{Tiles: make([][Tile][Tile]uint8, 1)}
	seen := map[[Tile][Tile]uint8]int{}
	tile := func(art [Tile][Tile]uint8) int {
		if idx, ok := seen[art]; ok {
			return idx
		}
		seen[art] = len(tab.Tiles)
		tab.Tiles = append(tab.Tiles, art)
		return seen[art]
	}
	run := func(art func(int) [Tile][Tile]uint8) int {
		first := len(tab.Tiles)
		for size := 1; size <= 3; size++ {
			tab.Tiles = append(tab.Tiles, art(size))
		}
		return first
	}
	tab.Ball, tab.Shade = run(ballArt), run(shadeArt)
	tab.AimTile, tab.Mark = tile(aimArt), tile(markArt)
	tab.PinTop, tab.PinNext = make([]uint8, PinMax+1), make([]uint8, PinMax+1)
	tab.Pole = tile(pinArt(PinMax)[0])
	for high := 1; high <= PinMax; high++ {
		parts := pinArt(high)
		tab.PinTop[high] = uint8(tile(parts[len(parts)-1]))
		if len(parts) > 1 {
			tab.PinNext[high] = uint8(tile(parts[len(parts)-2]))
		}
	}
	for up := GaugeMax; up > 0; up -= Tile {
		for rows := 0; rows <= Tile; rows++ {
			art, _ := gaugeArt(up, up-Tile+rows)
			tab.GaugeTile = append(tab.GaugeTile, uint8(tile(art)))
		}
	}
	for up := 0; up >= -GaugeLow; up -= Tile {
		art, _ := gaugeArt(up, 0)
		tab.GaugeTile = append(tab.GaugeTile, uint8(tile(art)))
	}
	for pose := 0; pose < GolferPoses; pose++ {
		var tiles []uint8
		parts := Parts(pose)
		for _, part := range parts {
			tiles = append(tiles, uint8(tile(part.Art)))
		}
		tab.Golfer, tab.GolferTile = append(tab.Golfer, parts), append(tab.GolferTile, tiles)
	}
	return tab
}

// Planes is a tile as the picture chip has it.
func Planes(art [Tile][Tile]uint8) (data [16]byte) {
	for line := range art {
		for _, ink := range art[line] {
			data[line] = data[line]<<1 | ink&1
			data[line+Tile] = data[line+Tile]<<1 | ink>>1
		}
	}
	return
}
