/* gs.h -- what the IIgs's assembly gives its C: the engine that draws
 * (engine.s, the 65816 in bank 1), the clock and the switches (gslow.s),
 * the sound chip (snd.s). The game's C runs in emulation mode in bank 0,
 * as every Apple II's does; gs_call goes over to the engine. */
#ifndef GS_H
#define GS_H

#include <stdint.h>
#include "gstab.h"

/* the engine's calls (engine.s's table: twice the number) */
enum {
    GS_INIT = 0, GS_BEGIN = 2, GS_FEED = 4, GS_REDRAW = 6, GS_CLEAR = 8, GS_WIPE = 10, GS_DARKEN = 12,
    GS_TEXT_ON = 14, GS_WORDS_ON = 16, GS_SAVE = 18, GS_REST = 20, GS_RECT = 22, GS_GOLFER = 24,
    GS_GAUGE = 26, GS_CELLS = 28, GS_SHOW = 30
};
void __fastcall__ gs_call(uint8_t what);

/* what goes with a call: the engine's direct page (gs.inc) */
#define GP(at)  (*(uint16_t *)(0x2000 + (at)))
#define gp_t    GP(0x00)
#define gp_n    GP(0x02)
#define gp_x    GP(0x04)
#define gp_y    GP(0x06)
#define gp_w    GP(0x08)
#define gp_h    GP(0x0A)
#define gp_v    GP(0x0C)
#define gp_k    GP(0x0E)
#define gp_i    GP(0x10)
#define gp_j    GP(0x12)
#define gp_s    GP(0x14)
#define gp_c    GP(0x16)
#define gp_a    GP(0x18)
#define gp_b    GP(0x1A)
#define gp_draw GP(0x1C)
#define gp_whole GP(0x20)
#define gp_lost GP(0x22)
#define gp_kept GP(0x24)
#define gp_vs   GP(0x2A)

void gs_setup(void);
void gs_on(void);                       /* gslow.s: Super Hi-Res shows, black round it */
void gs_off(void);                      /* ...and the machine as it was */

extern uint8_t gs_shows;                /* view.c: what the screen is set for: 1 text, 2 the picture */
uint8_t __fastcall__ gs_letter(uint8_t c);
void scr_flush(void);                   /* scr.c: a text screen's rows written since */
void view_off(void);                    /* view.c: a text screen takes the screen */

#endif
