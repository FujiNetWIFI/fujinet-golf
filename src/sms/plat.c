/*
 * plat.c -- the Sega Master System (a FujiNet cartridge): start-up, the
 * 60 Hz clock and the way back to CONFIG.
 *
 * The clock is the VDP's frame interrupt (smsint.asm): frame_count in
 * sixtieths of a second (a 50 Hz console counts every fifth frame twice),
 * vbi_count every frame (the scripts' clock).
 */
#include "sms.h"
#include "game.h"
#include "scr.h"
#include "input.h"
#include "plat.h"
#include "sound.h"
#include "nstrans.h"
#include "fujinet-sms.h"

static uint16_t seed = 0x1234;

void plat_init(void)
{
    uint8_t ram;
    sms_map_init();             /* slots 0-2; the cartridge's RAM, half 0, in slot 2 */
    ram = sms_ram_ok();         /* (it writes there: before all else) */
    inp_hook = inp_hook_dir = inp_hook_btn = inp_hook_key = 0;
    scr_init();                 /* (the display off, its frame's interrupt on) */
    sms_int_init();
    nmi_pal = sms_pal_probe();
    snd_init();
    input_init();
    if (!ram) {        /* (another cartridge, or an emulator without its RAM) */
        scr_begin();
        scr_text(11, 2, "THIS NEEDS THE FUJINET");
        scr_text(12, 2, "CARTRIDGE'S 32K OF RAM.");
        scr_show();
        for (;;)
            ;
    }
}

/* Back to the cartridge's CONFIG. */
void plat_quit(void)
{
    snd_stop();
    if (fuji_sms_present())
        fuji_sms_exit_to_config();
}

/* the title's own line, key and tune (menus.c's PLAT_TITLE) */
void plat_title(void)
{
    scr_text(22, 4, "2 AND PAUSE: BACK TO CONFIG");
    snd_tune();
}

uint8_t plat_title_key(uint8_t key)
{
    if (key == KEY_ESC)
        plat_quit();
    return 1;                   /* (no key but 1 starts) */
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
    return nmi_pal ? 50 : 60;
}
