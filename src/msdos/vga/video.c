/*
 * video.c -- GOLFVGA.EXE's screen: mode 13h, 320x200 in 256 colours, on a
 * VGA or an MCGA. Its DAC is set through the BIOS only (INT 10h AX=1012h):
 * an MCGA has no attribute controller, so nothing of AX=1000h-1003h. A
 * machine with neither is handed to its own program, typed at DOS's
 * prompt (plat_chain): a PCjr or a Tandy 1000 to GOLFJR, the rest to GOLF.
 *
 * The DAC is the server's (gen/msdos/vga's pc_dac, from
 * server/internal/ibmpc), loaded once: entries 0-15 the sixteen RGBI
 * colours, as the mode sets them (the words': text.c), then the sky's
 * ramp, the classes' and the golfer's. So the text screens and the
 * picture share it and nothing changes between them.
 */
#include <dos.h>
#include <i86.h>
#include <conio.h>
#include "plat.h"
#include "msdos.h"
#include "vga.h"
#include "pctab.h"

/* The vertical retrace's start (3DAh bit 3, a VGA's and an MCGA's): the
 * IBM VGA BIOS blacks out lines while it loads the DAC, so each load
 * starts here, off the screen as far as it can. (Bounded: a card that
 * never says.) */
static void retrace(void)
{
    uint16_t n = 0;
    while ((inp(0x3DA) & 8) && --n)
        ;
    while (!(inp(0x3DA) & 8) && --n)
        ;
}

void vga_dac(uint16_t first, uint16_t n, const uint8_t *tab)
{
    union REGS r;
    struct SREGS s;
    retrace();
    segread(&s);
    s.es = s.ds;
    r.w.ax = 0x1012;
    r.w.bx = first;
    r.w.cx = n;
    r.w.dx = (uint16_t)tab;
    int86x(0x10, &r, &r, &s);
}

/* A VGA or an MCGA: INT 10h AX=1A00h answers AL=1Ah, the display in BL
 * (07h/08h a VGA, 0Bh/0Ch an MCGA). */
static uint8_t vga(void)
{
    union REGS r;
    r.w.ax = 0x1A00;
    int86(0x10, &r, &r);
    return r.h.al == 0x1A && (r.h.bl == 7 || r.h.bl == 8 || r.h.bl == 0x0B || r.h.bl == 0x0C);
}

void video_init(void)
{
    union REGS r;
    if (!vga())
        plat_chain(plat_pal == PAL_PCJR || plat_pal == PAL_TANDY ? "GOLFJR" : CGA_PROG);
    r.w.ax = 0x0013;            /* 320x200, 256 colours */
    int86(0x10, &r, &r);
    vga_dac(0, 256, pc_dac);
}

void video_frame(void)
{
}

void video_picture(void)
{
}
