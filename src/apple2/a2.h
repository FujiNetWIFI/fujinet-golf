/* a2.h -- the Apple II's own: what its assembly gives the C (vw.s,
 * lowlevel.s, txt.s, snd.s) and what its files share. Two programs are
 * built from these sources: GOLFH draws in hi-res, GOLFD (-DDHGR) in double
 * hi-res. */
#ifndef A2_H
#define A2_H

#include <stdint.h>

/* vw.s: the picture */
void vw_home(void);
void __fastcall__ vw_run(uint8_t cls, uint16_t n);
void vw_dup(void);
void vw_clear(void);
extern uint8_t vw_row;                  /* the row being made */
extern uint8_t vw_col;                  /* bytes of it made (0: a row just ended) */
#pragma zpsym ("vw_col")
extern const uint8_t *vw_fills;         /* the fill table in use */
extern const uint8_t fill_tab[];
#ifndef DHGR
extern const uint8_t fill_mono[];
#endif

/* vw.s: what moves. A box is bx_w bytes (double hi-res: pairs, an
 * auxiliary byte and a main one) from byte bx_col, bx_h rows from bx_row. */
extern uint8_t bx_col, bx_row, bx_w, bx_h;
#pragma zpsym ("bx_col")
#pragma zpsym ("bx_row")
#pragma zpsym ("bx_w")
#pragma zpsym ("bx_h")
extern uint8_t st_n, st_e, st_c;
#pragma zpsym ("st_n")
#pragma zpsym ("st_e")
#pragma zpsym ("st_c")
extern uint16_t gl_x;
extern uint8_t gl_y;
extern const uint8_t *gl_sv;
#pragma zpsym ("gl_x")
#pragma zpsym ("gl_y")
#pragma zpsym ("gl_sv")
void __fastcall__ box_save(uint8_t *buf);
void __fastcall__ box_rest(const uint8_t *buf);
void __fastcall__ mk_rect(uint16_t x);
void stamp(void);
void __fastcall__ golfer(const uint8_t *art);
void __fastcall__ gauge_put(uint8_t row, uint8_t k);
#ifdef DHGR
void __fastcall__ dh_char(uint8_t col, uint8_t row, uint8_t c);
#endif
extern const uint8_t golfer_art[];      /* gen/atari/golfer.s: the Atari's art */

/* lowlevel.s: the clock, the display, the paddles, the speaker */
void __fastcall__ clk_init(uint8_t mode);
void frame_tick(void);
uint8_t mb_detect(void);
uint8_t vbl_hz(void);
void gr_on(void);                       /* the picture (and its words) */
void text_on(void);                     /* the 40x24 text screen */
void joy_read(void);
void __fastcall__ spk_tone(uint8_t delay, uint8_t n);
void __fastcall__ spin(uint8_t n);      /* n times 256 cycles */
extern uint8_t joy_x, joy_y, btn_latch, mb_slot, clk_mode;
extern uint8_t btn_use[2];
#pragma zpsym ("btn_use")
#pragma zpsym ("joy_x")
#pragma zpsym ("joy_y")
#pragma zpsym ("btn_latch")
#pragma zpsym ("mb_slot")
#pragma zpsym ("clk_mode")

/* txt.s: a string into the text page */
void __fastcall__ txt_put(const char *s);
extern uint8_t *txt_dst;
extern uint8_t txt_max, txt_inv;
#pragma zpsym ("txt_dst")
#pragma zpsym ("txt_max")
#pragma zpsym ("txt_inv")

/* chain.s: the other program in this one's place (back only if it can't
 * be loaded) */
void __fastcall__ chain(uint8_t flags);

/* What the loader found and the player asked for, kept at $0300 from one
 * program to the next (tools/a2loader): 'G', 'F', then these. */
#define A2F_DHGR  0x01                  /* double hi-res */
#define A2F_MONO  0x02                  /* hi-res: a screen of one colour */
#define A2F_GS    0x04                  /* the IIgs's own program: Super Hi-Res */
#define A2F_IIGS  0x20                  /* the machine is one */
#define A2F_CAN   0x40                  /* the machine can do double hi-res */
#define A2F_ASKED 0x80                  /* the player picked: no looking at the machine */
extern uint8_t a2_flags;

/* scr.c / view.c */
extern uint8_t a2_view_on;              /* the picture is showing (not a text screen) */
void view_words(void);                  /* hi-res: the words back under the picture */
void ov_flush(void);                    /* what moved since: drawn */
extern uint8_t ov_busy;                 /* passes since the swing gauge last moved, counted down from 3 */
/* A machine with no clock (clk_mode 4) counts its passes, and while the
 * gauge moves keeps them alike: no asking the link, no paddles. (While it
 * moves, not while it shows: it stays up once the swing is sent, and what
 * takes it down comes over the link.) */
#define A2_STEADY() (clk_mode == 4 && ov_busy)
uint8_t *text_row(uint8_t r);

#endif
