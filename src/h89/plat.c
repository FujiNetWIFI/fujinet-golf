/*
 * plat.c -- the Heathkit H89 (Heath/Zenith CP/M 2.2.04 or HDOS 2.0, the H19
 * terminal, the H89-ESP32 FujiNet card): start-up, the frame clock and
 * quitting. From FujiBarrage's src/h89/plat.c.
 *
 * The clock is the 2 ms interrupt, counted in 60ths of a second by
 * h89io.asm. A pass of the game is a jiffy at least: it sends what the
 * terminal's line takes until its jiffy ends (h19_flush), and waits for
 * the jiffy to end if it was done sooner. A pass that took longer (a
 * window of a scene off the card and decoded; a screen worked out) is not
 * made up: the next begins at once. What must keep real time does so by
 * the clock, not by counting passes: a script by vbi_count, which is the
 * jiffy and may go on by several in a pass (play.c takes four at most),
 * the swing gauge by frame_count. An earlier scheme made late passes up
 * with passes that sent nothing; while a picture came in every pass was
 * late, and the line stood idle with the screen not yet sent.
 */
#include "plat.h"
#include "proto.h"
#include "scr.h"
#include "input.h"
#include "sound.h"
#include "view.h"
#include "h19.h"
#include "h89.h"

#define STACK_ROOM 384

uint16_t h89_passes, h89_skip, h89_drawn;   /* for a rig: passes; those that took more than a jiffy; (all) */
uint16_t h89_idle_ticks;                    /* 2 ms ticks spent waiting for the clock */
uint16_t h89_send_ticks;                    /* ...working out what goes to the terminal */
uint8_t h89_stall;                          /* most jiffies one pass took (a rig clears it) */
uint8_t h89_idle;                           /* the screen is all sent */
uint16_t h89_busy;                          /* jiffies it was not (the clock's, not passes: a pass can be several) */
volatile uint8_t vbi_count;
static uint16_t seed = 0x1234;
extern uint8_t _BSS_END_tail[];

void plat_init(void)
{
#ifndef __HDOS__
    /* (HDOS: src/h89/tpa.asm has made sure of the room) */
    uint16_t top = *(uint16_t *)6, end = (uint16_t)_BSS_END_tail;
    if (top < end + STACK_ROOM) {
        os_print("FUJINET GOLF NEEDS MORE MEMORY: A 62K OR 64K CP/M\r\n$");
        os_exit();
    }
#endif
    if (!con_install()) {
        os_print("FUJINET GOLF: THIS SYSTEM IS NOT ONE IT KNOWS\r\n$");
        os_exit();
    }
    inp_hook = inp_hook_dir = inp_hook_btn = inp_hook_key = 0;
    h19_init();
    snd_init();
    input_init();
    scr_init();
}

/* the terminal and the keyboard back as they were */
void plat_shutdown(void)
{
    h19_exit();
    con_remove();
}

void plat_quit(void)
{
    plat_shutdown();
    os_exit();
}

static uint16_t now(void)
{
    uint16_t jiffy;
    __asm__("di");              /* (the interrupt changes it) */
    jiffy = frame_count;
    __asm__("ei");
    return jiffy;
}

/* what the pass changed, as much of it as the line takes now */
void h89_frame(void)
{
    uint16_t from = ticks_now();
    view_frame();
    h89_idle = h19_flush() && con_flushed();
    h89_send_ticks += ticks_now() - from;
}

void frame_wait(void)
{
    static uint16_t seen, last;
    uint16_t jiffy, from;
    ++h89_passes;
    ++h89_drawn;
    h89_frame();
    from = ticks_now();
    con_wait((uint8_t)seen);            /* (at once, if the jiffy the pass began in is over) */
    h89_idle_ticks += ticks_now() - from;
    jiffy = now();
    from = jiffy - seen;
    if (from >= 2)
        ++h89_skip;
    if (from > h89_stall && from < 256)
        h89_stall = (uint8_t)from;
    if (!h89_idle)
        h89_busy += jiffy - last;
    last = seen = jiffy;
    seed += seen;
    vbi_count = (uint8_t)jiffy;
}

uint8_t plat_hz(void)
{
    return 60;
}

uint8_t plat_rand(void)
{
    seed ^= seed << 7;
    seed ^= seed >> 9;
    seed ^= seed << 8;
    return (uint8_t)seed;
}
