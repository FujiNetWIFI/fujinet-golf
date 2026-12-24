/*
 * video.c -- the CoCo 1/2's display: PMODE 3 (the VDG's CG6: 128x192 in
 * four colours) at $1000, colour set 0: green, yellow, blue and red, and a
 * green border. A byte is four pixels, the leftmost in the high bits; a row
 * is 32 bytes. No artifact colours are used, so a PAL machine and an RGB
 * monitor show the same picture as an NTSC television.
 *
 * Row 0 of the 24 rows of words is the hole's heading, rows 1-17 (lines
 * 8-143) the picture, rows 18-23 the words under it.
 */
#include <string.h>
#include "cocoplat.h"
#include "cocotab.h"
#include "scr.h"
#include "input.h"
#include "plat.h"

#define SCREEN ((uint8_t *)0x1000)
#define PIA1B  (*(volatile uint8_t *)0xFF22)

extern const uint8_t fill2[];           /* gen/coco/tab2.asm: a class's four rows */
extern const uint8_t vdg3_rgb[], vdg3_cmp[];    /* ...the four colours as a CoCo 3's codes */

/* This program on a CoCo 3 (the launcher's held 2): the GIME shows the
 * VDG's four colours through its palette's first four slots, which power
 * on set for a composite monitor. They are set here for the monitor there
 * is (coco_swap: 1 composite), as the CoCo 3's own program does. */
static uint8_t on3;

static void video_palette(void)
{
    const uint8_t *p = coco_swap ? vdg3_cmp : vdg3_rgb;
    uint8_t i;
    if (on3)
        for (i = 0; i < 4; ++i)
            ((volatile uint8_t *)0xFFB0)[i] = p[i];
}

/* The SAM: video mode V2..V0 = 110 (6K: the VDG's CG6 and RG6), the
 * display at $1000 (F6..F0 = $1000 / 512 = 8: F3 set). Each bit has a
 * clear address and a set address one above it. */
static void sam_set(void)
{
    asm {
        sta     $FFC0           ; V0 = 0
        sta     $FFC3           ; V1 = 1
        sta     $FFC5           ; V2 = 1
        sta     $FFC6           ; F0 = 0
        sta     $FFC8           ; F1 = 0
        sta     $FFCA           ; F2 = 0
        sta     $FFCD           ; F3 = 1
        sta     $FFCE           ; F4 = 0
        sta     $FFD0           ; F5 = 0
        sta     $FFD2           ; F6 = 0
    }
}

void video_init(void)
{
    on3 = *(uint8_t *)0xFFF8 == 0xFE;   /* (a CoCo 3's IRQ vector is $FEF7) */
    memset(SCREEN, 0xAA, 6144);         /* blue: the words' ground */
    video_palette();
    sam_set();
    PIA1B = (PIA1B & 0x07) | 0xE0;      /* graphics, CG6, colour set 0 */
#ifdef VIDEO_CARD
    {   /* The test card: the ten classes' fills in bands of 13 lines down
         * the picture's place, each with a square of red (16 pixels by 16
         * lines: the pixel's width can be measured), the heading's row
         * red and the six rows under blue. */
        uint8_t y, c;
        memset(SCREEN, 0xFF, 8 * 32);
        for (y = 0; y < 130; ++y) {
            c = y / 13;
            memset(SCREEN + (uint16_t)(y + 8) * 32, fill2[(c << 2) | ((y + 8) & 3)], 32);
            if (c & 1 && y % 13 < 8)
                memset(SCREEN + (uint16_t)(y + 8) * 32 + 14, 0xFF, 4);
        }
        for (y = 130; y < 136; ++y)
            memset(SCREEN + (uint16_t)(y + 8) * 32, 0x55, 32);
    }
#endif
}

/* (a CoCo 3's: this screen is never dark, and its border is the mode's green) */
void video_light(uint8_t on)
{
    (void)on;
}

void video_border(uint8_t c)
{
    (void)c;
}

/* CLEAR: a CoCo 3's other monitor */
void video_swap(void)
{
    coco_swap ^= 1;
    video_palette();
}

/* 1: the monitor is to be asked for (a CoCo 3) */
uint8_t video_asks(void)
{
    return on3;
}
