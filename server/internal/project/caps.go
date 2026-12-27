// Package project turns the world into what one client can show: the
// camera, the picture of classes fitted to the client's display family, the
// SCENE bytes it is sent, and a shot's SCRIPT in its pixels and frames.
package project

import (
	"errors"
	"fmt"

	"fujigolf/internal/o2"
	"fujigolf/internal/proto"
)

// Caps is what a client said it is (HELLO).
type Caps struct {
	W, H       int // the picture, pixels
	Par        int // pixel aspect, width/height in 64ths
	Hz         int
	Family     int
	P1, P2, P3 int
	Fg         int // FamCard: classes that may be a card's foreground (0: any)
	Fg2        int // FamPal: the second palette half's classes (Fg: the first's); FamCard: see Paper
	Buf        int // a script segment, bytes
	Flags      int
	Plat       int
	Text       int // letters in its row of commentary (0: it shows none)
}

// Paper is the classes that may be a card's background, when only some may
// (0: any). A card is then a class of Fg on a class of Fg2 and nothing
// else, and the classes of each mask look alike to the client: the H19's
// block characters, white on black. It rides the long HELLO, as a palette
// family's second half does.
func (c Caps) Paper() int {
	if c.Family == proto.FamCard {
		return c.Fg2
	}
	return 0
}

func (c Caps) Plain() bool { return c.Flags&proto.CapPlain != 0 }
func (c Caps) Edge() bool  { return c.Flags&proto.CapEdge != 0 }
func (c Caps) Exact() bool { return c.Flags&proto.CapExact != 0 }

// Key names the client's shape: clients with the same key get the same
// bytes.
func (c Caps) Key() string {
	return fmt.Sprintf("%dx%d/%d/%d/f%d.%d.%d.%d.%x.%x/b%d/%x", c.W, c.H, c.Par, c.Hz, c.Family, c.P1, c.P2, c.P3, c.Fg, c.Fg2, c.Buf, c.Flags)
}

// Inks, Gap and Bands are FamLine's numbers (and FamSplit's, whose Writes
// and Rest are fitsplit.go's); CellW and CellH FamCell's and FamCard's (and
// FamPal's); Cards FamCard's budget.
func (c Caps) Inks() int  { return c.P1 }
func (c Caps) Gap() int   { return max(1, c.P2) }
func (c Caps) Bands() int { return c.P3 }
func (c Caps) CellW() int { return c.P1 }
func (c Caps) CellH() int { return c.P2 }
func (c Caps) Cards() int { return c.P3 }

// HelloLen is how long this client's HELLO is.
func (c Caps) HelloLen() int {
	if c.Text != 0 {
		return proto.HelloLenTxt
	}
	if c.Family == proto.FamPal || (c.Family == proto.FamCard && c.Fg2 != 0) || (c.Family == proto.FamSplit && c.Fg2 != 0) {
		return proto.HelloLenPal
	}
	return proto.HelloLen
}

// Hello is the caps as HELLO bytes 18-32 (the fixed part of a HELLO after
// the room and the name), and a FamPal client's two more where p has room.
func (c Caps) Hello(p []byte) {
	if len(p) >= proto.HelloLenTxt {
		p[proto.HText] = byte(c.Text)
	}
	if len(p) >= proto.HelloLenPal {
		p[proto.HFg2], p[proto.HFg2+1] = byte(c.Fg2), byte(c.Fg2>>8)
	}
	p[proto.HW], p[proto.HW+1] = byte(c.W), byte(c.W>>8)
	p[proto.HH] = byte(c.H)
	p[proto.HPar] = byte(c.Par)
	p[proto.HHz] = byte(c.Hz)
	p[proto.HFamily] = byte(c.Family)
	p[proto.HP1], p[proto.HP2], p[proto.HP3] = byte(c.P1), byte(c.P2), byte(c.P3)
	p[proto.HFg], p[proto.HFg+1] = byte(c.Fg), byte(c.Fg>>8)
	p[proto.HBuf], p[proto.HBuf+1] = byte(c.Buf), byte(c.Buf>>8)
	p[proto.HCaps] = byte(c.Flags)
	p[proto.HPlat] = byte(c.Plat)
}

// ParseHello reads a HELLO's caps and checks them.
func ParseHello(p []byte) (Caps, error) {
	if len(p) < proto.HelloLen {
		return Caps{}, errors.New("short hello")
	}
	c := Caps{
		W:      int(p[proto.HW]) | int(p[proto.HW+1])<<8,
		H:      int(p[proto.HH]),
		Par:    int(p[proto.HPar]),
		Hz:     int(p[proto.HHz]),
		Family: int(p[proto.HFamily]),
		P1:     int(p[proto.HP1]),
		P2:     int(p[proto.HP2]),
		P3:     int(p[proto.HP3]),
		Fg:     int(p[proto.HFg]) | int(p[proto.HFg+1])<<8,
		Buf:    int(p[proto.HBuf]) | int(p[proto.HBuf+1])<<8,
		Flags:  int(p[proto.HCaps]),
		Plat:   int(p[proto.HPlat]),
	}
	if len(p) >= proto.HelloLenPal {
		c.Fg2 = int(p[proto.HFg2]) | int(p[proto.HFg2+1])<<8
	}
	if len(p) >= proto.HelloLenTxt && p[proto.HText] >= proto.TextMin {
		c.Text = min(int(p[proto.HText]), proto.TextMax)
	}
	return c, c.Check()
}

// Check says what is wrong with the caps, or nil.
func (c Caps) Check() error {
	switch {
	case c.W < proto.MinW || c.W > proto.MaxW || c.H < proto.MinH || c.H > proto.MaxH:
		return fmt.Errorf("picture %dx%d", c.W, c.H)
	case c.Par < 16 || c.Par > 255:
		return fmt.Errorf("pixel aspect %d/64", c.Par)
	case c.Hz != 50 && c.Hz != 60:
		return fmt.Errorf("frame rate %d", c.Hz)
	case c.Buf < 64:
		return fmt.Errorf("script buffer %d", c.Buf)
	}
	switch c.Family {
	case proto.FamFree:
	case proto.FamLine:
		if c.P1 < 2 || c.P1 > 8 || c.P3 < 1 {
			return fmt.Errorf("line family: %d inks, %d bands", c.P1, c.P3)
		}
	case proto.FamCell, proto.FamCard:
		narrow := 2
		if c.Family == proto.FamCard {
			narrow = 1 // (the Challenger 1P's 48 columns: a column of eight)
		}
		if c.P1 < narrow || c.P1 > 8 || c.P2 < 1 || c.P2 > 16 || c.W%c.P1 != 0 || c.H%c.P2 != 0 {
			return fmt.Errorf("cells of %dx%d in %dx%d", c.P1, c.P2, c.W, c.H)
		}
		if c.Family == proto.FamCard && (c.P3 < 4 || c.P1*c.P2 > 64 || c.W/c.P1*(c.H/c.P2) > 4096) {
			return fmt.Errorf("card family: %d cards of %dx%d", c.P3, c.P1, c.P2)
		}
	case proto.FamPal:
		if c.P1 < 2 || c.P1 > 8 || c.P2 < 1 || c.P2 > 16 || c.W%c.P1 != 0 || c.H%c.P2 != 0 {
			return fmt.Errorf("cells of %dx%d in %dx%d", c.P1, c.P2, c.W, c.H)
		}
		if all := 1<<proto.NClasses - 1; c.Fg&all == 0 || c.Fg2&all == 0 {
			return fmt.Errorf("palette family: halves %x and %x", c.Fg, c.Fg2)
		}
	case proto.FamSplit:
		if c.P1 < 2 || c.P1 > 4 || c.P3 < 3 || c.W%proto.SplitGrid != 0 || c.W/proto.SplitGrid > 63 ||
			c.Writes() < 2 || c.Writes() > proto.MaxWrites || c.Rest() < 1 || c.Rest() > 8 {
			return fmt.Errorf("split family: %d inks, %d bands, %d writes, %d rows of rest, %d wide", c.P1, c.P3, c.Writes(), c.Rest(), c.W)
		}
	case proto.FamVdc:
		if c.W != o2.PicW || c.H != o2.PicH || c.P1 > 12 || c.Fg > 12 || c.P2 > o2.MaxQuads || c.P3 < 2 || c.P3 > 15 {
			return fmt.Errorf("8244 family: %d and %d characters, %d quads, %d bands in %dx%d", c.P1, c.Fg, c.P2, c.P3, c.W, c.H)
		}
	case proto.FamTile:
		if c.P1 < 8 || c.P1 > 32 || c.P2 < 8 || c.P2 > 32 || c.P3 < 1 || c.P3 > 4 || c.W%c.P1 != 0 || c.H%c.P2 != 0 || c.W/c.P1*(c.H/c.P2) > 1024 {
			return fmt.Errorf("tile family: %d palettes, blocks of %dx%d in %dx%d", c.P3, c.P1, c.P2, c.W, c.H)
		}
	default:
		return fmt.Errorf("display family %d", c.Family)
	}
	return nil
}

// Presets are the shapes the tools and tests know by name. The Atari's is
// its client's; the rest stand in for ports to come.
var Presets = map[string]Caps{
	// ANTIC mode E: 160 wide, four inks a row, changed by display list
	// interrupts no closer than three rows apart (the 800's serial IRQ needs
	// the time between them; the 5200 asks for two)
	"atari": {W: 160, H: 136, Par: 109, Hz: 60, Family: proto.FamLine, P1: 4, P2: 3, P3: 40, Buf: 512, Flags: proto.CapExact, Plat: proto.PlatAtari},
	// one bit a pixel, square pixels: every class a dither pattern
	"mono": {W: 280, H: 160, Par: 58, Hz: 60, Family: proto.FamFree, Buf: 512},
	// TRS-80 Model I block graphics: 128x48, one bit
	"blocks": {W: 128, H: 36, Par: 34, Hz: 60, Family: proto.FamFree, Buf: 256, Flags: proto.CapPlain},
	// TMS9918A Graphics II (Coleco Adam, ColecoVision): two of its fifteen
	// colours in each 8x1 cell; 17 of the screen's 24 rows are the picture
	"tms": {W: 256, H: 136, Par: 73, Hz: 60, Family: proto.FamCell, P1: 8, P2: 1, Buf: 512, Flags: proto.CapExact, Plat: proto.PlatAdam},
	// The IBM PC's three programs (src/msdos): 320x200 with a row of words
	// above the picture and three under it. One shape, so one fitting does
	// for all: CGA's four colours (a class a dither of them), the PCjr's
	// and the Tandy 1000's sixteen, VGA's and MCGA's 256 (mode 13h). The
	// fills are internal/ibmpc's.
	"cga":  {W: 320, H: 168, Par: 53, Hz: 60, Family: proto.FamFree, Buf: 1024, Flags: proto.CapExact, Plat: proto.PlatMsdos},
	"pcjr": {W: 320, H: 168, Par: 53, Hz: 60, Family: proto.FamFree, Buf: 1024, Flags: proto.CapExact, Plat: proto.PlatMsdosJr},
	"vga":  {W: 320, H: 168, Par: 53, Hz: 60, Family: proto.FamFree, Buf: 1024, Flags: proto.CapExact, Plat: proto.PlatMsdosVga},
}
