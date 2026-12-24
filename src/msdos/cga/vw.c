/*
 * vw.c -- GOLF.EXE's picture (vw.h): a class is a fill four pixels square
 * in the screen's four colours, so a byte of it a row (gen/msdos/cga's
 * pc_fill, from server/internal/ibmpc: the same bytes refview draws with).
 * vwa.asm does the runs.
 */
#include <string.h>
#include <i86.h>
#include <dos.h>
#include "view.h"
#include "vw.h"
#include "pctab.h"

uint16_t vw_base;               /* the place: its line's offset in the screen, */
uint16_t vw_x;                  /*  the pixels of the row so far */
uint16_t vw_fy;                 /* the row's line of a fill: y & 3 */

void vw_row(uint8_t y)
{
    vw_base = VW_LINE(y + VIEW_TOP);
    vw_x = 0;
    vw_fy = y & 3;
}

void vw_scene(void)
{
}

/* lines 8-175: lines 4-87 of each bank */
void vw_clear(void)
{
    uint8_t v = VW_PACK(pc_things[PT_PAPER]);
    _fmemset(MK_FP(VW_SEG, 4 * 80), v, 84 * 80);
    _fmemset(MK_FP(VW_SEG, 0x2000 + 4 * 80), v, 84 * 80);
}
