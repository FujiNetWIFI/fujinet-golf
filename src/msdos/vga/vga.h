/* vga.h -- GOLFVGA.EXE's screen (src/msdos/vga): mode 13h, its DAC */
#ifndef VGA_H
#define VGA_H

#include <stdint.h>

/* DAC entries first.. (n of them) from 6-bit RGB in DGROUP, through the
 * BIOS (video.c) */
void vga_dac(uint16_t first, uint16_t n, const uint8_t *tab);

/* scra.asm: n cells of characters from off, through a 64-byte table of
 * the row's ink and ground (text.c): the 16 nibbles' 4 pixels */
void vga_run(uint16_t off, const uint8_t *chars, uint16_t n, const uint8_t *tab);
#pragma aux vga_run "*_" parm [ax] [dx] [cx] [bx] modify [ax bx cx dx si di es]

#endif
