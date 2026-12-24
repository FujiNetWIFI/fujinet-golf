/*
 * sound.c -- the H89's one sound: the H19's bell (BEL), a fixed beep. It
 * rings for the club's hit, the cup, your turn and an error, at most every
 * RING_GAP jiffies; the rest is silent. f1 (input.c) turns it off and on.
 */
#include "sound.h"
#include "plat.h"
#include "proto.h"
#include "h19.h"
#include "h89.h"

#define RING_GAP 30

static uint8_t muted;
static uint16_t rung;

void snd_init(void)
{
}

void snd_toggle_mute(void)
{
    muted ^= 1;
}

void snd_cue(uint8_t cue, uint8_t size)
{
    (void)size;
    switch (cue) {
    case SND_HIT:
    case SND_PUTT:
    case SND_CUP:
    case UI_TURN:
    case UI_ERROR:
        if (muted || (uint16_t)(frame_count - rung) < RING_GAP)
            return;
        rung = frame_count;
        h19_bell();
    }
}

void snd_stop(void)
{
}
