package vcs

import (
	"errors"
	"fmt"
	"os"
	"path/filepath"
	"regexp"
	"strconv"
	"strings"
)

// Font is the kernel's letters: ASCII 32 to 127, twelve lines each, three
// pixels a line (bit 2 the left one).
type Font [96][GlyphLines]byte

// LoadFont reads the kernel's letters out of the FujiNet firmware's own
// source (pico/atari-2600/firmware/src/vcs_k36.c), where the cartridge
// keeps them: the file VCS_K36 names, or the one in the firmware's tree
// beside this one's, or in ~/Workspace. The pictures a tool draws need
// them; nothing a client is sent does.
func LoadFont() (*Font, error) {
	const inTree = "pico/atari-2600/firmware/src/vcs_k36.c"
	var names []string
	if name := os.Getenv("VCS_K36"); name != "" {
		names = append(names, name)
	}
	if home, err := os.UserHomeDir(); err == nil {
		names = append(names, filepath.Join(home, "Workspace", "fujinet-firmware", inTree))
	}
	for _, above := range []string{"..", "../..", "../../.."} {
		names = append(names, filepath.Join(above, "fujinet-firmware", inTree))
	}
	var raw []byte
	var err error
	for _, name := range names {
		if raw, err = os.ReadFile(name); err == nil {
			break
		}
	}
	if err != nil {
		return nil, errors.New("the kernel's letters: no vcs_k36.c (VCS_K36 names the firmware's file)")
	}
	text := string(raw)
	start := strings.Index(text, "font[96]")
	if start < 0 {
		return nil, errors.New("the kernel's letters: no font[96] in vcs_k36.c")
	}
	line := regexp.MustCompile(`\{([0-7](?:,[0-7]){11})\}`)
	found := line.FindAllStringSubmatch(text[start:], 96)
	if len(found) != 96 {
		return nil, fmt.Errorf("the kernel's letters: %d of 96 in vcs_k36.c", len(found))
	}
	var font Font
	for code, match := range found {
		for num, digit := range strings.Split(match[1], ",") {
			val, _ := strconv.Atoi(digit)
			font[code][num] = byte(val)
		}
	}
	return &font, nil
}

// glyph is a letter's lines; what the kernel has no letter for is its '?'.
func (font *Font) glyph(chr byte) *[GlyphLines]byte {
	if chr < 32 || chr > 127 {
		chr = '?'
	}
	return &font[chr-32]
}
