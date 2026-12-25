/*
 * plat.c -- the ZX Spectrum with the FujiNet card (48K, 128K, +2, +2A, +3):
 * start-up, the clocks and quitting (plat.h).
 *
 * The clocks are the frame interrupt's (isr.asm): vbi_count the display's
 * frames, fifty a second, and frame_count in sixtieths. The game is a pass
 * a frame; what moved is drawn at a frame's start, while the beam is still
 * in the border over the screen.
 */
#include <string.h>
#include <arch/z80.h>
#include "game.h"
#include "input.h"
#include "plat.h"
#include "sound.h"
#include "nstrans.h"
#include "scr.h"
#include "zx.h"

uint8_t zx_kind;
static uint8_t zx_edge;                 /* the border: the speaker's port has it too */
static uint16_t seed = 0x1234;

void zx_border(uint8_t colour) ZX_FASTCALL
{
    zx_edge = colour;
    z80_outp(0xFE, colour);
}

#ifdef ZX_RIG
/* the stack's room painted, for the rig's low-water mark */
static void stack_paint(void)
{
    uint8_t here, *spot = (uint8_t *)ZX_STACK_LOW;
    while (spot < &here - 32)
        *spot++ = 0xA5;
}
#endif

void plat_init(void)
{
#ifdef ZX_RIG
    stack_paint();
#endif
    zx_card();                          /* the card's window in, for good: no ROM from here */
    zx_kind = zx_model();
    zx_border(ZX_BLACK);
    inp_hook = inp_hook_dir = inp_hook_btn = inp_hook_key = 0;
    snd_init();
    zx_irq();
    input_init();
}

/* Back to the card's CONFIG, having said goodbye to the server. If the card
 * won't, there is nowhere to go. */
void plat_quit(void)
{
    nst_close();
    snd_stop();
    frame_wait();                       /* (the chip hears it at a frame) */
    frame_wait();
    zx_reset_config();
    for (;;)
        frame_wait();
}

/* The title's own line, key and tune (menus.c's PLAT_TITLE); UI_GO ends it */
void plat_title(void)
{
    centre(22, "BREAK: BACK TO CONFIG");
    snd_tune();
}

uint8_t plat_title_key(uint8_t key)
{
    if (key == KEY_ESC)
        plat_quit();
    return 0;
}

void frame_wait(void)
{
    static uint8_t seen;
    seed += frame_count;
    while (vbi_count == seen) {
        snd_idle();                     /* (a 48K's tune is played here) */
        nst_idle();                     /* (and the link's round trips go on) */
    }
    seen = vbi_count;
    zt_flush();                         /* what moved */
}

uint8_t plat_rand(void)
{
    /* xorshift, stirred by the frame count */
    seed ^= seed << 7;
    seed ^= seed >> 9;
    seed ^= seed << 8;
    return (uint8_t)seed;
}

uint8_t plat_hz(void)
{
    return 50;
}
