/* cga.h -- GOLF.EXE's screen (src/msdos/cga): CGA's mode 4 */
#ifndef CGA_H
#define CGA_H

#include <stdint.h>

/* The four colours: the background (any of the sixteen), the palette (0:
 * green, red, brown; 1: cyan, magenta, grey), its light ones (video.c:
 * through the BIOS, in the way each kind of machine takes them). */
void cga_palette(uint8_t bg, uint8_t set, uint8_t bright);

/* scra.asm: n cells of characters from off, through a 16-entry table of
 * the row's ink and ground (text.c) */
void cga_run(uint16_t off, const uint8_t *chars, uint16_t n, const uint8_t *tab);
#pragma aux cga_run "*_" parm [ax] [dx] [cx] [bx] modify [ax bx cx dx si di es]

#endif
