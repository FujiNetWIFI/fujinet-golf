/*
 * plat.c -- Apple II start-up, the 60 Hz clock and quitting (FujiBarrage's,
 * from FujiBlast's and M.U.L.E.'s).
 *
 * Two programs: GOLFH (hi-res) runs on any Apple II with 64K; GOLFD
 * (-DDHGR: double hi-res) needs a 128K //e, a //c or a IIgs, and has the
 * auxiliary memory's half of the hi-res page (/RAM is unplugged). The
 * loader (tools/a2loader) picks one, and leaves at $0300 what it found:
 * a2_flags.
 *
 * The clock is lowlevel.s's frame_tick: a Mockingboard's timer when there
 * is one, else the vertical blank; a II or II+ has neither, and counts its
 * own passes. The game's loop is one pass a jiffy: when a pass took longer,
 * frame_wait returns at once, as the Atari's does; a long stall (a
 * SmartPort call, an appkey) is let go rather than raced after. What moved
 * on the picture is drawn once a pass, here.
 */
#ifdef __APPLE2__

#include <apple2.h>
#include <stdlib.h>
#include "plat.h"
#include "scr.h"
#include "input.h"
#include "sound.h"
#include "nstrans.h"
#include "view.h"
#include "a2.h"

#define CATCH_UP 30             /* jiffies behind: past this (a stall), let them go */
#ifndef PAD_PASS
/* clock 4: a pass's wait, in 256 cycles. Measured in MAME's II+ (tools/
 * a2sim, `frames`): a pass's own work is about 2100 cycles (and a status
 * asked of the FujiNet every other pass, which no emulator times: some
 * thousands), and 5100 while the gauge is up. */
#define PAD_PASS  44
#define PAD_GAUGE 46            /* ...while the gauge moves */
#endif
#define MAX_SKIP 4              /* passes without drawing, at most, when behind */

void jiffy(void);               /* lowlevel.s */
uint8_t vbl_pal(void);
extern uint8_t clk_pal;

uint8_t a2_flags;

static uint16_t seed = 0x1234;

/* kept in DATA: the constructor runs before BSS is cleared */
static uint8_t boot_mode = 0xFF;
static uint8_t boot_flags = 0;

#define MACHID   (*(volatile uint8_t *)0xBF98)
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

#ifdef DHGR
/* A message on the text screen, then back to ProDOS. */
static void fail(const char *s)
{
    uint8_t *p = (uint8_t *)0x0400, i;
    for (i = 0; i < 40; ++i)
        p[i] = ' ' | 0x80;
    for (i = 0; s[i] && i < 40; ++i)
        p[i] = s[i] | 0x80;
    *(volatile uint8_t *)0xC051 = 0;
    while (!(*(volatile uint8_t *)0xC000 & 0x80))
        ;
    *(volatile uint8_t *)0xC010 = 0;
    exit(1);
}

/* /RAM lives in the auxiliary memory: unplug it (ProDOS TN #8). */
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
#endif

void plat_boot(void)
{
    uint8_t t = get_ostype();
    if (HANDOFF[0] == 'G' && HANDOFF[1] == 'F')
        boot_flags = HANDOFF[2];
#ifdef DHGR
    if (t < APPLE_IIE || (MACHID & 0x30) != 0x30)
        fail("DOUBLE HI-RES NEEDS A 128K //E, //C, IIGS");
    *(volatile uint8_t *)0xC001 = 0;    /* 80STORE on: PAGE2 picks the page's half */
    *(volatile uint8_t *)0xC057 = 0;    /* ...of the hi-res page as well */
    *(volatile uint8_t *)0xC054 = 0;
    ram_off();
    boot_flags = (boot_flags & ~A2F_GS) | A2F_DHGR | A2F_CAN;
#else
    *(volatile uint8_t *)0xC000 = 0;    /* 80STORE off */
    boot_flags &= ~(A2F_DHGR | A2F_GS);
    if (t >= APPLE_IIE && (MACHID & 0x30) == 0x30)
        boot_flags |= A2F_CAN;
#endif
    /* the clock when there is no Mockingboard: the blank's flag, or none */
    boot_mode = t >= APPLE_IIGS ? 1 : t >= APPLE_IIC ? 2 : t >= APPLE_IIE ? 0 : 4;
}

#pragma static-locals (pop)
#pragma rodata-name (pop)
#pragma code-name (pop)

void plat_init(void)
{
    a2_flags = boot_flags;
#ifdef FORCE_CLK                        /* (a test build: one clock, whatever is there) */
    mb_detect();
    clk_init(FORCE_CLK);
#else
    clk_init(mb_detect() ? 3 : boot_mode);
#endif
    if (clk_mode < 2)
        clk_pal = vbl_pal();
    snd_init();
    input_init();
    scr_init();
}

void plat_quit(void)
{
    nst_close();
    text_on();
    HANDOFF[0] = 0;             /* (the next start: the machine's own again) */
    exit(0);
}

/* another program: hi-res, double hi-res or the IIgs's, a colour screen or
 * one of one colour (hi-res's fills differ) */
void plat_switch(uint8_t flags)
{
    nst_close();
    snd_stop();
    chain(flags | A2F_ASKED | (a2_flags & A2F_CAN));
}

void frame_wait(void)
{
    static uint16_t seen;
    static uint8_t skipped;     /* passes since the last drawn */
    uint16_t d;
    ov_flush();
    frame_tick();
    if (clk_mode == 4) {
        /* No clock (a II or II+ with no Mockingboard): a pass is a jiffy,
         * and is made to last about one by waiting out what a pass's work
         * leaves of 17030 cycles. While the swing gauge moves the passes
         * are all alike (A2_STEADY: nothing asked of the link), so it
         * rises and falls evenly, which is what a swing is timed by. */
        spin(ov_busy ? PAD_GAUGE : PAD_PASS);
        if (ov_busy)
            --ov_busy;
        jiffy();
        seed += frame_count;
        return;
    }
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

/* ---- the title's own keys ---- */
#include "scr.h"

static void title_lines(void)
{
    scr_text(21, 3, "ESC: QUIT");
#ifdef DHGR
    scr_text(22, 3, "H: HI-RES (NOW DOUBLE HI-RES)     ");
    if (a2_flags & A2F_IIGS)
        scr_text(23, 3, "G: SUPER HI-RES");
#else
    scr_clear_row(22);
    scr_clear_row(23);
    if (a2_flags & A2F_IIGS)
        scr_text(22, 3, "D: DOUBLE HI-RES  G: SUPER HI-RES");
    else if (a2_flags & A2F_CAN)
        scr_text(22, 3, "D: DOUBLE HI-RES (NOW HI-RES)");
    scr_text(23, 3, a2_flags & A2F_MONO ? "C: A COLOUR SCREEN (NOW ONE COLOUR)" : "C: A ONE-COLOUR SCREEN (NOW COLOUR)");
#endif
}

void plat_title(void)
{
    title_lines();
}

uint8_t __fastcall__ plat_title_key(uint8_t key)
{
    if (key == KEY_ESC)
        plat_quit();
    if (key == 'G' && (a2_flags & A2F_IIGS)) {
        plat_switch(A2F_GS);
        return 1;
    }
#ifdef DHGR
    if (key == 'H') {
        plat_switch(0);
        return 1;
    }
#else
    if (key == 'D' && (a2_flags & A2F_CAN)) {
        plat_switch(A2F_DHGR);
        return 1;
    }
    if (key == 'C') {                   /* the fills, and what HELLO says of them */
        a2_flags ^= A2F_MONO;
        view_init();
        title_lines();
        return 1;
    }
#endif
    return 0;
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

#endif
