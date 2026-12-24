/*
 * spk.c -- the sound (sound.h) on the PC speaker: GOLF.EXE's and
 * GOLFVGA.EXE's. The cues are the Atari's (src/atari/sound.c) made the
 * speaker's by tools/msdos/mksfx.py: steps of a divisor for PIT channel 2,
 * a noise or not, and the frames it lasts.
 *
 * Two cues may run, as on the Atari: the shot's and the screens'. The
 * speaker is one voice: the shot's is heard, the screens' when the shot's
 * is silent. snd_tick (frame_wait) counts the steps by the jiffies gone
 * since and says what sounds; the timer's interrupt (timer.asm) puts it on
 * the speaker SND_SUB times a jiffy, a noise a new divisor about its own
 * each time (that is its grit), and does no more: it must stay short, or
 * the UART loses bytes.
 */
#ifdef __MSDOS__

#include <conio.h>
#include <i86.h>
#include "plat.h"
#include "sound.h"
#include "proto.h"
#include "msdos.h"

/* gen/msdos/sfx_spk.c */
extern const uint8_t *const spk_shot[], *const spk_ui[];
extern const uint8_t spk_shot_n, spk_ui_n;

/* what the timer's interrupt puts on the speaker (timer.asm EXTRNs them) */
volatile uint16_t o_div[2];     /* the voice's divisor ([1]: not used here) */
volatile uint16_t o_mask[2];    /* a noise's wander (0: a tone) */
volatile uint8_t o_n;           /* 1: it sounds; 0: silence */
volatile uint8_t spk_on, mute_all, turn;
uint16_t sounded, rnd = 0xACE1;

static const uint8_t *cue[2];   /* a cue's next step (0: it is over): 0 the shot's, 1 the screens' */
static uint8_t left[2], noise[2], going[2];
static uint16_t div[2];
static uint8_t last;            /* frame_count's low byte at the last tick */

/* the voice for the interrupt: the shot's cue if it sounds, else the screens' */
static void pick(void)
{
    uint8_t k;
    uint16_t d = 0, m = 0;
    for (k = 0; k < 2; ++k)
        if (going[k] == 1 && div[k])
            break;
    if (k < 2) {
        d = div[k];
        if (noise[k])           /* the biggest 2^n - 1 not past it */
            for (m = 0xFFFF; m > d; m >>= 1)
                ;
    }
    _disable();
    o_div[0] = d;
    o_mask[0] = m;
    o_n = d != 0;
    _enable();
}

/* cue k's next step */
static void next(uint8_t k)
{
    const uint8_t *p = cue[k];
    if (!p || !p[0]) {
        going[k] = 0;
        cue[k] = 0;
        return;
    }
    left[k] = p[0];
    noise[k] = p[1];
    div[k] = p[2] | (uint16_t)p[3] << 8;
    cue[k] = p + 4;
    going[k] = 1;
}

void snd_init(void)
{
    going[0] = going[1] = 0;
    o_n = 0;
    last = (uint8_t)frame_count;
}

void snd_cue(uint8_t id, uint8_t size)
{
    const uint8_t *p = 0;
    uint8_t k = 0;
    (void)size;
    if (id >= UI_TICK) {
        id -= UI_TICK;
        k = 1;
        if (id < spk_ui_n)
            p = spk_ui[id];
    } else if (id < spk_shot_n)
        p = spk_shot[id];
    if (!p)
        return;
    cue[k] = p;
    going[k] = 2;               /* it begins at the next tick, as the Atari's at its next frame:
                                 * a step of one frame is then a whole one */
}

void snd_stop(void)
{
    going[0] = going[1] = 0;
    pick();
}

/* the jiffies since the last call: the cues' steps (a late pass makes up
 * eight at most) */
void snd_tick(void)
{
    uint8_t now = (uint8_t)*(volatile uint16_t *)&frame_count, n = now - last, k, did = 0;
    last = now;
    if (n > 8)
        n = 8;
    for (; n; --n)
        for (k = 0; k < 2; ++k)
            if (going[k] == 1 && !--left[k]) {
                next(k);
                did = 1;
            }
    for (k = 0; k < 2; ++k)
        if (going[k] == 2) {    /* a cue asked for since: its first step */
            next(k);
            did = 1;
        }
    if (did)
        pick();
}

/* quitting: the speaker off (the interrupt is unhooked after this) */
void snd_off(void)
{
    _disable();
    o_n = 0;
    _enable();
    outp(0x61, inp(0x61) & 0xFC);
    spk_on = 0;
}

#endif
