/* vwdef.h -- GOLFJR.EXE's screen, for the picture (vw.h): the PCjr's and
 * the Tandy 1000's mode 9 at jr_seg (video.c). The lines in four banks
 * 2000h apart, 160 bytes a line, two pixels a byte, the left one in the
 * high nibble. */
#ifndef VWDEF_H
#define VWDEF_H

#include "jr.h"

#define VW_SEG      jr_seg
/* where screen line l begins */
#define VW_LINE(l)  ((uint16_t)(((l) & 3) << 13) + (uint16_t)((l) >> 2) * 160)
#define VW_SHIFT    1                           /* a byte is 1 << VW_SHIFT pixels */
#define VW_BYTES(w) ((w) / 2 + 1)               /* the most bytes w pixels are in */
#define VW_PACK(v)  ((uint8_t)((v) * 0x11))     /* a byte all of pixel value v */

#endif
