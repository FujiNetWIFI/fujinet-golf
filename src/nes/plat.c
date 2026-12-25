/*
 * plat.c -- the NES: start-up and the 60 Hz clock.
 *
 * The clock is the NMI's (crt0.s): frame_count is the server's 60 Hz (one
 * NES frame in 608 isn't counted; a 50 Hz console's fifth is counted
 * twice), nes_frames every frame (the scripts' clock, vbi_count).
 */
#include "nes.h"
#include "plat.h"
#include "scr.h"
#include "input.h"
#include "sound.h"

static uint16_t seed = 0x1234;

void plat_init(void)
{
    inp_hook = inp_hook_dir = inp_hook_btn = inp_hook_key = 0;
    scr_init();
    snd_init();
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
    return (uint8_t)seed;
}

uint8_t plat_hz(void)
{
    return nes_region ? 50 : 60;
}
