/*
 * a78.h -- FujiNet Golf on the Atari 7800: what the display's C and
 * assembler share (a78.inc has the memory map; maria.s, view.s, spr.s).
 */
#ifndef A78_H
#define A78_H

#include <stdint.h>

#define RANDOM   (*(volatile uint8_t *)0x045A)

/* the characters of a text screen's row, of a row of words: six a page */
#define TXT_ROW(row) ((uint8_t *)(0x2200 + (uint16_t)row_at[row]))
#define HUD_ROW(row) ((uint8_t *)(0x2600 + (uint16_t)row_at[row]))
extern const uint16_t row_at[];         /* scr.c */
void cells(void);                       /* view.s: text as the font has it */
extern uint8_t *ce_to;
extern const uint8_t *ce_from;
extern uint8_t ce_room;                 /* characters at most */
#pragma zpsym("ce_to")
#pragma zpsym("ce_from")
#pragma zpsym("ce_room")

/* the screens (maria.s) */
#define M_NONE  0
#define M_TEXT  1
#define M_PIC   2

void m_init(void);                      /* NTSC or PAL, the clock on, nothing shown */
void __fastcall__ m_show(uint8_t kind); /* that screen from the next frame (waits for it) */
void m_wait(void);                      /* the next frame */
void col_set(void);                     /* col_kind's colors */
void col_dark(void);                    /* the picture black */
extern uint8_t col_kind;                /* 0 a view's (graded), 1 the flat ones */
extern uint8_t shirt;                   /* whose shirt: a seat */
extern uint8_t m_ntsc;                  /* 1 NTSC, 0 PAL */
extern uint8_t m_cur;                   /* the screen shown */
extern volatile uint8_t flip_req;       /* the lists just made: shown from the next frame */
extern uint8_t r_bg[], r_ink[];         /* a text row's paper and ink */

/* view.s */
void vw_home(void);
void vw_clear(void);
void __fastcall__ vw_feed(const uint8_t *from);
void ga_rows(void);
extern uint8_t vw_row, vw_left, ga_from, ga_end, ga_set;
#pragma zpsym("vw_row")
#pragma zpsym("vw_left")
#pragma zpsym("ga_from")
#pragma zpsym("ga_end")
#pragma zpsym("ga_set")

/* spr.s: what stands on the picture */
void spr_init(void);
void spr_build(void);
void spr_frame(void);                   /* view.c: once a frame */
extern uint8_t sp_ball, sp_ball_x, sp_ball_y, sp_shad_y, sp_aim_x, sp_aim_y, sp_pin_h, sp_pin_x, sp_pin_y;
extern uint8_t sp_pose, sp_man_x, sp_man_y, sp_bar, sp_mark_y;
#pragma zpsym("sp_ball")
#pragma zpsym("sp_ball_x")
#pragma zpsym("sp_ball_y")
#pragma zpsym("sp_shad_y")
#pragma zpsym("sp_aim_x")
#pragma zpsym("sp_aim_y")
#pragma zpsym("sp_pin_h")
#pragma zpsym("sp_pin_x")
#pragma zpsym("sp_pin_y")
#pragma zpsym("sp_pose")
#pragma zpsym("sp_man_x")
#pragma zpsym("sp_man_y")
#pragma zpsym("sp_bar")
#pragma zpsym("sp_mark_y")

void scr_commit(void);                  /* scr.c: the rows' colors */
void nst_idle(void);                    /* nstrans.c */
uint8_t __fastcall__ hue(uint8_t c);    /* scr.c: a color as this console shows it */

#endif
