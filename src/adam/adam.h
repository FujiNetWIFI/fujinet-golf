/*
 * adam.h -- the Coleco Adam: what its own files share (plat.c, input.c,
 * nstrans.c, eoscall.asm). The VDP, its frame interrupt and the lock are
 * src/tms9918/tms.asm's; from FujiBarrage's src/adam.
 */
#ifndef ADAM_H
#define ADAM_H

#include <stdint.h>

extern volatile uint8_t vdp_busy, vdp_pend;
void vdp_catch_up(void);
extern uint8_t nmi_pal;         /* a 50 Hz machine: every fifth frame counts twice */

/* eoscall.asm */
extern uint8_t joy_ctl[4];      /* controller 1: stick, left fire, right fire, keypad code */
void eos_kbd_start(void);       /* ask the keyboard for a character */
uint8_t eos_kbd_end(void);      /* 0 none yet, 1 failed (ask again), else the character */
void joy_read(void);            /* controller 1 into joy_ctl, read from its port */

uint8_t plat_net_probe(void);

#endif
