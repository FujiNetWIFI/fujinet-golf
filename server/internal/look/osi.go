package look

import (
	"image"
	"image/color"
	"os"
	"path/filepath"
	"strings"
	"sync"

	"fujigolf/internal/osi"
	"fujigolf/internal/proto"
	"fujigolf/internal/view"
)

// OsiROM is the Challenger 1P's character ROM, chgsup2, which is not in
// this repository: OSI_CHARROM names it, else the FujiNet Go OSI
// desktop's copy beside this tree.
func OsiROM() ([]byte, error) {
	name := os.Getenv("OSI_CHARROM")
	if name == "" {
		home, _ := os.UserHomeDir()
		name = filepath.Join(home, "Workspace/fujinet-go-osi-desktop/tools/roms/chgsup2.u41")
	}
	return os.ReadFile(name)
}

// OsiScene puts a scene's picture on the screen.
func OsiScene(scr *osi.Screen, style *osi.Look, scene *view.Scene) {
	shape := scr.Shape
	for idx, cell := range scene.Cells {
		var pat uint64
		if cell.Card > 0 {
			for _, line := range scene.Pats[(cell.Card-1)*shape.CellH : cell.Card*shape.CellH] {
				pat = pat<<shape.CellW | uint64(line>>(8-shape.CellW))
			}
		}
		scr.Want[shape.PicRow*shape.Cols+idx] = style.Glyph(scene.Kind, pat, cell.Fg, cell.Bg, shape.CellW, shape.CellH)
	}
}

// OsiPaint is the screen as a 4:3 set shows it, 768 by 576.
func OsiPaint(scr *osi.Screen, rom []byte) *image.RGBA {
	img := image.NewRGBA(image.Rect(0, 0, 768, 576))
	wide, tall := 768/scr.Shape.Cols/8, 576/scr.Shape.Rows/8
	for ypos := 0; ypos < 576; ypos++ {
		for xpos := 0; xpos < 768; xpos++ {
			cell := scr.Want[ypos/tall/8*scr.Shape.Cols+xpos/wide/8]
			lit := rom[int(cell.Glyph)*8+ypos/tall%8]>>(7-xpos/wide%8)&1 != cell.Hue&osi.Invert
			level, hue := uint8(254), cell.Hue>>1
			if !lit {
				level = 118
				if hue == 0 {
					level = 0
				}
			}
			if hue == 0 {
				hue = 7
			}
			img.SetRGBA(xpos, ypos, color.RGBA{level * (hue & 1), level * (hue >> 1 & 1), level * (hue >> 2 & 1), 255})
		}
	}
	return img
}

// osiShape is the Challenger 1P screen `as` names (nil: another machine).
func osiShape(as string) *osi.Shape {
	if name, ok := strings.CutPrefix(as, "osi"); ok {
		return osi.ShapeNamed(name)
	}
	return nil
}

// osiFont is OsiROM, read once (nil: this machine has none).
var osiFont = sync.OnceValue(func() []byte {
	rom, err := OsiROM()
	if err != nil || len(rom) < 256*8 {
		return nil
	}
	return rom
})

// osiPicture is the picture's rows alone, the pin and the ball on it, in
// the look called style (the first when there is none by that name).
func osiPicture(shape *osi.Shape, style string, scene *view.Scene) *image.RGBA {
	rom := osiFont()
	if rom == nil {
		return nil
	}
	set := osi.LookNamed(style)
	if set == nil {
		set = &osi.Looks[0]
	}
	scr := osi.NewScreen(shape, set.Color)
	OsiScene(scr, set, scene)
	if scene.PinH > 0 {
		scr.Pin(scene.PinX, scene.PinY, scene.PinH)
	}
	if scene.BallX >= 0 {
		size := 2
		if scene.Kind == proto.SkMap {
			size = 1
		}
		scr.Ball(scene.BallX, scene.BallY, size)
	}
	high := 576 / shape.Rows
	whole := OsiPaint(scr, rom)
	return whole.SubImage(image.Rect(0, shape.PicRow*high, 768, (shape.PicRow+shape.PicRws)*high)).(*image.RGBA)
}

// Ready says whether this machine can draw `as` as it looks: the H89's and
// the Challenger 1P's pictures are their own character ROMs', which are not
// in this repository (H19_FONT and OSI_CHARROM name them).
func Ready(as string) bool {
	if H19(as) {
		return H19Font() != nil
	}
	if osiShape(as) != nil {
		return osiFont() != nil
	}
	return true
}
