/*
 * vw.c -- GOLFJR.EXE's picture (vw.h): a class is a fill four pixels
 * square in the sixteen colours, so two bytes of it a row, a row's even
 * bytes the first and its odd ones the second (gen/msdos/jr's pc_fill,
 * from server/internal/ibmpc: the same bytes refview draws with). vwa.asm
 * does the runs.
 */
#include <string.h>
#include <i86.h>
#include <dos.h>
#include "view.h"
#include "vw.h"
#include "pctab.h"

uint16_t vw_base;               /* the place: its line's offset in the screen, */
uint16_t vw_x;                  /*  the pixels of the row so far */
uint16_t vw_fy;                 /* the row's line of a fill, in pc_fill: (y & 3) * 2 */

void vw_row(uint8_t y)
{
    vw_base = VW_LINE(y + VIEW_TOP);
    vw_x = 0;
    vw_fy = (y & 3) << 1;
}

void vw_scene(void)
{
}

/* lines 8-175: lines 2-43 of each bank */
void vw_clear(void)
{
    uint8_t v = VW_PACK(pc_things[PT_PAPER]), k;
    for (k = 0; k < 4; ++k)
        _fmemset(MK_FP(jr_seg, (uint16_t)k * 0x2000 + 2 * 160), v, 42 * 160);
}
