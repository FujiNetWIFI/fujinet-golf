/* tmsc.h -- src/tms9918's assembler, as C calls it (cglue.asm): a routine's
 * registers are these variables. */
#ifndef TMSC_H
#define TMSC_H

#include <stdint.h>

extern uint16_t tg_hl, tg_de, tg_bc;
extern uint8_t tg_a;
#define TG_DE(d, e) (tg_de = (uint16_t)(uint8_t)(d) << 8 | (uint8_t)(e))
#define TG_B(b)     (tg_bc = (uint16_t)(uint8_t)(b) << 8)

void tg_tx_put(void);           /* HL the string, D the row, E the column */
void tg_tx_colour(void);        /* row D: E, ink << 4 | paper */
void tg_tx_clear(void);         /* row D */
void tg_tx_tint(void);          /* B cells from row D, column E: A 0 the row's colours, else swapped */
void tg_tx_wipe(void);          /* B cells from row D, column E: no letters */
void tg_tv_begin(void);         /* A the scene's number */
void tg_tv_feed(void);          /* HL bytes, B how many */
void tg_tv_blank(void);
void tg_border(void);           /* A the colour */
void tg_sp_wipe(void);
void tg_sp_ball(void);          /* HL x, D y, E size, B the shadow's row */
void tg_sp_aim(void);           /* HL x in quarter pixels, D the row */
void tg_sp_pin(void);           /* HL x, D the foot's row, E the height */
void tg_sp_golfer(void);        /* A the pose, HL the ball's x, D its row, E his top's colour */
void tg_sp_flush(void);
void tg_bar_set(void);          /* A the rows filled, C the mark's row */
void tg_bar_off(void);
void tg_snd_init(void);         /* src/sn76489/snd.asm */
void tg_snd_cue(void);          /* A the cue */
void tg_snd_stop(void);
extern uint8_t tv_dry, sp_hidden, sp_dirty, tx_rows[24];

void tms_init(void);
void tms_on(void);
void tms_off(void);
void tms_frame(void);           /* once a frame: the sprites that moved */

/* the TMS9918A's colours */
enum { C_BLACK = 1, C_MGREEN, C_LGREEN, C_DBLUE, C_LBLUE, C_DRED, C_CYAN, C_MRED, C_LRED,
       C_DYELLOW, C_LYELLOW, C_DGREEN, C_MAGENTA, C_GRAY, C_WHITE };
#define INK(ink, paper) ((uint8_t)((ink) << 4 | (paper)))

#endif
