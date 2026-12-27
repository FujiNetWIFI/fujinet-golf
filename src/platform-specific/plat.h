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
#if defined(__ATARI5200__) || defined(__NES__) || defined(__SMS__) || defined(__ATARI7800__)
#define NAME_WHEEL              /* no keyboard: the name from a letter wheel (menus.c) */
#endif
#ifdef APPLE2GS
#define OWN_TITLE               /* its title is a picture: src/apple2gs/title.c, not menus.c */
#ifdef TEST_SCENES
#define TEST_TOUR               /* (its rig's: src/apple2gs/gstest.c) */
uint8_t test_tour(void);
#endif
#elif defined(__APPLE2__)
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
#ifdef __SPECTRUM__
/* The title has a key of the Spectrum's own: BREAK goes back to the FujiNet
 * card's CONFIG (src/zxspectrum/plat.c). */
#define PLAT_TITLE
void plat_title(void);
uint8_t plat_title_key(uint8_t key);
#define CREDIT_FIRST            /* (net.c: the link and the decoder take turns) */
#ifdef TEST_SCENES
#define TEST_TOUR               /* (a rig's pictures: src/zxspectrum/ztest.c) */
uint8_t test_tour(void);
#endif
#endif
#if defined(__NES__) || defined(__ATARI7800__)    /* (its tune) */
#define PLAT_TITLE
void plat_title(void);
#define plat_title_key(key) 0
#define CREDIT_FIRST            /* (net.c: the next bytes set off while these are decoded) */
#endif
#ifdef __SMS__                  /* (its tune; 2 and Pause: the cartridge's CONFIG, src/sms/plat.c) */
#define PLAT_TITLE
void plat_title(void);
uint8_t plat_title_key(uint8_t key);
#define CREDIT_FIRST            /* (net.c: the next bytes set off while these are decoded) */
#endif
#if (defined(__NES__) || defined(__SMS__) || defined(__ATARI7800__)) && defined(TEST_SCENES)
#define TEST_TOUR               /* (the rig's own scenes: src/nes/nestest.c, src/sms/smstest.c, src/atari7800/a78test.c) */
uint8_t test_tour(void);
#endif
extern volatile uint8_t vbi_count;  /* +1 each display frame (the script's clock) */
#ifdef __H89__
/* The H89's keys come down a serial line into an interrupt (src/h89/
 * h89io.asm), which notes the jiffy the swing's key came in: the gauge is
 * read as it stood then (play.c), not when a pass got round to the key. */
extern uint8_t kbd_fire_at;
#define PLAT_FIRE_AT kbd_fire_at
/* Its test disk is also for a person at a real machine (src/h89/tour.c):
 * while the test build waits for a rig, the platform is asked each pass
 * whether it has shown its own tour (1: on to the game). */
#define TEST_TOUR
uint8_t test_tour(void);
#endif

#ifdef __OSIC1P__
/* The C1P's keys are read once a jiffy, late when a pass is long: the
 * jiffy the button was seen down in is kept (src/osic1p/input.c). The
 * title has a key of its own: ESC, back to CONFIG. */
extern uint8_t kbd_fire_at;
#define PLAT_FIRE_AT kbd_fire_at
uint8_t __fastcall__ plat_title_key(uint8_t key);
#endif

/* what HELLO says this machine is */
#if defined(__ATARI5200__)
#define PLAT_ID   PLAT_ATARI5200
#elif defined(PLAT_IS_ADAM)
#define PLAT_ID   PLAT_ADAM
#elif defined(APPLE2GS)
#define PLAT_ID   PLAT_APPLE2GS
#elif defined(__APPLE2__)
#define PLAT_ID   PLAT_APPLE2
#elif defined(COCO3)
#define PLAT_ID   PLAT_COCO3
#elif defined(_COCO_BASIC_)
#define PLAT_ID   PLAT_COCO
#elif defined(__H89__)
#define PLAT_ID   PLAT_H89
#elif defined(__SPECTRUM__)
#define PLAT_ID   PLAT_ZXSPECTRUM
#elif defined(__OSIC1P__)
#define PLAT_ID   PLAT_OSIC1P
#elif defined(__NES__)
#define PLAT_ID   PLAT_NES
#elif defined(__SMS__)
#define PLAT_ID   PLAT_SMS
#elif defined(__ATARI7800__)
#define PLAT_ID   PLAT_ATARI7800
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
#if defined(__H89__) || defined(__OSIC1P__)    /* (no ornament: every cell is a byte down a serial line) */
#define PLAT_CAPS (CAP_EXACT | CAP_PLAIN)
#else
#define PLAT_CAPS CAP_EXACT
#endif

#endif
