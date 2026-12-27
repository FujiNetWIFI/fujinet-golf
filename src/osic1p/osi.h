/*
 * osi.h -- the Ohio Scientific Challenger 1P (Superboard II) with the
 * FujiNet card: its memory map, the two screen layouts, and what the files
 * of src/osic1p share among themselves (FujiBarrage's src/osic1p/osi.h).
 *
 * The 600 board: a 0.983 MHz 6502, the screen's 1K at $D000 (32 x 32
 * characters, or 64 x 16 with $D800 bit 0), the keyboard matrix at $DF00
 * (write a row select, read the columns, active low both ways), $D800
 * (write only: the layout, the 630's colour, the 600's DAC). A 630 board
 * adds a nibble of colour memory a cell at $D400 and a tone generator. The
 * card: 24K of RAM at $2000-$7FFF, the 610's floppy (the disk the program
 * came from, its overlays: ovl.s) and its FujiBus pipe at $C200 (GETC/PUTC,
 * STATUS/CONTROL, and TICK, a free-running millisecond count). Nothing on
 * a stock C1P drives an interrupt, and the frame (exactly 60 a second)
 * can't be read: the clock is the card's TICK.
 *
 * OSI_LAYOUT is the screen the program draws for (a build each, the boot
 * track picks one): 24, the stock 24 x 24 a TV shows of the 32 x 32, or 48,
 * the Series II's 48 x 12 of the 64 x 16.
 */
#ifndef OSI_H
#define OSI_H

#include <stdint.h>

#define OSI_VRAM   ((uint8_t *)0xD000)
#define OSI_CRAM   ((uint8_t *)0xD400)
#define HUES       0x400                /* a cell's colour is this far past it */
#define OSI_VCTRL  (*(volatile uint8_t *)0xD800)
#define VCTRL_48   0x01
#define VCTRL_CLR  0x02

/* The pipe. Every register is a constant address, read and written by
 * plain LDA and STA: an NMOS 6502's indexed or read-modify-write access also
 * reads, and a read of GETC takes a byte. */
#define PIPE_GETC    (*(volatile uint8_t *)0xC200)
#define PIPE_PUTC    (*(volatile uint8_t *)0xC200)
#define PIPE_STATUS  (*(volatile uint8_t *)0xC201)
#define PIPE_CONTROL (*(volatile uint8_t *)0xC201)
#define PIPE_TICK    (*(volatile uint8_t *)0xC202)
#define ST_AVAIL     0x80
#define ST_TXFULL    0x01
#define CTL_FLUSH    0x08
#define CTL_INFO     0x60       /* the card's settings: 'C' '1', four bytes */
#define PREF_48X12   0x01       /* (the last: CONFIG's screen) */
#define PREF_COLOR   0x02

/* The 630's tone (snd.s): a square wave of 49152 Hz over the divisor */
#define TONE_CONTROL (*(volatile uint8_t *)0xF7E0)

#if OSI_LAYOUT == 48
#define OSI_COLS   48
#define OSI_ROWS   12
#define VFIRST  0x8B            /* the first cell a TV shows */
#define VSTRIDE 64
#define VCTRL_LAYOUT VCTRL_48
#else
#define OSI_COLS   24
#define OSI_ROWS   24
#define VFIRST  0x85
#define VSTRIDE 32
#define VCTRL_LAYOUT 0
#endif

/* The 630's colours: a nibble a cell, bit 0 inverting it, bits 3-1 its red,
 * green and blue. The 630 draws a cell's background as a dim version of its
 * colour, so only HUE_PLAIN is white on black. */
#define HUE_PLAIN   0x00
#define HUE_INVERT  0x01
#define HUE_RED     0x02
#define HUE_GREEN   0x04
#define HUE_YELLOW  0x06
#define HUE_BLUE    0x08
#define HUE_MAGENTA 0x0A
#define HUE_CYAN    0x0C
#define HUE_WHITE   0x0E

#define G_FULL    0xA1          /* the ROM's full block */
#define G_CHECK   0xBB          /* ...and its checker */

/* plat.c */
extern uint8_t osi_color;       /* the 630's colour is on */
extern uint8_t osi_board;       /* a 630 is there (its tone) */
extern uint16_t osi_passes, osi_skip;   /* for a rig */
extern uint8_t osi_stall;
uint16_t osi_ms(void);          /* the card's milliseconds, widened */

/* kb.s: the matrix */
extern uint8_t kb_rows[8];      /* held, a bit a column (1: down) */
extern uint8_t kb_hits[8];      /* went down since input_poll (latched) */
void kb_scan(void);
void kb_tick(void);                 /* kb_scan, if a jiffy has gone by (plat.c) */

/* scr.c */
extern uint8_t scr_up;          /* a text screen is showing */
void osi_clear(void);           /* the whole screen blank */

/* sound.c: a jiffy of sound (the clock) */
void snd_frame(void);

/* ovl.s: the overlay in the window (OVL_ROOM 1, OVL_PLAY 2; 0 none) */
extern uint8_t ovl_now;
extern uint16_t ovl_loads, ovl_ms;      /* for a rig: loads, their time */
void ovl_quiesce(void);         /* nstrans.c: the link's request finishes first */

#endif
