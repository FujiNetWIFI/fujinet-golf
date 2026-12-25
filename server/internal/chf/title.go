package chf

// The title's picture: a hole seen from its tee, the game's name over it in
// letters twice the size, a golfer at the top of his swing.
const (
	bigW     = 8 // a big letter's cell
	titleTop = 2
)

// Big writes str in letters twice the size, from the picture's (col, row):
// blue, with a red edge under and to the right of them, and the sky's own
// colour round both.
func (scr *Screen) Big(col, row int, str string) {
	each := func(plot func(col, row int)) {
		for idx := range str {
			for down, bits := range Font[str[idx]-0x20] {
				for dot := 0; dot < 6; dot++ {
					if bits>>(2-dot/2)&1 != 0 {
						plot(col+idx*bigW+dot, row+down*2)
						plot(col+idx*bigW+dot, row+down*2+1)
					}
				}
			}
		}
	}
	each(func(col, row int) {
		for near := 0; near < 16; near++ {
			scr.dot(col-1+near&3, row-1+near>>2, Pale)
		}
	})
	each(func(col, row int) { scr.dot(col+1, row+1, Red) })
	each(func(col, row int) { scr.dot(col, row, Blue) })
}

// Title puts the title's lettering and its golfer on the picture; the ball
// is on (ballX, ballY).
func (scr *Screen) Title(ballX, ballY int) {
	const name = "FUJINET GOLF"
	scr.Big((PicW-len(name)*bigW+1)/2, titleTop, name)
	scr.Golfer(2, ballX, ballY, 0)
	scr.Ball(ballX, ballY, 2, -1)
}
