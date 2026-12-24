package h19

import (
	"errors"
	"image"
	"image/color"
	"os"
	"path/filepath"
)

// Font is the H19's character ROM (2716, part 444-29): 128 characters of
// 16 bytes, of which ten are the character's rows of eight dots. It is not
// in this repository: the pictures are made on a machine that has it, where
// FujiNet Go H89 Desktop keeps its ROMs, or from the file $H19_FONT names.
type Font struct{ rom []byte }

// FontFile is where the ROM is looked for when $H19_FONT is not set.
const FontFile = ".local/share/fujinet-go-h89/roms/2716_444-29_h19font.u420"

// LoadFont reads the ROM.
func LoadFont() (*Font, error) {
	name := os.Getenv("H19_FONT")
	if name == "" {
		home, err := os.UserHomeDir()
		if err != nil {
			return nil, err
		}
		name = filepath.Join(home, FontFile)
	}
	rom, err := os.ReadFile(name)
	if err != nil {
		return nil, err
	}
	if len(rom) < 128*16 {
		return nil, errors.New("h19: the character ROM is short")
	}
	return &Font{rom}, nil
}

// The tube: the H19's white phosphor, as FujiNet Go H89 Desktop shows it.
var (
	Lit  = color.RGBA{0xDD, 0xE6, 0xEE, 0xFF}
	Dark = color.RGBA{0x05, 0x06, 0x05, 0xFF}
)

// DotW and DotH are a dot of a character in a picture's pixels: one by two
// is the desktop's 640 by 500, near the tube's shape.
const (
	DotW = 1
	DotH = 2
)

// Image paints rows r0 to r1 and columns c0 to c1 of a screen, each dot
// DotW*scale by DotH*scale pixels.
func (font *Font) Image(scr *Screen, rowFrom, rowTo, colFrom, colTo, scale int) *image.RGBA {
	dotWide, dotTall := DotW*scale, DotH*scale
	img := image.NewRGBA(image.Rect(0, 0, (colTo-colFrom+1)*8*dotWide, (rowTo-rowFrom+1)*10*dotTall))
	for row := rowFrom; row <= rowTo; row++ {
		for col := colFrom; col <= colTo; col++ {
			sym := Symbol(scr.Want[row][col])
			for line := 0; line < 10; line++ {
				bits := font.rom[int(sym&0x7F)*16+line]
				if sym&Rev != 0 {
					bits = ^bits
				}
				for dot := 0; dot < 8; dot++ {
					tint := Dark
					if bits&(0x80>>dot) != 0 {
						tint = Lit
					}
					left, top := ((col-colFrom)*8+dot)*dotWide, ((row-rowFrom)*10+line)*dotTall
					for down := 0; down < dotTall; down++ {
						for across := 0; across < dotWide; across++ {
							img.SetRGBA(left+across, top+down, tint)
						}
					}
				}
			}
		}
	}
	return img
}

// Whole paints the whole screen.
func (font *Font) Whole(scr *Screen, scale int) *image.RGBA {
	return font.Image(scr, 0, Rows-1, 0, Cols-1, scale)
}

// Pic paints the picture's cells alone.
func (font *Font) Pic(scr *Screen, scale int) *image.RGBA {
	return font.Image(scr, PicRow, PicRow+PicRows-1, PicCol, PicCol+PicCols-1, scale)
}
