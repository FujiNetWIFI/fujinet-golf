package look

import (
	"image"
	"image/draw"

	"fujigolf/internal/astro"
	"fujigolf/internal/view"
)

// Astro says whether `as` is the Astrocade's preset.
func Astro(as string) bool { return as == "astro" }

// AstroBands is a split scene's bands as the Astrocade's package has them.
func AstroBands(s *view.Scene) []astro.Band {
	bands := make([]astro.Band, len(s.Split))
	for num, band := range s.Split {
		bands[num] = astro.Band{Row: band.Row, Split: band.Split, Margin: band.Margin, Left: band.Left, Right: band.Right}
	}
	return bands
}

// AstroScreen is the Astrocade's screen with scene s on it as its client
// puts it there (internal/astro), for a seat's shot: the picture, the pin
// in it, and the ball at rest.
func AstroScreen(s *view.Scene, seat int) *astro.Screen {
	scr := astro.NewScreen(astro.Client, seat)
	scr.Picture(s.Slot, AstroBands(s))
	if s.BallX >= 0 {
		scr.Ball(s.BallX, s.BallY, 2)
	}
	return scr
}

// astroPicture is the picture alone with its margins, a pixel six by seven
// (its shape) times a whole number that makes a row about `tall`.
func astroPicture(s *view.Scene, tall int) *image.RGBA {
	scr := AstroScreen(s, 0)
	scale := max(1, (tall+3)/7)
	img := scr.Image(6*scale, 7*scale, 4)
	top := (astro.PicLine + 4) * 7 * scale
	out := image.NewRGBA(image.Rect(0, 0, img.Bounds().Dx(), astro.PicH*7*scale))
	draw.Draw(out, out.Bounds(), img, image.Pt(0, top), draw.Src)
	return out
}
