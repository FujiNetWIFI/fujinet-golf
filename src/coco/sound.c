/*
 * sound.c -- FujiNet Golf's sounds on the CoCo 1/2 and the CoCo 3: steps of
 * tools/coco/mksfx.py's (the Atari's sounds in each machine's measure) on
 * two voices of the machine's own engine, which makes them on the 6-bit
 * DAC:
 *   CoCo 3    the GIME timer's IRQ at each voice's edges (src/coco3/snd3a.asm)
 *   CoCo 1/2  a mixer in the CPU's idle time: frame_wait's wait for the
 *             jiffy's end (src/coco2/snd2a.asm)
 * Voice 0 is the shot's sounds, voice 1 the screens', as the Atari's two
 * slots are. A step is a jiffy at a time (snd_tick: a pass's jiffies, 8 at
 * most, so a late pass keeps the lengths).
 */
#include "cocoplat.h"
#include "plat.h"
#include "sound.h"
#include "proto.h"

extern const uint8_t *const sx_tab[];   /* gen/coco/sfx{2,3}.asm */
#define SX_UI SND_ROLL                  /* the screens' first: after the server's */

/* the engine */
void eng_init(void);
void eng_voice(uint8_t v, uint16_t units, uint8_t lvl, uint8_t noise);   /* lvl 0: quiet */
void eng_gate(uint8_t go);
#ifndef COCO3
void eng_play(uint8_t seen);            /* sounds until the jiffy is over */
#endif

static const uint8_t *fx_p[2];          /* each voice's next step (0: none) */
static uint8_t fx_left[2];
static uint8_t fx_new[2];               /* begun since the last tick: that tick is not counted */
static uint8_t muted, on;
static uint8_t last;                    /* frame_count's low byte at the last tick */

/* voice k's next step */
static void fx_next(uint8_t k)
{
    const uint8_t *p = fx_p[k];
    if (!p[0]) {
        fx_p[k] = 0;
        eng_voice(k, 0, 0, 0);
        return;
    }
    fx_left[k] = p[0];
    fx_p[k] = p + 5;
#ifdef COCO3
    eng_voice(k, (uint16_t)p[3] << 8 | p[4], p[1], p[2]);
#else
    /* (on a CoCo 3 the mixer makes twice the samples a second: half the step) */
    eng_voice(k, ((uint16_t)p[3] << 8 | p[4]) >> on_three, p[1], p[2]);
#endif
}

void snd_cue(uint8_t id, uint8_t size)
{
    uint8_t k = 0;
    const uint8_t *p;
    if (muted || !on)
        return;
    if (id >= UI_TICK) {
        id -= UI_TICK;
        if (id >= 5)
            return;
        id += SX_UI;
        k = 1;
    } else if (!id || id > SND_ROLL) {
        return;
    } else {
        --id;
    }
    p = sx_tab[id];
    if (!p)
        return;
    fx_p[k] = p;
    fx_new[k] = 1;              /* (a sound one jiffy long, a tick, would end before it was heard) */
    fx_next(k);
}

uint8_t snd_busy(void)
{
    return fx_p[0] || fx_p[1];
}

void snd_stop(void)
{
    fx_p[0] = fx_p[1] = 0;
    eng_voice(0, 0, 0, 0);
    eng_voice(1, 0, 0, 0);
}

/* once a pass: a jiffy of the sound for each that passed */
void snd_tick(void)
{
    uint8_t k, i, n = (uint8_t)((uint8_t)frame_count - last);
    last = (uint8_t)frame_count;
    if (n > 8)
        n = 8;
    if (!on || muted)
        return;
    for (k = 0; k < 2; ++k) {
        if (fx_new[k]) {
            fx_new[k] = 0;
            continue;
        }
        for (i = n; i && fx_p[k]; --i)
            if (!--fx_left[k])
                fx_next(k);
    }
}

/* the wait for the end of jiffy seen (frame_wait), sounding meanwhile */
void snd_idle(uint8_t seen)
{
#ifdef COCO3
    while ((uint8_t)frame_count == seen)
        ;
#else
    eng_play(seen);
#endif
}

/* the joystick's reads use the DAC and the mux (input.c) */
void snd_gate(uint8_t go)
{
    eng_gate(go && on && !muted);
}

void snd_mute_toggle(void)
{
    muted ^= 1;
    snd_stop();
    snd_gate(1);
}

void snd_init(void)
{
    eng_init();
    on = 1;
    last = (uint8_t)frame_count;
    snd_gate(1);
}
