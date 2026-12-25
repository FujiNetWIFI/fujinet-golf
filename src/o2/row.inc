; row.inc -- a row of letters, for the pages that make some: a letter in
; LINEBUF is its glyph and, in the top two bits, which of the row's four inks
; (INKS) it has. Text in quotes is glyphs after this; its last has bit 7.
    include "gfont.inc"
G_SPACE equ ' '
WCOLS   equ 16
INK0    equ 0
INK1    equ 40h
INK2    equ 80h
INK3    equ 0C0h
