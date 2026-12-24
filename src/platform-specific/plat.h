/* plat.h -- start-up, the 60 Hz jiffy clock, randomness and quitting. */
#ifndef PLAT_H
#define PLAT_H

#include <stdint.h>

void plat_init(void);
void plat_quit(void);

/* Jiffies since boot (60 a second; a 50 Hz machine counts every fifth twice). */
extern uint16_t frame_count;

/* Wait for the next frame. */
void frame_wait(void);

uint8_t plat_rand(void);
uint8_t plat_hz(void);          /* 50 or 60: the display's frames a second */
#if defined(__ATARI5200__)
#define NAME_WHEEL              /* no keyboard: the name from a letter wheel (menus.c) */
#endif
extern volatile uint8_t vbi_count;  /* +1 each display frame (the script's clock) */

/* what HELLO says this machine is */
#if defined(__ATARI5200__)
#define PLAT_ID   PLAT_ATARI5200
#else
#define PLAT_ID   PLAT_ATARI
#endif
#define PLAT_CAPS CAP_EXACT       /* nstream.s counts every byte it takes from the ring */

#endif
