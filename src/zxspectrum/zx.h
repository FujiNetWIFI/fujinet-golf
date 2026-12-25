/*
 * zx.h -- the ZX Spectrum's assembler, for its C: the picture (view.asm),
 * what stands and moves on it (thing.asm), the letters (text.asm), the
 * interrupt (isr.asm) and the FujiNet card (card.asm).
 */
#ifndef ZX_H
#define ZX_H

#include <stdint.h>
#include "zxtab.h"              /* gen/zxspectrum: server/cmd/zxgen, from internal/zx */

#ifdef __SDCC
#define ZX_FASTCALL __z88dk_fastcall
#else
#define ZX_FASTCALL
#endif

/* a cell's colours: both BRIGHT, or neither */
enum { ZX_BLACK, ZX_BLUE, ZX_RED, ZX_MAGENTA, ZX_GREEN, ZX_CYAN, ZX_YELLOW, ZX_WHITE };
#define ZX_ATTR(ink, paper) (0x40 | (paper) << 3 | (ink))
#define ZX_DULL(ink, paper) ((paper) << 3 | (ink))

/* view.asm */
extern uint8_t zv_dry;          /* the screen shows words: the picture is kept, not shown */
void zv_begin(uint8_t scene) ZX_FASTCALL;
void zv_feed(const uint8_t *from, uint8_t count);
void zv_blank(void);
void zv_paint(void);

/* thing.asm: cells of the picture, and what is on them */
struct zx_box { uint8_t row, col, rows, cols; };
void zt_mark(const struct zx_box *box) ZX_FASTCALL;
void zt_flush(void);
extern uint8_t zt_pin_on, zt_pin_top, zt_pin_end, zt_pin_col, zt_pin_head, zt_pin_foot;
extern uint8_t zt_pin_pole[3], zt_pin_flag[48];
extern uint8_t zt_aim_on, zt_aim_row, zt_aim_col, zt_aim_wide, zt_aim_bits[16];
extern uint8_t zt_man_on, zt_man_row, zt_man_col, zt_man_ink, zt_man_stripe;
extern const uint8_t *zt_man_art;
extern uint8_t zt_ball_on, zt_ball_row, zt_ball_col, zt_ball_line, zt_ball_high, zt_ball_mask;
extern uint8_t zt_dark_on, zt_dark_row, zt_dark_col, zt_dark_line, zt_dark_mask;
extern uint8_t zt_bar_on, zt_bar_level, zt_bar_mark;

/* text.asm */
void zs_put(uint8_t row, uint8_t col, const char *text, uint8_t count);
void zs_wipe(uint8_t row, uint8_t col, uint8_t count);
void zs_attr(uint8_t row, uint8_t col, uint8_t count, uint8_t attr);
void zs_clear(void);

/* sound.asm, past sound.h */
void snd_tune(void);            /* the title's tune, till UI_GO or snd_stop */
void snd_idle(void);            /* called while there is nothing to do but wait for a frame */

/* nstrans.c, past nstrans.h */
void nst_idle(void);            /* the same: the link goes on meanwhile */
void nst_ahead(void);           /* a look at it, in the middle of longer work */

/* the tables (zxtab.asm) */
extern const uint8_t zt_golfer[], zt_aim[], zt_seats[], zt_hud[], zt_shirts[];

/* isr.asm, card.asm */
#define ZX_MODEL_48K   1        /* 16K, 48K and 48K+ */
#define ZX_MODEL_128K  2        /* 128K and the grey +2 */
#define ZX_MODEL_PLUS3 3        /* +2A, +2B, +3 */
void zx_irq(void);
void zx_card(void);
uint8_t zx_model(void);
void zx_reset_config(void);
void zx_border(uint8_t colour) ZX_FASTCALL;
extern uint8_t zx_kind;         /* ZX_MODEL_* */

#endif
