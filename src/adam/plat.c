/*
 * plat.c -- the Coleco Adam: start-up, the clock and quitting (plat.h).
 * From FujiBarrage's src/adam/plat.c (FujiBlast's and M.U.L.E.'s before).
 *
 * The clock is the VDP's frame interrupt, the Z80's NMI
 * (src/tms9918/tms.asm): it counts on while EOS waits for AdamNet, so a
 * network call loses no time. frame_count is sixtieths, vbi_count display
 * frames (the scripts' clock).
 */
#include <string.h>
#include "adam.h"
#include "game.h"
#include "input.h"
#include "plat.h"
#include "sound.h"
#include "scr.h"
#include "tmsc.h"

static uint16_t seed = 0x1234;
static uint8_t hz = 60;
uint16_t hz_n;                  /* (for the rig: the loop's count over a frame) */

/* The field rate, 60 or 50 (a PAL machine): a loop counted from one frame
 * to the next. At 3.58 MHz a frame is 59,736 T-states at 60 and 71,364 at
 * 50; the loop is 25 T-states, 28 on a machine that holds the Z80 a clock
 * in every opcode fetch (the ColecoVision does; src/coleco/golf.asm has the
 * same loop and the counts). Over 2450 is 50 either way. */
static void hz_measure(void)
{
    __asm
        ld      hl,_frame_count
        ld      a,(hl)
    hz_a:
        cp      (hl)            ; (a frame first)
        jr      z,hz_a
        ld      a,(hl)
        ld      bc,0
    hz_b:
        inc     bc              ; 6
        cp      (hl)            ; 7
        jr      z,hz_b          ; 12 (26 a turn)
        ld      (_hz_n),bc
    __endasm;
    hz = hz_n > 2450 ? 50 : 60;     /* (adamcore: 2370 at 60; about 2830 at 50) */
    nmi_pal = hz == 50;
}

void plat_init(void)
{
    /* Booted from CONFIG, the VDP's interrupt can be pending already: EOS
     * reads the boot block with the SmartWriter ROM paged in, whose NMI
     * handler leaves the status unread. The line then stays down and no
     * NMI comes again until the status is read: read it now. */
    vdp_catch_up();
    inp_hook = inp_hook_dir = inp_hook_btn = inp_hook_key = 0;
    tms_init();                 /* the VDP's tables; its interrupt on */
    hz_measure();
    snd_init();
    input_init();
}

/* Back to the FujiNet's CONFIG, as the Adam's reset switch would. */
void plat_quit(void)
{
    __asm
        di
        xor     a
        out     (0x7F),a        ; SmartWriter ROM and the lower 32K of RAM
        jp      0
    __endasm;
}

/* The DCB table EOS keeps (FEC3h: how many; FEC4h: 21 bytes each). The
 * FujiNet answers as device 0Fh. */
uint8_t plat_net_probe(void)
{
    uint8_t n = *(uint8_t *)0xFEC3, i;
    const uint8_t *d = (const uint8_t *)0xFEC4;
    for (i = 0; i < n; ++i, d += 21)
        if ((d[16] & 0x0F) == 0x0F)
            return 1;
    return 0;
}

void frame_wait(void)
{
    static uint16_t seen;
    seed += frame_count;
    while (*(volatile uint16_t *)&frame_count == seen)
        ;
    seen = frame_count;
    tms_frame();                /* the sprites that moved */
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
    return hz;
}
