package look

import (
	"fujigolf/internal/proto"
	"fujigolf/internal/studio2"
	"fujigolf/internal/view"
)

// Studio2 says whether `as` is the RCA Studio II's preset.
func Studio2(as string) bool { return as == "studio2" }

// Studio2Scene is the console's picture of a scene: the ground, and the
// pin in it.
func Studio2Scene(sc *view.Scene) *studio2.Screen {
	scr := &studio2.Screen{}
	scr.Picture(sc.Pix)
	if sc.Kind == proto.SkMap { // (the green is the only thing there all lit)
		return scr
	}
	scr.Pin(sc.PinX, sc.PinY, sc.PinH)
	if sc.BallX >= 0 {
		scr.Ball(sc.BallX, sc.BallY, 3)
	}
	return scr
}
