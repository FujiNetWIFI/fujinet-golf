/*
 * sms.h -- the Sega Master System as the client uses it: src/sms/map.asm
 * (slot 2), vdp.asm (the chip's memory), smsint.asm (the frame), view.asm
 * (the picture's decoder), spr.asm (what moves), text.asm (the letters).
 *
 * The chip's 448 tiles, while the picture shows: 310 the pictures', 96 the
 * letters round it, 42 the sprites'; while a screen of words shows, 384 of
 * them are its font, and the picture's come back from the cartridge's RAM.
 */
#ifndef SMS_H
#define SMS_H

#include <stdint.h>

/* the chip's memory */
#define VR_NAMES  0x3800
#define VR_SAT    0x3F00

/* its register 1: the display on or off, the frame's interrupt on */
#define R1_ON     0xE0
#define R1_OFF    0xA0

/* vdp.asm's writers: va_addr the address, va_src the bytes, va_len their
 * count; va_val va_fill's byte. Safe with the display on. */
extern uint16_t va_addr, va_len;
extern const uint8_t *va_src;
extern uint8_t va_val;
void va_write(void);
void va_fill(void);
void va_cram(void);                     /* va_addr = the color (0-31) */
void vdp_reg(uint8_t reg, uint8_t val);

void sms_map_init(void);
uint8_t sms_ram_ok(void);
void sms_int_init(void);
uint8_t sms_pal_probe(void);
extern uint8_t nmi_pal;                 /* a 50 Hz console */
extern volatile uint8_t sat_req, flip_req;      /* the next blank: the sprites; a picture with them */
extern uint8_t sp_seat;

/* view.asm */
extern uint8_t view_done;               /* a picture is whole, and not yet asked to be shown */
extern uint8_t view_dry;                /* a screen of words has the chip's memory */
extern uint8_t vw_over, vw_short;
void vw_init(void);
void vw_settle(void);
void vw_dark(void);
void vw_upload(void);

/* spr.asm: what is on the picture */
extern uint8_t sp_ball, sp_ball_y, sp_shade;    /* the ball's size (0: none), row, its shadow's (0xFF: none) */
extern int16_t sp_ball_x, sp_aim_x, sp_pin_x, sp_man_x;
extern uint8_t sp_aim_y;                        /* 0xFF: none */
extern uint8_t sp_pin_y, sp_pin_h;              /* 0: none */
extern uint8_t sp_pose, sp_man_y, sp_shirt;     /* 0xFF: none */
extern uint8_t sp_bar, sp_level, sp_mark;       /* 0: none; the mark 0x80: none */
void sp_build(void);
void sp_gauge(void);
void sp_load(void);
void sp_none(void);
void spr_frame(void);                   /* smsview.c: once a frame */
extern uint8_t spr_hold;                /* none until the next picture is up */

/* text.asm */
void hud_init(void);
void hud_load(void);
void tx_font(void);

extern const uint8_t st_pic_pal[32], st_text_pal[32], st_text_rows[13], st_codes[128];

void nst_idle(void);                    /* nstrans.c */

#endif
