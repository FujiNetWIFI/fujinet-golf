/*
 * video.c -- GOLFJR.EXE's screen: the PCjr's and the Tandy 1000's mode 9,
 * 320x200 in the sixteen RGBI colours, two pixels a byte, 160 bytes a
 * line, the lines in four banks of 8K. Any other machine is handed to
 * GOLF (plat_chain). From the RSS ticker's TICKERJR (src/msdos/jr/vid.c).
 *
 * On a PCjr the mode takes 32K of the first 128K, at the top (96K-128K on
 * a 128K PCjr), which DOS hands out to programs. The mode is set without
 * clearing the screen, and if those 32K hold anything live (this program,
 * or what an interrupt vector points at: a resident program, or an old
 * FujiNet card ROM's block at 110K), GOLFJR says so and leaves the PCjr
 * to GOLF, whose mode 4 takes only the page the BIOS keeps for the screen.
 *
 * The PCjr's screen is drawn at its own place in memory (its CRT page
 * times 16K), not through B800h: only 16K is mapped there in the 32K
 * modes. The Tandy's 32K are at B800h.
 */
#include <string.h>
#include <dos.h>
#include <i86.h>
#include "plat.h"
#include "msdos.h"
#include "jr.h"

uint16_t jr_seg = 0xB800;

/* Does an interrupt vector point into the 800h paragraphs from lo? (00h-
 * 7Fh: the CPU's, the IRQs', the BIOS's and DOS's; and F5h, the FujiNet.) */
static uint8_t vector_in(uint16_t lo)
{
    const uint16_t __far *ivt = MK_FP(0, 0);
    uint16_t v, para;
    for (v = 0; v <= 0xF5; ++v) {
        if (v == 0x80)
            v = 0xF5;
        para = ivt[v * 2 + 1] + (ivt[v * 2] >> 4);
        if (para >= lo && para - lo < 0x800)
            return 1;
    }
    return 0;
}

void video_init(void)
{
    union REGS r;
    if (plat_pal != PAL_PCJR && plat_pal != PAL_TANDY)
        plat_chain(CGA_PROG);
    r.w.ax = 0x0089;            /* 320x200, 16 colours; not cleared yet */
    int86(0x10, &r, &r);
    if (plat_pal == PAL_PCJR) {
        /* the CRT page the BIOS chose (0040:008A, the page register's
         * image: bits 0-2), in 16K pages: the mode's two from there */
        jr_seg = (uint16_t)(*(uint8_t __far *)MK_FP(0x40, 0x8A) & 7) * 0x400;
        plat_mem[2] = jr_seg;
        if (plat_mem[0] < jr_seg + 0x800 && plat_mem[1] > jr_seg)
            plat_to_cga(THIS_PROG ": not enough memory for the PCjr's 16 colours. Running " CGA_PROG ".");
        if (vector_in(jr_seg))
            plat_to_cga(THIS_PROG ": a resident program is where the PCjr's 16 colours go. Running " CGA_PROG ".");
    }
    plat_mem[2] = jr_seg;
    _fmemset(MK_FP(jr_seg, 0), 0, 0x8000);
}

void video_frame(void)
{
}

void video_picture(void)
{
}
