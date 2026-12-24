package ibmpc

import _ "embed"

// Font is the client's letters: 96 of eight rows of eight, from ASCII
// 0x20, the leftmost pixel the high bit (gfx/namco.bin's bytes).
//
//go:embed namco.bin
var Font []byte

// Text writes s on the screen at a row and column of letters, in ink on
// paper. The game's words are upper case; an arrow is a code under 0x20
// (0x1C up, 0x1D down, 0x1E left, 0x1F right) shown as ^ V < >.
func (s *Screen) Text(row, col int, str string, ink, paper uint8) {
	for i := 0; i < len(str); i++ {
		ch := str[i]
		if ch >= 'a' && ch <= 'z' {
			ch -= 32
		}
		if ch < 0x20 || ch > 0x7F {
			ch = '?'
		}
		for r := 0; r < 8; r++ {
			bits := Font[int(ch-0x20)*8+r]
			for b := 0; b < 8; b++ {
				x, y := (col+i)*8+b, row*8+r
				if x >= W || y >= ScreenH {
					continue
				}
				v := paper
				if bits>>(7-uint(b))&1 != 0 {
					v = ink
				}
				s.Val[y*W+x] = v
			}
		}
	}
}

// Words writes the row of words above the picture and the three under it,
// as the game does.
func (s *Screen) Words(head string, under []string) {
	t := s.Things()
	s.Text(0, 0, head, t.Head, t.HeadP)
	for i, line := range under {
		if i < Rows-Under {
			s.Text(Under+i, 0, line, t.Ink, t.Paper)
		}
	}
}
