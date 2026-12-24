package intv

import (
	"fmt"
	"strings"
)

// Dump is the screen as the rigs read it, a line each: BACKTAB's words;
// GRAM's bytes; the MOBs' registers (the eight's X, then their Y, then
// their A); the border's colour; and cards, how many of the pool's the
// scene uses. (tools/intvsim compares a console's own memory with it.)
func (scr *Screen) Dump(cards int) string {
	var text strings.Builder
	for _, word := range scr.Backtab {
		fmt.Fprintf(&text, "%04X ", word)
	}
	text.WriteString("\n")
	for _, card := range scr.Gram {
		for _, row := range card {
			fmt.Fprintf(&text, "%02X ", row)
		}
	}
	text.WriteString("\n")
	for _, reg := range []func(Mob) uint16{
		func(mob Mob) uint16 { return mob.XReg },
		func(mob Mob) uint16 { return mob.YReg },
		func(mob Mob) uint16 { return mob.Attr },
	} {
		for _, mob := range scr.Mobs {
			fmt.Fprintf(&text, "%04X ", reg(mob))
		}
	}
	fmt.Fprintf(&text, "\n%d\n%d\n", scr.Border, cards)
	return text.String()
}
