/*
 * sound.c -- FujiNet Golf's sounds as POKEY steps (snd.s): AUDF, AUDC, frames.
 * AUDF at the 64 kHz clock: 63921 / (2 (N + 1)) Hz. AUDC: $A0 a pure tone,
 * $80 noise, $C0 a buzz, $20 a rumble; the low nibble the volume.
 *
 * Two slots only: netstream clocks the serial port with POKEY's voices 3
 * and 4. (The 7800's link is a mailbox: its title has a tune, on slots 2
 * and 3.) Slot 0 is the shot's sounds, slot 1 the screens'.
 */
#include <string.h>
#ifdef __ATARI7800__
#include "a78.h"
#define AUDCTL (*(volatile uint8_t *)0x0458)
#define SKCTL  (*(volatile uint8_t *)0x045F)
extern const uint8_t t_title1[], t_title2[];    /* tools/atari7800/mksnd.py */
#else
#include "atari.h"
#endif
#include "sound.h"
#include "proto.h"

extern uint8_t snd_ptr[8];
#pragma zpsym("snd_ptr")
extern uint8_t snd_left[8], snd_all, snd_ctl, snd_f[8], snd_c[8], snd_mute, snd_pal;

#define END 0, 0, 0

/* the shot */
static const uint8_t s_hit[]    = { 6, 0x8C, 1, 30, 0xCA, 1, 60, 0xC8, 2, 90, 0xC5, 2, 140, 0xC3, 3, END };  /* a crack */
static const uint8_t s_putt[]   = { 40, 0xA8, 1, 80, 0xC4, 2, END };                                        /* a tap */
static const uint8_t s_bounce[] = { 180, 0xC7, 2, 220, 0xC4, 2, 250, 0xC2, 2, END };                        /* a thud */
static const uint8_t s_sand[]   = { 20, 0x88, 2, 30, 0x86, 3, 40, 0x84, 4, 50, 0x82, 5, END };              /* a puff */
static const uint8_t s_splash[] = { 4, 0x8C, 2, 8, 0x8C, 3, 14, 0x8A, 4, 22, 0x88, 5, 34, 0x86, 6,
                                    50, 0x84, 8, 70, 0x82, 10, END };
static const uint8_t s_tree[]   = { 100, 0xC8, 2, 10, 0x86, 3, 140, 0xC6, 2, 14, 0x84, 4, 20, 0x82, 6, END };  /* a knock, leaves */
static const uint8_t s_cup[]    = { 60, 0xA8, 2, 90, 0xA6, 2, 60, 0xA8, 2, 120, 0xA6, 3, 80, 0xA4, 3,
                                    40, 0xAA, 4, 30, 0xAC, 6, 30, 0xA8, 6, 30, 0xA4, 6, END };              /* a rattle, a chime */
/* the screens */
static const uint8_t s_tick[]   = { 60, 0xA6, 1, END };
static const uint8_t s_select[] = { 47, 0xA8, 3, END };
static const uint8_t s_go[]     = { 47, 0xAA, 6, 35, 0xAA, 6, 29, 0xAA, 12, END };
static const uint8_t s_error[]  = { 200, 0xC8, 10, END };
static const uint8_t s_turn[]   = { 60, 0xA9, 5, 47, 0xAA, 5, 40, 0xAB, 5, 30, 0xAE, 8, 30, 0xAA, 5, 30, 0xA6, 4, END };

static void play(uint8_t slot, const uint8_t *s)
{
    uint8_t x = slot * 2;
    snd_ptr[x + 1] = 0;             /* the VBI leaves it alone meanwhile */
    snd_left[x] = 0;
    snd_ptr[x] = (uint8_t)(uint16_t)s;
    snd_ptr[x + 1] = (uint16_t)s >> 8;
}

void snd_init(void)
{
    memset(snd_c, 0, sizeof(snd_c));
#ifdef __ATARI7800__
    SKCTL = 0;
    AUDCTL = 0;
    SKCTL = 3;
    snd_all = 1;                        /* (all four voices are ours) */
    snd_pal = !m_ntsc;
#else
    snd_pal = (GTIA_PAL & 0x0E) == 0;   /* GTIA: 1 on NTSC, 0 on PAL */
#endif
}

static const uint8_t *const shot[] = { 0, s_hit, s_putt, s_bounce, s_sand, s_splash, s_tree, s_cup, 0 };
static const uint8_t *const ui[5] = { s_tick, s_select, s_go, s_error, s_turn };

#ifdef __ATARI7800__
static void quiet(void)
{
    snd_ptr[5] = snd_ptr[7] = 0;
}

void snd_tune(void)
{
    play(2, t_title1);
    play(3, t_title2);
}
#endif

void snd_cue(uint8_t id, uint8_t size)
{
    (void)size;
    if (id >= UI_TICK) {
#ifdef __ATARI7800__
        if (id == UI_GO)
            quiet();
#endif
        id -= UI_TICK;
        if (id < 5)
            play(1, ui[id]);
        return;
    }
    if (id < sizeof(shot) / sizeof(shot[0]) && shot[id])
        play(0, shot[id]);
}

void snd_stop(void)
{
    snd_ptr[1] = snd_ptr[3] = 0;
#ifdef __ATARI7800__
    quiet();
#endif
    memset(snd_c, 0, sizeof(snd_c));
}
