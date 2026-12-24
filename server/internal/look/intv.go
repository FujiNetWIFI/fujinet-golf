package look

import (
	"image"

	"fujigolf/internal/intv"
	"fujigolf/internal/view"
)

// Intv says whether `as` is the Intellivision's preset.
func Intv(as string) bool { return as == "intv" }

// IntvScreen is the Intellivision's screen with scene s on it as its
// client puts it there (internal/intv): the picture's cards, and the pin
// and the ball as MOBs.
func IntvScreen(s *view.Scene) (*intv.Screen, error) {
	scr := intv.NewScreen()
	cells := make([]intv.Cell, len(s.Cells))
	for idx, cell := range s.Cells {
		cells[idx] = intv.Cell{Card: cell.Card, Front: cell.Fg, Back: cell.Bg}
	}
	if err := scr.Picture(s.Pats, cells); err != nil {
		return nil, err
	}
	scr.Pin(s.PinX, s.PinY, s.PinH)
	if s.BallX >= 0 {
		scr.Ball(s.BallX, s.BallY, 2, -1)
	}
	return scr, nil
}

// intvPicture is the picture's ten rows of cards alone, a pixel six by
// seven (its shape) times a whole number that makes a row about `tall`.
func intvPicture(s *view.Scene, tall int) *image.RGBA {
	scr, err := IntvScreen(s)
	if err != nil {
		return nil
	}
	scale := max(1, (tall+3)/7)
	return scr.Image(nil, intv.PicRow, intv.PicRow+intv.PicRows-1, 6*scale, 7*scale, 0)
}
