/*
 * sound.c -- the sound (sound.h) on the Challenger 1P: the 630 board's one
 * tone, stepped by src/osic1p/snd.s a jiffy at a time. Without a 630 the
 * C1P makes no sound (the 600's DAC wants the CPU). The steps are
 * tools/osi/mksfx.py's; the title's tune is in the ROOM overlay, so an
 * overlay's load (ovl.s) stops what sounds.
 */
#include <stdint.h>
#include "sound.h"
#include "proto.h"
#include "osi.h"

/* gen/osic1p/sfx.s */
extern const uint8_t *const sx_shot[], *const sx_ui[];
extern const uint8_t tune_title[];

/* snd.s */
extern const uint8_t *snd_fx, *snd_mu;
void __fastcall__ snd_start(const uint8_t *steps);
void __fastcall__ snd_tune_at(const uint8_t *steps);
void snd_quiet(void);

void snd_init(void)
{
    snd_stop();
}

void snd_cue(uint8_t cue, uint8_t size)
{
    (void)size;
    if (!osi_board)
        return;
    if (cue >= UI_TICK) {
        cue -= UI_TICK;
        if (cue < 5)
            snd_start(sx_ui[cue]);
    } else if (cue && cue <= SND_ROLL) {
        snd_start(sx_shot[cue - 1]);
    }
}

void snd_stop(void)
{
    snd_fx = snd_mu = 0;
    if (osi_board)
        snd_quiet();
}

/* the title's tune (menus.c's title: 1 as it comes up, 0 as it goes) */
void snd_title(uint8_t play)
{
    if (!play)
        snd_mu = 0;
    else if (osi_board && ovl_now == 1)
        snd_tune_at(tune_title);
}
