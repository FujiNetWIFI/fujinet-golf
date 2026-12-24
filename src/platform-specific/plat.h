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
#ifdef __APPLE2__
/* The title has keys of the machine's own (hi-res or double hi-res, the
 * kind of screen): plat_title writes its lines, plat_title_key takes a
 * key (1: it was one of them, and the title stays). */
#define PLAT_TITLE
void plat_title(void);
uint8_t __fastcall__ plat_title_key(uint8_t key);
#endif
#ifdef __MSDOS__
/* The title has a key of the PC's own: ESC goes back to the FujiNet lobby
 * (src/msdos/plat.c). */
#define PLAT_TITLE
void plat_title(void);
uint8_t plat_title_key(uint8_t key);
#endif
extern volatile uint8_t vbi_count;  /* +1 each display frame (the script's clock) */

/* what HELLO says this machine is */
#if defined(__ATARI5200__)
#define PLAT_ID   PLAT_ATARI5200
#elif defined(PLAT_IS_ADAM)
#define PLAT_ID   PLAT_ADAM
#elif defined(__APPLE2__)
#define PLAT_ID   PLAT_APPLE2
#elif defined(COCO3)
#define PLAT_ID   PLAT_COCO3
#elif defined(_COCO_BASIC_)
#define PLAT_ID   PLAT_COCO
#elif defined(__MSDOS__)         /* (src/msdos: its three programs) */
#ifdef DOS_VGA
#define PLAT_ID   PLAT_MSDOS_VGA
#elif defined(DOS_JR)
#define PLAT_ID   PLAT_MSDOS_JR
#else
#define PLAT_ID   PLAT_MSDOS
#endif
#else
#define PLAT_ID   PLAT_ATARI
#endif
/* Every byte the link hands over is counted (the Atari: nstream.s as it
 * takes them from its ring; the Adam: nstrans.c from the packets read). */
#define PLAT_CAPS CAP_EXACT

#endif
