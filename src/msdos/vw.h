/*
 * vw.h -- the picture's engine: what view.c (all three programs') asks of
 * each program's own screen (src/msdos/cga, jr, vga: vwdef.h, vw.c,
 * vwa.asm).
 *
 * The picture is screen lines 8-175 (text rows 1-21): VIEW_W by VIEW_H
 * pixels. view.c reads the SCENE (docs/PROTOCOL.md): the header into
 * view_hdr, then rows of runs, and keeps the place itself; the program
 * turns a run of a class into its screen's bytes:
 *
 *   vw_clear()        the picture's lines blank
 *   vw_scene()        a scene's header is in view_hdr: what its rows'
 *                     fills need of it (VGA's shading: the horizon, the
 *                     kind)
 *   vw_row(y)         the place is row y's first pixel; that row's fills
 *   vw_run(cls, n)    n pixels (1 or more) of class cls from the place, in
 *                     this screen's fill for it there; the place moves on.
 *                     A run never passes its row's end
 *   vw_put(line, x, n, src)
 *                     n pixel values from src (this screen's: CGA 0-3, the
 *                     sixteen, VGA's DAC entries; 0xFF: the pixel is left)
 *                     at pixel x of the screen line whose offset is line
 *                     (VW_LINE): what moves over the picture
 *   vw_blit(at, buf, nb, rows | back << 8)
 *                     rows of nb bytes from offset `at` of the screen, row
 *                     under row, kept in buf (back 0) or put back from it:
 *                     the box under a thing, a row of the gauge
 *   vw_gol(row, x, runs, n | phase << 8)
 *                     a row of the golfer drawn into a row of screen bytes
 *                     in memory, from pixel x of it: n runs
 *                     (ibmpc.GolferRuns), a code's two values by turns from
 *                     that phase
 *
 * and vwdef.h says where a screen line is and how its pixels pack, so the
 * boxes under what moves are kept and put back by view.c itself.
 *
 * They are called only while the picture is on the screen (view_on). A
 * scene that comes while a text screen is up is kept (view.c: 4K) and run
 * through them when view_show brings the picture back.
 */
#ifndef VW_H
#define VW_H

#include <stdint.h>
#include "vwdef.h"

#define VIEW_TOP 8              /* the picture's first screen line */

extern uint8_t view_on;         /* view.c: the picture is on the screen (0: a text screen) */
void view_off(void);            /* a text screen takes the screen (scr.c) */
void ov_flush(void);            /* what moved since the last pass, drawn (plat.c's frame_wait) */

void vw_clear(void);
void vw_scene(void);
void vw_row(uint8_t y);
void vw_run(uint8_t cls, uint16_t n);
#pragma aux vw_run "*_" parm [ax] [dx] modify [ax bx cx dx si di es]
void vw_put(uint16_t line, uint16_t x, uint16_t n, const uint8_t *src);
#pragma aux vw_put "*_" parm [di] [bx] [cx] [si] modify [ax bx cx dx si di es]
void vw_blit(uint16_t at, uint8_t *buf, uint16_t nb, uint16_t rows);
#pragma aux vw_blit "*_" parm [di] [si] [cx] [dx] modify [ax bx cx dx si di es]
void vw_gol(uint8_t *row, uint16_t x, const uint8_t *runs, uint16_t n);
#pragma aux vw_gol "*_" parm [di] [bx] [si] [cx] modify [ax bx cx dx si di es]

#endif
