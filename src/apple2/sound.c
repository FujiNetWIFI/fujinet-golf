/*
 * sound.c -- FujiNet Golf's sounds on the Apple II: snd.s plays them, on a
 * Mockingboard when there is one, else as clicks of the speaker.
 */
#ifdef __APPLE2__

#include "sound.h"
#include "proto.h"
#include "a2.h"

void __fastcall__ snd_play(uint8_t n);  /* snd.s: sound n of its table */
void snd_quiet(void);
void snd_setup(void);

void snd_init(void)
{
    snd_setup();
}

/* snd.s's table: the shot's sounds by their numbers (SND_HIT is 1), then
 * the screens' */
void snd_cue(uint8_t id, uint8_t size)
{
    (void)size;
    if (id >= UI_TICK) {
        id -= UI_TICK;
        if (id < 5)
            snd_play(SND_ROLL + 1 + id);
        return;
    }
    if (id && id <= SND_ROLL)
        snd_play(id);
}

void snd_stop(void)
{
    snd_quiet();
}

#endif
