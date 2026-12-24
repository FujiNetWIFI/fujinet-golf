/*
 * stats.c -- the speed rig's (STATS=1 builds only, in src/test.c's place:
 * tools/msdos/build.mk, tools/dosrig/86box.sh). 86Box keeps a real 8088's
 * time; MAME's runs two or three times too fast, so nothing timed there
 * counts. The clock is the PIT itself (mode 2 in these builds: a count down
 * by one a tick of 0.838 us), with the ticks of the interrupts so far
 * (timer.asm's tick_base).
 *
 * With TEST=1 (no link, no rig to poke a scene in): the fixture's scenes
 * are drawn, the things put on them, a swing's gauge run and the fixture's
 * drive played, each timed, and A:\LAG.TXT says what each cost:
 *
 *   FEEDn t       scene n (1 the tee, 5 a fairway, 4 the map) from its
 *                 bytes: view_begin, view_feed, nothing else going on
 *   CARD t        a text screen takes the picture's place (scr_begin)
 *   BACK t        the picture again from what is kept (view_show: the
 *                 words, scene 1)
 *   THINGS t      the pin, the golfer and the ball going on (ov_flush)
 *   POSEn t       the golfer in pose n where he stands (ov_flush)
 *   BALL t        the ball and its shadow moved (ov_flush)
 *   BARON t       the gauge coming on whole (ov_flush); BAROFF t: off
 *   RISE p j l    the gauge filled a row a pass, the pose changed at 20 and
 *                 at 60 as the game does: passes, the jiffies they took,
 *                 the passes that did not wait (plat_late)
 *   CLOCK t       ...and those jiffies by the PIT (16.7 each: the clock's
 *                 own check)
 *   FALL p j l    the mark falling a row a pass, from the top to the bottom
 *   DRIVE p j l   the fixture's drive (src/test.c's scene 1 + 16) from the
 *                 script's start to its end: passes, jiffies, late passes
 *
 * t is milliseconds and tenths. Then A:\PROF.BIN: where the timer found
 * the CPU while scene 1 was drawn sixteen times more (PROF_WHAT 2: during
 * the gauge and the drive instead; tools/dosrig/prof86.py), and
 * A:\SCREEN.BIN: the screen's memory with scene 1 and its things on it
 * (86box.sh holds it to the fixture's bytes). The screen is then left with
 * the gauge on it, for a picture of it.
 *
 * Without TEST (86box.sh LIVE=1): the game plays by itself (the host's
 * button while it sits in the waiting room, play.c's play_auto) and every
 * 600 jiffies a line goes on A:\STATS.TXT: jiffies, passes that did not
 * wait, resyncs, the link's counters (replies bad, never came, resends,
 * reads lost), the bytes the UART lost and received, the phase, the hole.
 */
#ifdef STATS

#include <string.h>
#include <stdlib.h>
#include <dos.h>
#include <i86.h>
#include <conio.h>
#include <fcntl.h>
#include <io.h>
#include "game.h"
#include "view.h"
#include "plat.h"
#include "scr.h"
#include "input.h"
#include "msdos.h"
#include "vw.h"

#define PIT_60HZ 19886u         /* (plat.c's) */
#define PIT_TICK (PIT_60HZ / SND_SUB)

uint16_t prof_hist[512], prof_other, prof_uart;     /* (timer.asm counts them) */
uint16_t code_seg, uart_seg;
volatile uint8_t prof_off = 1;  /* only while a part is being profiled */
volatile uint32_t tick_base;    /* PIT ticks at the last interrupt (timer.asm) */
extern void __far fb_isr(void);
#pragma aux fb_isr "_*"
uint16_t getcs(void);
#pragma aux getcs = "mov ax, cs" value [ax];
extern uint16_t plat_late;

/* plat_init's, before the timer is ours */
void stats_init(void)
{
    code_seg = getcs();
    uart_seg = FP_SEG((void __far *)fb_isr);
}

uint32_t prof_ticks(void)
{
    uint16_t c;
    uint32_t b;
    _disable();
    outp(0x43, 0x00);           /* latch channel 0 */
    c = inp(0x40);
    c |= inp(0x40) << 8;
    b = tick_base;
    outp(0x20, 0x0A);           /* a tick due, not yet counted */
    if (inp(0x20) & 1)
        b += PIT_TICK;
    _enable();
    return b + (PIT_TICK - c);
}

static char *num(char *p, uint32_t n)
{
    char b[11], *q = b + 10;
    *q = 0;
    do {
        *--q = (char)('0' + (uint8_t)(n % 10));
        n /= 10;
    } while (n);
    while (*q)
        *p++ = *q++;
    return p;
}

#ifdef TEST_SCENES
#include "fixture.h"

#ifndef PROF_WHAT
#define PROF_WHAT 1
#endif

static char text[640], *tp = text;

static void word(const char *s)
{
    while (*s)
        *tp++ = *s++;
    *tp++ = ' ';
}

static void eol(void)
{
    tp[-1] = '\r';
    *tp++ = '\n';
}

/* PIT ticks as milliseconds and tenths (1193.18 ticks a millisecond) */
static void ms(const char *name, uint32_t t)
{
    t = t * 100 / 11932u;       /* (tenths; good for 36 s) */
    word(name);
    tp = num(tp, t / 10);
    *tp++ = '.';
    *tp++ = (char)('0' + (uint8_t)(t % 10));
    *tp++ = ' ';
    eol();
}

static void three(const char *name, uint16_t a, uint16_t b, uint16_t c)
{
    word(name);
    tp = num(tp, a);
    *tp++ = ' ';
    tp = num(tp, b);
    *tp++ = ' ';
    tp = num(tp, c);
    *tp++ = ' ';
    eol();
}

/* scene n of the fixture from its bytes, as the link feeds them but all at
 * once: the ticks it took */
static uint32_t feed(uint8_t n)
{
    const uint8_t *p = fx_scenes[n];
    uint16_t len = fx_lens[n], off;
    uint8_t k;
    uint32_t t = prof_ticks();
    view_begin(n + 1);
    for (off = 0; off < len; off += k) {
        k = len - off > 121 ? 121 : (uint8_t)(len - off);
        view_feed(p + off, k);
    }
    return prof_ticks() - t;
}

static uint32_t flush(void)
{
    uint32_t t = prof_ticks();
    ov_flush();
    return prof_ticks() - t;
}

/* passes till one waits: the jiffies fallen behind are let go */
static void settle(void)
{
    uint16_t l;
    uint8_t n = 0;
    do {
        l = plat_late;
        tick();
    } while (plat_late != l && ++n < 100);
}

static uint16_t bx;
static uint8_t by;

static void things(void)
{
    bx = view_hdr[SN_BALLX] | view_hdr[SN_BALLX + 1] << 8;
    by = view_hdr[SN_BALLY];
    pm_pin(view_hdr[SN_PINX] | view_hdr[SN_PINX + 1] << 8, view_hdr[SN_PINY], view_hdr[SN_PINH]);
    pm_ball(bx, by, 2, 0xFF);
    pm_golfer(0, bx, by);
}

static void file(const char *name, const void __far *p, unsigned n, const void __far *q, unsigned m)
{
    unsigned w;
    int fd;
    if (_dos_creat(name, _A_NORMAL, &fd))
        return;
    _dos_write(fd, p, n, &w);
    if (m)
        _dos_write(fd, q, m, &w);
    _dos_close(fd);
}

void test_check(void)
{
    static const uint8_t pose_at[5] = { 1, 2, 3, 4, 0 };
    static char pose_name[] = "POSE0";
    uint32_t t;
    uint16_t j, l, n, off, tail[2];
    int16_t c;
    uint8_t k;

    settle();
    hud_text(0, 1, "SPEED RIG: " THIS_PROG);
    hud_text(1, 1, "YOUR SHOT 1");
    hud_text(2, 1, "CLUB 1W  250 YARDS");
    hud_text(3, 1, "ARROWS: AIM, CLUB  SPACE: SWING  M: MAP");
    view_show();
    word("PROG");
    word(THIS_PROG);
    eol();

    /* the scenes */
    ms("FEED1", feed(0));
    ms("FEED5", feed(4));
    ms("FEED4", feed(3));
    feed(0);
    t = prof_ticks();
    scr_begin();
    ms("CARD", prof_ticks() - t);
    t = prof_ticks();
    view_show();
    ms("BACK", prof_ticks() - t);

    /* what moves */
    things();
    ms("THINGS", flush());
    for (k = 0; k < 5; ++k) {
        pm_golfer(pose_at[k], bx, by);
        pose_name[4] = (char)('0' + pose_at[k]);
        ms(pose_name, flush());
    }
    pm_ball(bx + 7, by - 20, 2, by);
    flush();
    pm_ball(bx + 9, by - 22, 2, by - 1);
    ms("BALL", flush());
    pm_ball(bx, by, 2, 0xFF);
    flush();

    /* a swing's gauge: a row a pass */
    pm_bar(0, 0x80);
    ms("BARON", flush());
    settle();
#if PROF_WHAT == 2
    prof_off = 0;
#endif
    j = frame_count;
    l = plat_late;
    t = prof_ticks();
    for (k = 1; k <= BAR_MAX; ++k) {
        pm_bar(k, 0x80);
        if (k == 21)
            pm_golfer(1, bx, by);
        if (k == 61)
            pm_golfer(2, bx, by);
        tick();
    }
    t = prof_ticks() - t;
    three("RISE", BAR_MAX, frame_count - j, plat_late - l);
    ms("CLOCK", t);                     /* (the RISE's jiffies by the PIT: 16.7 each) */
    settle();
    j = frame_count;
    l = plat_late;
    for (c = BAR_MAX; c >= -BAR_LOW; --c) {
        pm_bar(BAR_MAX, (uint8_t)(int8_t)c);
        tick();
    }
    three("FALL", BAR_MAX + BAR_LOW + 1, frame_count - j, plat_late - l);
    prof_off = 1;
    t = prof_ticks();
    pm_bar_off();
    ms("BAROFF", prof_ticks() - t);

    /* the drive, as src/test.c plays it */
    pm_wipe();
    view_begin(1);
    for (off = 0; off < fx_lens[0]; off += k) {
        k = fx_lens[0] - off > 121 ? 121 : (uint8_t)(fx_lens[0] - off);
        view_feed(fx_scenes[0] + off, k);
        tick();
    }
    memset(st, 0, STATE_LEN);
    st[O_PHASE] = PH_PLAY;
    st[O_SV] = view_sv;
    st[O_SUBJECT] = st[O_SEAT] = NONE;
    play_enter();
    for (k = 0; k < 30; ++k) {          /* (the things go on; the passes wait again) */
        tick();
        play_frame();
    }
    memcpy(script, fx_script, sizeof(fx_script));
    seg_ready = 1;
#if PROF_WHAT == 2
    prof_off = 0;
#endif
    j = frame_count;
    l = plat_late;
    n = 0;
    do {
        tick();
        play_frame();
    } while (seg_ready && ++n < 3000);
    prof_off = 1;
    three("DRIVE", n + 1, frame_count - j, plat_late - l);

    /* scene 1 with its things: the screen's memory; then the profile */
    pm_wipe();
    feed(0);
    things();
    flush();
    file("A:\\LAG.TXT", text, (unsigned)(tp - text), 0, 0);
#ifdef DOS_VGA
    file("A:\\SCREEN.BIN", MK_FP(VW_SEG, 0), 64000u, 0, 0);
#elif defined(DOS_JR)
    file("A:\\SCREEN.BIN", MK_FP(VW_SEG, 0), 0x8000u, 0, 0);
#else
    file("A:\\SCREEN.BIN", MK_FP(VW_SEG, 0), 0x4000u, 0, 0);
#endif
#if PROF_WHAT == 1
    pm_wipe();
    prof_off = 0;
    for (k = 0; k < 16; ++k)
        feed(0);
    prof_off = 1;
    things();
    flush();
#endif
    tail[0] = prof_other;
    tail[1] = prof_uart;
    file("A:\\PROF.BIN", prof_hist, sizeof(prof_hist), tail, sizeof(tail));
    file("A:\\DONE.TXT", "DONE\r\n", 6, 0, 0);
    /* the gauge on it and its words: the picture 86box.sh's SHOTS takes */
    hud_text(1, 1, "YOUR SHOT 1");
    hud_text(2, 1, "CLUB 1W  250 YARDS");
    hud_text(3, 1, "ARROWS: AIM, CLUB  SPACE: SWING  M: MAP");
    pm_bar(60, 20);
    for (;;)
        tick();
}

#else   /* live */

extern uint8_t fb_cnt[4];
extern volatile uint8_t fb_ovr;
#pragma aux fb_ovr "_*"
extern uint16_t fb_nrx;
#pragma aux fb_nrx "_*"
extern uint8_t net_resyncs, play_auto;
extern uint8_t inp_hook, inp_hook_btn;

void test_check(void)
{
    play_auto = 2;
}

/* frame_wait's: the host's button once, ten seconds in; a line every 600
 * jiffies */
void stats_out(void)
{
    static uint16_t told;
    static char line[80];
    char *p = line;
    unsigned w;
    int fd;
    uint8_t i;
    /* seated in the waiting room: the button for four jiffies, every 512 */
    inp_hook = 1;
    inp_hook_btn = my_seat != NONE && st[O_PHASE] == PH_WAIT && (frame_count & 511) < 4;
    if ((uint16_t)(frame_count - told) < 600)
        return;
    told = frame_count;
    p = num(p, frame_count);
    *p++ = ' ';
    p = num(p, plat_late);
    *p++ = ' ';
    p = num(p, net_resyncs);
    for (i = 0; i < 4; ++i) {
        *p++ = ' ';
        p = num(p, fb_cnt[i]);
    }
    *p++ = ' ';
    p = num(p, fb_ovr);
    *p++ = ' ';
    p = num(p, fb_nrx);
    *p++ = ' ';
    p = num(p, st[O_PHASE]);
    *p++ = ' ';
    p = num(p, st[O_HOLE]);
    *p++ = '\r';
    *p++ = '\n';
    if (_dos_open("A:\\STATS.TXT", O_WRONLY, &fd) && _dos_creat("A:\\STATS.TXT", _A_NORMAL, &fd))
        return;
    lseek(fd, 0, SEEK_END);
    _dos_write(fd, line, (unsigned)(p - line), &w);
    _dos_close(fd);
}

#endif
#endif
