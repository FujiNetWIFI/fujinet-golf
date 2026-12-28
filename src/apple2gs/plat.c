/*
 * plat.c -- the Apple IIgs's start-up, clock and way out (src/apple2/
 * plat.c's counterpart: GOLFG is the third program on the Apple II's disk,
 * which the loader picks on a IIgs).
 *
 * The game's loop is one pass a jiffy: when a pass took longer, frame_wait
 * returns at once; a long stall (a SmartPort call, an appkey) is let go
 * rather than raced after. What moved on the picture is drawn once a pass,
 * here.
 */
#include <apple2.h>
#include <stdlib.h>
#include "plat.h"
#include "scr.h"
#include "input.h"
#include "sound.h"
#include "nstrans.h"
#include "view.h"
#include "a2.h"
#include "gs.h"

#define CATCH_UP 30             /* jiffies behind: past this (a stall), let them go */
#define MAX_SKIP 4              /* passes without waiting, at most, when behind */

uint8_t vbl_pal(void);
extern uint8_t clk_pal;

uint8_t a2_flags;

static uint16_t seed = 0x1234;

/* kept in DATA: the constructor runs before BSS is cleared */
static uint8_t boot_flags = 0;

#define DEVCNT   (*(volatile uint8_t *)0xBF31)
#define DEVLST   ((volatile uint8_t *)0xBF32)
#define DEVADR32 (*(volatile uint16_t *)0xBF26)      /* slot 3, drive 2 */
#define NODEV    (*(volatile uint16_t *)0xBF10)
#define HANDOFF  ((volatile uint8_t *)0x0300)

/* ---- start-up, once: a constructor (before main, before BSS is cleared
 * and the language card's code copied: nothing here may write BSS), in
 * the ONCE segment, which BSS takes over after. ----------------------- */
#pragma code-name (push, "ONCE")
#pragma rodata-name (push, "ONCE")
#pragma static-locals (push, off)

/* /RAM lives in bank 1, where the screen and the engine are: unplug it
 * (ProDOS TN #8). */
static void ram_off(void)
{
    uint8_t i, j;
    if (DEVADR32 == NODEV)
        return;
    for (i = DEVCNT + 1; i--;) {
        if ((DEVLST[i] & 0xF0) == 0xB0) {
            for (j = i; j < DEVCNT; ++j)
                DEVLST[j] = DEVLST[j + 1];
            DEVLST[DEVCNT] = 0;
            --DEVCNT;
            DEVADR32 = NODEV;
            return;
        }
    }
}

void plat_boot(void)
{
    if (HANDOFF[0] == 'G' && HANDOFF[1] == 'F')
        boot_flags = HANDOFF[2];
    ram_off();
    *(volatile uint8_t *)0xC000 = 0;    /* 80STORE off: main memory's own pages */
    *(volatile uint8_t *)0xC054 = 0;
    boot_flags |= A2F_GS | A2F_CAN | A2F_IIGS;
}

#pragma static-locals (pop)
#pragma rodata-name (pop)
#pragma code-name (pop)

void plat_init(void)
{
    a2_flags = boot_flags;
    clk_pal = vbl_pal();
    clk_init(1);
    gs_setup();
    snd_init();
    input_init();
    view_init();                /* (the engine's tables: the text screens are its too) */
    scr_init();
}

void plat_quit(void)
{
    nst_close();
    snd_stop();
    text_on();
    HANDOFF[0] = 0;             /* (the next start: the machine's own again) */
    exit(0);
}

/* another of the disk's programs: hi-res or double hi-res */
void plat_switch(uint8_t flags)
{
    nst_close();
    snd_stop();
    chain(flags | A2F_ASKED);
}

void frame_wait(void)
{
    static uint16_t seen;
    static uint8_t skipped;     /* passes since the last that waited */
    uint16_t d;
    ov_flush();
    scr_flush();
    if (ov_busy)
        --ov_busy;
    frame_tick();
    d = frame_count - seen;
    if (d > CATCH_UP) {         /* a stall (a SmartPort call, an appkey): let it go */
        seen = frame_count - 1;
        d = 1;
    }
    seed += frame_count;
    if (d >= 2 && skipped < MAX_SKIP) {
        ++skipped;
        ++seen;                 /* behind: a pass with no waiting */
        return;
    }
    skipped = 0;
    while (frame_count == seen)
        frame_tick();
    ++seen;
}

uint8_t plat_rand(void)
{
    seed ^= seed << 7;
    seed ^= seed >> 9;
    seed ^= seed << 8;
    return (uint8_t)seed;
}

uint8_t plat_hz(void)
{
    return clk_pal ? 50 : 60;
}
