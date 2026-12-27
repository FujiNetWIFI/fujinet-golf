/*
 * plat.c -- the Challenger 1P with the FujiNet card: start-up, the frame
 * clock, randomness and quitting (FujiBarrage's src/osic1p/plat.c).
 *
 * Nothing on a C1P interrupts and its frame can't be read, so the clock is
 * the card's TICK, a free-running millisecond count, counted here in 60ths
 * of a second (3 jiffies to 50 ms). One pass of the game is a jiffy of
 * logic, so a pass that comes after the next jiffy has already come is
 * made up by one that doesn't wait: the game keeps real time. A long stall
 * (an overlay's load, an appkey) is let go rather than raced after; TICK
 * must be read at least every quarter second, or a lap of it is lost
 * (ovl.s reads it a page at a time).
 *
 * At start-up: the 630 board (its colour memory keeps a nibble), and the
 * card's settings: CONFIG's screen (its colour) is the card's INFO.
 */
#include <stdint.h>
#include <string.h>
#include "plat.h"
#include "scr.h"
#include "input.h"
#include "sound.h"
#include "osi.h"

#define DEV_FUJI    0x70
#define C_BOOT_MODE 0xD6        /* (FUJI_BOOT_MODE_CONFIG: 0) */
uint8_t ns_call(uint8_t dev, uint8_t cmd, uint8_t fields, const uint8_t *data, uint8_t len,
                uint8_t *dest, uint8_t max);

#define CATCH_UP  20            /* jiffies behind we make up; further, we let go */
#define INFO_LEN  6
#define INFO_WAIT 300           /* ms for each byte of the card's INFO */

uint16_t frame_count;
volatile uint8_t vbi_count;     /* (the script's clock: frame_count's low byte) */
uint8_t osi_color, osi_board;
uint16_t osi_passes, osi_skip;  /* for a rig: passes, those made up */
uint8_t osi_stall;              /* most jiffies one pass took (a rig clears it) */

uint8_t tick_last;              /* (ovl.s's load sets it) */
static uint16_t ms_total;
static uint8_t ms_part;         /* ms * 3 toward the next jiffy, 0-49 */
static uint16_t seed = 0x1234;

static void jiffy(void)
{
    ms_part -= 50;
    ++frame_count;
    vbi_count = (uint8_t)frame_count;
    snd_frame();
}

/* The card's TICK into ms_total and frame_count. */
static void clock_run(void)
{
    static uint8_t now, gone;
    now = PIPE_TICK;
    gone = now - tick_last;
    if (!gone)
        return;
    tick_last = now;
    ms_total += gone;
    /* gone * 3 / 50 jiffies, the rest kept (it is a few ms at a time) */
    while (gone >= 17) {
        gone -= 17;
        ms_part += 51;
        jiffy();
    }
    ms_part += gone * 3;
    while (ms_part >= 50)
        jiffy();
}

uint16_t osi_ms(void)
{
    clock_run();
    return ms_total;
}

/* ms that went by unseen (an overlay's load: ovl.s), into the clock */
void __fastcall__ osi_advance(uint16_t millis)
{
    ms_total += millis;
    while (millis >= 50) {
        millis -= 50;
        frame_count += 3;
    }
    ms_part += (uint8_t)millis * 3;
    while (ms_part >= 50) {
        ms_part -= 50;
        ++frame_count;
    }
    vbi_count = (uint8_t)frame_count;
}

/* A 630 board's colour memory keeps 4 bits; with none, nothing is there. */
static uint8_t probe_630(void)
{
    static uint8_t old, low, high;
    old = OSI_CRAM[0];
    OSI_CRAM[0] = 0x05;
    low = OSI_CRAM[0] & 0x0F;
    OSI_CRAM[0] = 0x0A;
    high = OSI_CRAM[0] & 0x0F;
    OSI_CRAM[0] = old;
    return low == 0x05 && high == 0x0A;
}

/* CONFIG's screen setting, from the card's INFO ('C' '1', then four
 * settings, the last the screen); 0 when no card answers. */
static uint8_t card_prefs(void)
{
    static uint8_t info[INFO_LEN], i, last;
    static uint16_t waited;
    PIPE_CONTROL = CTL_FLUSH;
    PIPE_CONTROL = CTL_INFO;
    for (i = 0; i < INFO_LEN; ++i) {
        for (waited = 0; !(PIPE_STATUS & ST_AVAIL); ) {
            last = PIPE_TICK;
            while (PIPE_TICK == last && !(PIPE_STATUS & ST_AVAIL))
                ;
            if (++waited > INFO_WAIT)
                return 0;
        }
        info[i] = PIPE_GETC;
    }
    if (info[0] != 'C' || info[1] != '1')
        return 0;
    return info[5];
}

/* The variables below the program ($0200-$0FFF: golf.cfg) are not in the
 * file and not cleared by cc65's start-up: they start at 0 as BSS's do. */
extern uint8_t _LOW_START__[], _LOW_LAST__[];

void plat_init(void)
{
    memset(_LOW_START__, 0, _LOW_LAST__ - _LOW_START__);
    tick_last = PIPE_TICK;
    osi_board = probe_630();
    osi_color = osi_board && (card_prefs() & PREF_COLOR);
    OSI_VCTRL = VCTRL_LAYOUT | (osi_color ? VCTRL_CLR : 0);
    seed ^= PIPE_TICK;
    snd_init();
    scr_init();
    input_init();
}

/* There is no lobby on the C1P: the card puts CONFIG back as drive A and the
 * ROM starts over, to its D/C/W/M prompt, whose D boots CONFIG. */
void plat_quit(void)
{
    static const uint8_t config = 0;
    snd_stop();
    TONE_CONTROL = 0;
    OSI_VCTRL = 0;
    osi_clear();
    ns_call(DEV_FUJI, C_BOOT_MODE, 1, &config, 1, 0, 0);
    __asm__("jmp $FF00");
}

/* the title's own key: ESC goes back to CONFIG (menus.c's PLAT_TITLE) */
uint8_t __fastcall__ plat_title_key(uint8_t key)
{
    if (key == KEY_ESC)
        plat_quit();
    return 0;
}

/* The keys, once a jiffy: nothing latches them but the scan, so long work
 * (a screen's rows, a picture's frames) calls this too or a short tap is
 * lost. No oftener: that is a key's bounce. */
void kb_tick(void)
{
    static uint16_t scanned;
    clock_run();
    if (frame_count != scanned) {
        scanned = frame_count;
        kb_scan();
    }
}

void frame_wait(void)
{
    static uint16_t seen, behind;
    clock_run();
    behind = frame_count - seen;
    ++osi_passes;
    if (behind < 256 && (uint8_t)behind > osi_stall)
        osi_stall = (uint8_t)behind;
    if (behind > CATCH_UP) {
        seen = frame_count - 1;
        behind = 1;
    }
    if (behind >= 2) {
        ++osi_skip;             /* late: this pass doesn't wait */
    } else {
        while (frame_count == seen)
            clock_run();
    }
    ++seen;
    seed += seen;
    kb_tick();                  /* (made-up passes come closer together than a jiffy) */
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
