/*
 * plat.c -- the 7800: start-up and the 60 Hz clock.
 *
 * The clock is the frame's DLI (maria.s): frame_count in jiffies of 1/60 s
 * on NTSC and PAL alike, vbi_count every frame (the scripts' clock). It
 * counts on while a network call waits.
 */
#include "a78.h"
#include "plat.h"
#include "scr.h"
#include "input.h"
#include "sound.h"

static uint16_t seed = 0x1234;

void plat_init(void)
{
    inp_hook = inp_hook_dir = inp_hook_btn = inp_hook_key = 0;
    scr_init();
    snd_init();                         /* (which asks the display NTSC or PAL) */
    input_init();
}

/* A console has nowhere to go back to: the title stays (nothing calls this). */
void plat_quit(void)
{
}

/* the title screen's: its tune */
void plat_title(void)
{
    snd_tune();
}

/* The next jiffy; what moved goes up on it. A pass that took longer than a
 * jiffy waits for the next one all the same: the gauge and the scripts go
 * by the clocks, not by the passes. */
void frame_wait(void)
{
    uint8_t now;
    scr_commit();
    spr_frame();
    seed += frame_count;
    now = *(volatile uint8_t *)&frame_count;
    while (*(volatile uint8_t *)&frame_count == now)
        nst_idle();
}

uint8_t plat_rand(void)
{
    seed ^= seed << 7;
    seed ^= seed >> 9;
    seed ^= seed << 8;
    return (uint8_t)seed ^ RANDOM;
}

uint8_t plat_hz(void)
{
    return m_ntsc ? 60 : 50;
}
