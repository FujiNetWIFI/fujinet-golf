/* vwdef.h -- GOLF.EXE's screen, for the picture (vw.h): CGA's mode 4 at
 * B800h. Even lines from 0, odd ones from 2000h, 80 bytes a line, four
 * pixels a byte, the leftmost in the high two bits. */
#ifndef VWDEF_H
#define VWDEF_H

#define VW_SEG      0xB800
/* where screen line l begins */
#define VW_LINE(l)  ((uint16_t)(((l) & 1) ? 0x2000 : 0) + (uint16_t)((l) >> 1) * 80)
#define VW_SHIFT    2                           /* a byte is 1 << VW_SHIFT pixels */
#define VW_BYTES(w) (((w) + 2) / 4 + 1)         /* the most bytes w pixels are in */
#define VW_PACK(v)  ((uint8_t)((v) * 0x55))     /* a byte all of pixel value v */

#endif
