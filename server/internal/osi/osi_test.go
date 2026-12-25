package osi

import (
	"os"
	"path/filepath"
	"testing"
)

// The characters made here are the ROM's, where there is a ROM to ask.
func TestBlocksAreTheROMs(t *testing.T) {
	name := os.Getenv("OSI_CHARROM")
	if name == "" {
		home, _ := os.UserHomeDir()
		name = filepath.Join(home, "Workspace/fujinet-go-osi-desktop/tools/roms/chgsup2.u41")
	}
	rom, err := os.ReadFile(name)
	if err != nil {
		t.Skip(err)
	}
	for code, dots := range blocks {
		if got := [8]uint8(rom[int(code)*8 : int(code)*8+8]); got != dots {
			t.Errorf("%02X: made %x, the ROM has %x", code, dots, got)
		}
	}
}
