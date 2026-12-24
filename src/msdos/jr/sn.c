/*
 * sn.c -- the sound (sound.h) on the PCjr's and the Tandy 1000's SN76496
 * (port C0h): GOLFJR.EXE's. The cues are the Atari's (src/atari/sound.c)
 * made the chip's by tools/msdos/mksfx.py, as the ColecoVision's are (the
 * same chip at the same clock): steps of a kind (a tone, a buzz, a noise),
 * an attenuation, a period and the frames it lasts.
 *
 * Two cues may run, as on the Atari: the shot's on tone 1, the screens' on
 * tone 2. A noise or a buzz is the chip's noise channel clocked by tone 3
 * (kept silent): there is one, and the shot's cue has it first.
 * snd_tick (frame_wait) counts the steps by the jiffies gone since and
 * writes the chip. On the PCjr the chip is switched to the sound output
 * (port 61h, bits 5 and 6) while the game runs.
 */
#ifdef __MSDOS__

#include <conio.h>
#include <i86.h>
#include "plat.h"
#include "sound.h"
#include "proto.h"
#include "msdos.h"

#define PSG 0xC0

/* gen/msdos/sfx_sn.c */
extern const uint8_t *const sn_shot[], *const sn_ui[];
extern const uint8_t sn_shot_n, sn_ui_n;

/* the speaker's, which the timer's interrupt looks at (timer.asm): silent */
volatile uint16_t o_div[2], o_mask[2];
volatile uint8_t o_n, spk_on, mute_all, turn;
uint16_t sounded, rnd = 0xACE1;

static const uint8_t *cue[2];   /* a cue's next step: 0 the shot's, 1 the screens' */
static uint8_t left[2], going[2];
static uint8_t owner = 0xFF;    /* whose the noise channel is (0xFF: nobody's) */
static uint8_t shape = 0xFF;    /* the noise's control as written */
static uint8_t old61, last;

static void att(uint8_t ch, uint8_t a)
{
    outp(PSG, 0x90 | ch << 5 | a);
}

static void tone(uint8_t ch, uint16_t per)
{
    outp(PSG, 0x80 | ch << 5 | ((uint8_t)per & 15));
    outp(PSG, (uint8_t)(per >> 4) & 0x3F);
}

static void hush(uint8_t k)
{
    att(k, 15);
    if (owner == k) {
        att(3, 15);
        owner = 0xFF;
    }
}

/* cue k's next step */
static void next(uint8_t k)
{
    const uint8_t *p = cue[k];
    uint8_t kind, a, ctl;
    uint16_t per;
    if (!p || p[0] == 0xFF) {
        going[k] = 0;
        cue[k] = 0;
        hush(k);
        return;
    }
    kind = p[0] >> 6;
    a = p[0] & 15;
    per = p[1] | (uint16_t)p[2] << 8;
    left[k] = p[3];
    cue[k] = p + 4;
    going[k] = 1;
    if (!kind) {                /* a tone */
        if (owner == k) {
            att(3, 15);
            owner = 0xFF;
        }
        tone(k, per);
        att(k, a);
        return;
    }
    att(k, 15);
    if (owner != k && owner != 0xFF && k)
        return;                 /* the shot's cue has the noise */
    owner = k;
    tone(2, per);               /* the noise's clock */
    att(2, 15);
    ctl = 0xE3 | (kind == 2 ? 4 : 0);   /* tone 3's rate; white, or periodic */
    if (ctl != shape) {         /* (writing it starts the noise's shifting again) */
        outp(PSG, ctl);
        shape = ctl;
    }
    att(3, a);
}

void snd_init(void)
{
    uint8_t ch;
    for (ch = 0; ch < 4; ++ch)
        att(ch, 15);
    going[0] = going[1] = 0;
    owner = shape = 0xFF;
    o_n = 0;
    if (plat_pcjr) {
        old61 = (uint8_t)inp(0x61);
        outp(0x61, (old61 & 0x9C) | 0x60);  /* the 76496 to the sound output */
    }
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
        if (id < sn_ui_n)
            p = sn_ui[id];
    } else if (id < sn_shot_n)
        p = sn_shot[id];
    if (!p)
        return;
    cue[k] = p;
    going[k] = 2;               /* it begins at the next tick, as the Atari's at its next frame:
                                 * a step of one frame is then a whole one */
}

void snd_stop(void)
{
    going[0] = going[1] = 0;
    hush(0);
    hush(1);
}

/* the jiffies since the last call: the cues' steps (a late pass makes up
 * eight at most) */
void snd_tick(void)
{
    uint8_t now = (uint8_t)*(volatile uint16_t *)&frame_count, n = now - last, k;
    last = now;
    if (n > 8)
        n = 8;
    for (; n; --n)
        for (k = 0; k < 2; ++k)
            if (going[k] == 1 && !--left[k])
                next(k);
    for (k = 0; k < 2; ++k)
        if (going[k] == 2)      /* a cue asked for since: its first step */
            next(k);
}

/* quitting: the chip quiet, the PCjr's sound output as it was */
void snd_off(void)
{
    uint8_t ch;
    for (ch = 0; ch < 4; ++ch)
        att(ch, 15);
    if (plat_pcjr)
        outp(0x61, old61);
}

#endif
