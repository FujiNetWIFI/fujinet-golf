// Package vcs is the Atari 2600 client's screen, kept where the server's
// tools can use it: the TIA's colours and each class's, the bytes a scene
// becomes in the FujiNet cartridge's planes, the things that move as
// players and missiles, the gauge, and a painter of the whole screen. The
// client's tables are written from these (cmd/vcsgen), so refview's
// pictures and the machine's memory are the same bytes.
//
// The console has no picture memory and 128 bytes of RAM. The picture is
// the playfield: forty pixels a row, each four colour clocks wide, a row
// two scanlines high, in two colours that may change on any row (the
// background's and the playfield's). The cartridge's planes, 768 bytes the
// console can read, hold a row as eight bytes: its two colours and the six
// playfield bytes of its two halves. The kernel reads them as it draws.
package vcs

import (
	"errors"
	"image/color"

	"fujigolf/internal/proto"
)

// The picture.
const (
	PicW      = 40  // playfield pixels a row
	PicH      = 80  // rows
	PixClocks = 4   // colour clocks a playfield pixel
	RowLines  = 2   // scanlines a row
	Clocks    = 160 // colour clocks across the screen
)

// A row's bytes in the planes.
const (
	RowBack  = iota // COLUBK: the colour behind
	RowInk          // COLUPF: the playfield's
	RowLeft0        // PF0, PF1, PF2 of the left half
	RowLeft1
	RowLeft2
	RowRight0 // ...and of the right
	RowRight1
	RowRight2
	RowBytes
)

// PoleBit, in a row's left PF0 byte, says the pin's pole stands on that
// row. The TIA takes PF0's high four bits; the kernel stores the same byte
// to a missile's enable, which takes bit 1.
const PoleBit = 0x02

// The planes are three pages. A page's rows end at its last byte, so the
// kernel's index runs out as a zone does: rows 0-23 in the first (after 64
// bytes that are the client's own), 24-55 fill the second, 56-79 in the
// third (after 64 more of the client's). The zones are what the kernel
// draws differently: the pin's flag and the gauge in the upper two, the
// golfer in the third.
const (
	ZoneMid   = 24 // the second zone's first row
	ZoneLow   = 56 // the third's
	PlaneLen  = 768
	StateLen  = 64  // the client's bytes at the start of the first page...
	StateLow  = 512 // ...and where its second 64 begin
	pageBytes = 256
)

// ScriptLen is the longest script segment the client takes: a path buffer
// of the cartridge's holds it, and the client reads it back through a few
// of its own bytes in the planes.
const ScriptLen = 250

// RowAt is where a row's bytes are in the planes.
func RowAt(row int) int {
	switch {
	case row < ZoneMid:
		return StateLen + row*RowBytes
	case row < ZoneLow:
		return pageBytes + (row-ZoneMid)*RowBytes
	}
	return StateLow + StateLen + (row-ZoneLow)*RowBytes
}

// Televisions.
const (
	NTSC = iota
	PAL
)

// Colours are NTSC colour register values (a hue and a brightness); Code
// turns one for the television. A PAL console shows the same value in
// another hue: each NTSC hue goes to the PAL hue of its name, its
// brightness kept (gold 2, the oranges 4, red 6, the purples 8 and A,
// the blues C, D and B, the blue-greens 9 and 7, the greens 5 and 3; PAL
// has no brown of its own, and NTSC's two go to gold).
var palHue = [16]uint8{0x0, 0x2, 0x4, 0x4, 0x6, 0x8, 0xA, 0xC, 0xD, 0xB, 0x9, 0x7, 0x5, 0x3, 0x2, 0x2}

// Code is colour `ntsc` as the television's register value.
func Code(tele int, ntsc uint8) uint8 {
	if tele == PAL {
		return palHue[ntsc>>4]<<4 | ntsc&0x0E
	}
	return ntsc & 0xFE
}

// RGB is a register value on the television's screen.
func RGB(tele int, code uint8) color.RGBA {
	pal := &PaletteNTSC
	if tele == PAL {
		pal = &PalettePAL
	}
	val := pal[code>>1]
	return color.RGBA{uint8(val >> 16), uint8(val >> 8), uint8(val), 255}
}

// The colours of what is not ground. The gauge's zones: over 100% red, the
// swing green (a lighter one than the ground's, which it stands on), under
// the line blue.
const (
	Black   = 0x00
	White   = 0x0E
	FlagRed = 0x44
	Over    = 0x36
	Swing   = 0xCC
	Under   = 0x86
)

// Class is each class's colour. The ground's three greens step up in
// brightness (rough, fairway, green), so two of them on a row never read
// as one; leaves are a bluer green than the rough they stand on, and pines
// darker still.
var Class = [proto.NClasses]uint8{
	proto.CSky: 0x9A, proto.CRough: 0xC4, proto.CFairway: 0xC8, proto.CGreen: 0xDC,
	proto.CSand: 0xFC, proto.CWater: 0x84, proto.CLeaf: 0xB2, proto.CDark: 0xB0, proto.CTrunk: 0xF2, proto.CCup: 0x00,
}

// Seat is each seat's colour: the golfer's when it is that seat's shot,
// and the bar its name is written on: red, yellow, blue, light blue,
// orange, purple, white, pink. None is a green.
var Seat = [proto.Seats]uint8{0x44, 0x1E, 0x86, 0xAC, 0x38, 0x66, 0x0E, 0x5A}

// Band says which class each of the two inks is from row Row down: the
// colour behind, then the playfield's.
type Band struct {
	Row  int
	Inks [2]uint8
}

// Rows is a scene as the bytes of the picture's eighty rows: each row's
// two colours from the band it is in, and its forty pixels (slot: the ink
// slot a pixel, as the scene's rows of runs give it) as the six playfield
// bytes. A pixel of ink slot 1 is a set bit.
//
// The playfield's bits are not in one order. PF0 shows its bits 4 to 7,
// the lowest first; PF1 its bit 7 first; PF2 its bit 0 first.
func Rows(slot []uint8, bands []Band, tele int) ([PicH][RowBytes]byte, error) {
	var rows [PicH][RowBytes]byte
	if len(slot) != PicW*PicH || len(bands) == 0 {
		return rows, errors.New("vcs: not a scene of forty by eighty in two inks")
	}
	band := 0
	for row := 0; row < PicH; row++ {
		for band+1 < len(bands) && bands[band+1].Row <= row {
			band++
		}
		inks := bands[band].Inks
		rows[row][RowBack] = Code(tele, Class[inks[0]])
		rows[row][RowInk] = Code(tele, Class[inks[1]])
		for col := 0; col < PicW; col++ {
			if slot[row*PicW+col] == 0 {
				continue
			}
			reg, bit := Pixel(col)
			rows[row][reg] |= bit
		}
	}
	return rows, nil
}

// Pixel is where a playfield pixel is in a row's bytes: which byte, and
// its bit.
func Pixel(col int) (reg int, bit byte) {
	half := RowLeft0
	if col >= PicW/2 {
		half, col = RowRight0, col-PicW/2
	}
	switch {
	case col < 4:
		return half, 0x10 << col
	case col < 12:
		return half + 1, 0x80 >> (col - 4)
	}
	return half + 2, 0x01 << (col - 12)
}

// Lit says whether a row's bytes have playfield pixel col set.
func Lit(row *[RowBytes]byte, col int) bool {
	reg, bit := Pixel(col)
	return row[reg]&bit != 0
}
