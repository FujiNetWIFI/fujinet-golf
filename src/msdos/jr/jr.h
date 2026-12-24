/* jr.h -- GOLFJR.EXE's screen (src/msdos/jr): the PCjr's and the Tandy
 * 1000's mode 9 */
#ifndef JR_H
#define JR_H

#include <stdint.h>

/* The screen's segment: B800h on a Tandy; on a PCjr the screen's own
 * place in memory (video.c). Line y is at (y & 3) * 2000h + (y >> 2) *
 * 160, two pixels a byte, the left one in the high nibble. */
extern uint16_t jr_seg;

/* scra.asm: n cells of characters from off (text row * 320 + column * 4),
 * through a 4-entry table of the row's ink and ground (text.c) */
void jr_run(uint16_t off, const uint8_t *chars, uint16_t n, const uint8_t *tab);
#pragma aux jr_run "*_" parm [ax] [dx] [cx] [bx] modify [ax bx cx dx si di es]

#endif
