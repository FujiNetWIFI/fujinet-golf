/* vwdef.h -- GOLFVGA.EXE's screen, for the picture (vw.h): mode 13h at
 * A000h, 320 bytes a line, a byte a pixel. */
#ifndef VWDEF_H
#define VWDEF_H

#define VW_SEG      0xA000
#define VW_LINE(l)  ((uint16_t)(l) * 320)       /* where screen line l begins */
#define VW_SHIFT    0                           /* a byte is 1 << VW_SHIFT pixels */
#define VW_BYTES(w) (w)                         /* the most bytes w pixels are in */
#define VW_PACK(v)  ((uint8_t)(v))              /* a byte all of pixel value v */

#endif
