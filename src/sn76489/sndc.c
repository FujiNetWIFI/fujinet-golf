/* sndc.c -- sound.h on the SN76489A, for the clients written in C (the
 * Coleco Adam's): src/sn76489/snd.asm through src/tms9918/cglue.asm. */
#include "sound.h"
#include "tmsc.h"

void snd_init(void)
{
    tg_snd_init();
}

void snd_cue(uint8_t id, uint8_t size)
{
    (void)size;
    tg_a = id;
    tg_snd_cue();
}

void snd_stop(void)
{
    tg_snd_stop();
}
