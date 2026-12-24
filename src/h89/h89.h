/*
 * h89.h -- the Heathkit H89's console and clock (h89io.asm), its FujiNet
 * card (fbport.c), and what the H89 files share among themselves. From
 * FujiBarrage's src/h89 (FujiBlast's and M.U.L.E.'s before).
 */
#ifndef H89_H
#define H89_H

#include <stdint.h>

#define TX_RING 128             /* h89io.asm's TXN */

/* h89io.asm */
uint8_t con_install(void);
void con_remove(void);
void con_put(uint8_t chr) __z88dk_fastcall;
uint8_t con_free(void);
uint8_t con_flushed(void);
uint8_t con_idle(void);         /* flushed, and the 8250 has sent its last bit */
void con_pump(void);
void con_wait(uint8_t jiffy) __z88dk_fastcall;   /* ...until frame_count's low byte is not `jiffy` */
int kbd_get(void);
uint16_t ticks_now(void);
uint8_t con_rate(void);         /* the 8250's divisor: 12 is 9600 baud, 6 19200 (0: not one byte) */
void con_set_rate(uint8_t divisor) __z88dk_fastcall;
void os_print(const char *text) __z88dk_fastcall;   /* a '$'-ended string */
void os_exit(void);
extern uint16_t tx_count;       /* bytes sent to the terminal (the rigs read it) */
extern uint8_t tx_held;         /* an XOFF has come */
extern uint8_t kbd_fire_at;     /* the jiffy (frame_count's low byte) the last SPACE came in */

/* fbport.c: the card's 82C55, polled */
#define PPI_A    0xD0
#define PPI_C    0xD2
#define PPI_CTRL 0xD3
void fb_putc(uint8_t chr);
uint8_t fb_ready(void);
uint8_t fb_getc(void);
void fb_sent(void);
uint8_t fb_stuck(void);         /* the card stopped taking bytes */
uint8_t plat_net_probe(void);   /* 1: an 82C55 is there */

/* plat.c */
void h89_frame(void);           /* what changed, out to the terminal: once a pass */
void plat_shutdown(void);
void snd_toggle_mute(void);
extern uint16_t h89_passes, h89_skip, h89_drawn;    /* (the rigs read these) */
extern uint8_t h89_stall;
extern uint8_t h89_idle;        /* the screen is all sent */

#endif
