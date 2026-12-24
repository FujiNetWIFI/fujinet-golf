/*
 * video.c -- GOLF.EXE's screen: 320x200 in 4 colours (mode 4), on any PC:
 * a CGA, an EGA, a VGA, a PCjr, a Tandy 1000. The palette is set through
 * the BIOS only (FujiBlast's rule): on a CGA INT 10h AH=0Bh (BH=0 the
 * background and the light set, BH=1 the palette); on an EGA, a VGA or a
 * PCjr the four colours in the palette registers (AH=10h: AH=0Bh there
 * puts CGA's palette 1 back in registers 1-3). A Tandy takes AH=0Bh.
 *
 * Colour 0 is the background, any of 16; 1-3 are the palette's: 0 green,
 * red, brown (light: light green, light red, yellow), 1 cyan, magenta,
 * light grey (light: light cyan, light magenta, white).
 *
 * The picture's palette is the server's (gen/msdos/cga's pc_colours, from
 * server/internal/ibmpc's CGA look: video_picture); the text screens have
 * their own (text.c). Both have the same background, and a screen is all
 * background when one gives way to the other. (A look in a CGA's mode 5,
 * cyan, red and white, would need the mode itself set on a real CGA,
 * INT 10h AX=0005h: none is in use.)
 */
#include <dos.h>
#include <i86.h>
#include <conio.h>
#include "plat.h"
#include "msdos.h"
#include "cga.h"
#include "pctab.h"

/* the palette's colours, RGBI: [palette][light][1..3] */
static const uint8_t set_rgbi[2][2][3] = {
    { { 2, 4, 6 }, { 10, 12, 14 } },
    { { 3, 5, 7 }, { 11, 13, 15 } },
};

static uint8_t ega(uint8_t c)
{
    return plat_pal == PAL_EGA ? (c & 7) | ((c & 8) << 1) : c;  /* (the PCjr's: RGBI) */
}

static void set_reg(uint8_t reg, uint8_t c)
{
    union REGS r;
    r.w.ax = 0x1000;
    r.h.bl = reg;
    r.h.bh = ega(c);
    int86(0x10, &r, &r);
}

void cga_palette(uint8_t bg, uint8_t set, uint8_t bright)
{
    union REGS r;
    uint8_t i;
    if (plat_pal == PAL_CGA || plat_pal == PAL_TANDY) {
        r.h.ah = 0x0B;
        r.h.bh = 1;
        r.h.bl = set;
        int86(0x10, &r, &r);
        r.h.ah = 0x0B;
        r.h.bh = 0;
        r.h.bl = bg | (bright ? 0x10 : 0);
        int86(0x10, &r, &r);
        return;
    }
    set_reg(0, bg);
    for (i = 0; i < 3; ++i)
        set_reg(i + 1, set_rgbi[set][bright][i]);
    r.w.ax = 0x1001;            /* the border */
    r.h.bh = ega(bg);
    int86(0x10, &r, &r);
}

void video_init(void)
{
    union REGS r;
    r.w.ax = 0x0004;            /* 320x200, 4 colours */
    int86(0x10, &r, &r);
    cga_palette(1, 1, 1);
}

void video_frame(void)
{
}

/* the picture comes back: its four colours (pc_colours: the mode, the
 * palette, its light ones, then each pixel value's colour) */
void video_picture(void)
{
    cga_palette(pc_colours[3], pc_colours[1], pc_colours[2]);
}
