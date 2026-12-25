/*
 * nes.h -- the NES's hardware as the client uses it: src/nes/crt0.s (the
 * frame's interrupts, the display modes, the PPU queue), src/nes/view.s
 * (the picture's decoder), src/nes/spr.s (what moves) and the cartridge's
 * banks (src/nes/golf-nes.cfg).
 */
#ifndef NES_H
#define NES_H

#include <stdint.h>

/* the display modes (crt0.s: from the next frame) */
#define DM_OFF   0
#define DM_TEXT  1              /* 24 text rows: the second name table's rows 3-26 */
#define DM_PIC   2              /* the picture, the gap, the words under it */

/* CHR-RAM, in MMC3's 1K units: the picture twice (0-9, 10-19), then */
#define CHR_SPR  20             /* the sprites' 4K ($1000) */
#define CHR_HUD  24             /* the font as the words under the picture have it */
#define CHR_TEXT 28             /* ...and as the text screens have it */

/* the name tables: the picture's, the text's */
#define NT_PIC   0x2000
#define NT_TEXT  0x2400
#define PIC_ROW  2              /* the picture's first name row (18 of them) */
#define HUD_ROW  21             /* the words' (7) */
#define TEXT_ROW 3              /* a text screen's (24) */

/* The PPU queue (crt0.s's ppu_drain): commands of an op (a copy's length,
 * a fill's | 0x80, 0x80 a read and remap), a CHR bank for R0 (0xFF: none),
 * the address (high, low), then the bytes (a fill's one). */
#define Q_NOBANK 0xFF

extern uint8_t qhead, qtail, ppu_direct, mmc3_sel, ppu_off, r6_bank;
extern uint8_t oam_show, oam_next, oam_flip, disp_mode, flip_req, strip_full, pic_next;
#pragma zpsym ("qhead")
#pragma zpsym ("qtail")
#pragma zpsym ("ppu_direct")
#pragma zpsym ("mmc3_sel")
#pragma zpsym ("ppu_off")
#pragma zpsym ("r6_bank")
#pragma zpsym ("oam_show")
#pragma zpsym ("oam_next")
#pragma zpsym ("oam_flip")
#pragma zpsym ("disp_mode")
#pragma zpsym ("flip_req")
#pragma zpsym ("strip_full")
#pragma zpsym ("pic_next")
extern uint8_t nes_region;              /* 0 NTSC, 1 PAL, 2 a Dendy (crt0.s: measured at start-up) */
#pragma zpsym ("nes_region")
extern volatile uint16_t nes_frames;    /* every NMI (frame_count, the 60 Hz clock: plat.h) */
extern uint8_t ppuq[256], oam[256], oam2[256];
extern uint8_t pal_pic[16], pal_hud[16], pal_text[16], pal_spr[16], pal_spr_dirty;
extern uint8_t flip_shirt;              /* the golfer's shirt in the sprites made last */
extern void (*nmi_hook)(void);

void __fastcall__ mmc3_chr(uint16_t rb);    /* CHR register rb & 255 gets bank rb >> 8 (bank.s) */
void __fastcall__ ppu_drain(uint8_t budget);
void __fastcall__ prg_r6(uint8_t bank);

/* the queue's free bytes */
#define Q_ROOM() ((uint8_t)(qtail - qhead - 1))

/* view.s */
extern uint8_t view_done;               /* a picture is whole, and not yet asked to be shown */

/* spr.s: what is on the picture, and the sprites made of it (a page of
 * them: its high byte) */
extern uint8_t sp_ball, sp_ball_y, sp_shade;    /* the ball's size (0: none), row, its shadow's (0xFF: none) */
extern int16_t sp_ball_x, sp_aim_x, sp_pin_x, sp_man_x;
extern uint8_t sp_aim_y;                        /* 0xFF: none */
extern uint8_t sp_pin_y, sp_pin_h;              /* 0: none */
extern uint8_t sp_pose, sp_man_y, sp_shirt;     /* 0xFF: none */
extern uint8_t sp_bar, sp_level, sp_mark;       /* 0: none; the mark 0x80: none */
uint8_t spr_build(void);
extern uint8_t spr_dirty;
void spr_frame(void);                   /* view.c: once a frame */

extern const uint8_t nes_shirts[8];     /* gen/nes: server/cmd/nesgen */
extern const uint8_t nes_font[512];     /* (these two in the ART bank) */
extern const uint8_t nes_spr[4096];
#define ART_BANK 1

void nst_idle(void);                    /* nstrans.c */

/* what scr.c lends the words under the picture */
void nes_put(uint16_t addr, const uint8_t *cells, uint8_t n);
uint8_t nes_cell(char c, uint8_t form);
void nes_fill(uint16_t addr, uint8_t cell, uint8_t n);

#endif
