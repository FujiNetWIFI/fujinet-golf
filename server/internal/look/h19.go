package look

import (
	"image"

	"fujigolf/internal/h19"
	"fujigolf/internal/proto"
	"fujigolf/internal/view"
)

// H19 says whether `as` is the Heathkit H89's preset.
func H19(as string) bool { return as == "h19" }

// H19Font is the terminal's character ROM, read when a picture is first
// wanted (nil: this machine has none, and H19Err says why).
var (
	h19Font *h19.Font
	H19Err  error
	h19Read bool
)

func H19Font() *h19.Font {
	if !h19Read {
		h19Font, H19Err = h19.LoadFont()
		h19Read = true
	}
	return h19Font
}

// H19Cells is a card scene's cells as the H89's client is sent them.
func H19Cells(s *view.Scene) []h19.PicCell {
	cells := make([]h19.PicCell, len(s.Cells))
	for idx, cell := range s.Cells {
		cells[idx] = h19.PicCell{Card: cell.Card, Ink: cell.Fg, Back: cell.Bg}
	}
	return cells
}

// H19Picture puts scene s on a screen as the client does, in look l: the
// picture's characters, then the pin, the aim mark and the ball over them.
func H19Picture(scr *h19.Screen, l *h19.Look, s *view.Scene) {
	H19Scene(scr, l, s)
	H19Things(scr, s, -1, s.Kind != proto.SkMap) // (the map has no aim)
}

// H19Scene is the picture's characters alone.
func H19Scene(scr *h19.Screen, l *h19.Look, s *view.Scene) {
	horizon := s.Horizon
	if horizon < 0 {
		horizon = 255
	}
	scr.Picture(l, s.Kind, horizon, s.Pats, H19Cells(s))
}

// H19Things is what stands on a scene that is whole, in the client's order
// (src/h89/view.c: each over what is there): the pin, the golfer in a pose
// (-1: none; he stands by a view's ball), the aim mark when it is asked
// for, the ball.
func H19Things(scr *h19.Screen, s *view.Scene, pose int, aim bool) {
	scr.Pin(s.PinX, s.PinY, s.PinH)
	if pose >= 0 && s.Kind == proto.SkView && s.BallX >= 0 {
		scr.Man(pose, s.BallX, s.BallY)
	}
	if aim {
		scr.Aim(s.AimX, s.AimRow)
	}
	if s.BallX >= 0 {
		scr.Ball(s.BallX, s.BallY, 2)
	}
}

// h19Paint is the picture's 64 by 22 characters alone in the terminal's
// own font, in the look called name ("": the client's).
func h19Paint(name string, s *view.Scene, tall int) *image.RGBA {
	font := H19Font()
	if font == nil {
		return nil
	}
	style := h19.LookNamed(name)
	if style == nil {
		style = &h19.Looks[0]
	}
	scr := h19.NewScreen()
	H19Picture(scr, style, s)
	return font.Pic(scr, max(1, (tall+5)/10))
}
