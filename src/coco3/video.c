/*
 * video.c -- the CoCo 3's display: the GIME at 320x200 in 16 colours
 * ($FF99 = $3E), 160 bytes a line, two pixels a byte (the left one in the
 * high nibble). HVEN ($FF9F bit 7) makes the line stride 256 bytes, so an
 * 8K block holds 32 whole lines: line y is in block SCR_BLOCK + y / 32 at
 * $C000 + (y % 32) * 256 + x / 2 when that block is mapped into slot 6
 * ($C000-$DFFF). The screen is blocks $30-$36 (a 128K machine's first
 * seven; on a 512K one the same physical RAM), the video start $60000.
 *
 * Slot 6 is normally the Disk ROM's copy ($3E): DriveWire runs from it, so
 * whatever maps a screen block puts $3E back before the link is called.
 *
 * Row 0 of the 25 rows of words is the hole's heading, rows 1-21 (lines
 * 8-175) the picture, rows 22-24 the words under it. The palette is one
 * of two (gen/coco/tab3.asm): an RGB monitor's, a composite one's.
 */
#include <string.h>
#include "cocoplat.h"
#include "cocotab.h"
#include "cocodraw.h"
#include "scr.h"
#include "input.h"
#include "plat.h"

#define SCR_BLOCK 0x30
#define SLOT6 ((uint8_t *)0xC000)

extern const uint8_t pal3_rgb[], pal3_cmp[], fill3[];   /* gen/coco/tab3.asm */

static uint8_t lit, border;             /* the palette is up; the border's slot */

/* the palette for the monitor chosen (all black while a screen is drawn) */
void video_palette(void)
{
    const uint8_t *p = coco_swap ? pal3_cmp : pal3_rgb;
    uint8_t i;
    for (i = 0; i < 16; ++i)
        ((volatile uint8_t *)0xFFB0)[i] = lit ? p[i] : 0;
    *(volatile uint8_t *)0xFF9A = lit ? p[border] : 0;
}

void video_light(uint8_t on)
{
    lit = on;
    video_palette();
}

void video_border(uint8_t c)
{
    border = c;
    video_palette();
}

void video_init(void)
{
    uint8_t b;
    asm { orcc #$50 }
    for (b = 0; b < 7; ++b) {           /* the screen: all colour 0 */
        MMU6 = SCR_BLOCK + b;
        memset(SLOT6, 0, 8192);
    }
    MMU6 = ROM_BLOCK;
    asm { andcc #$EF }
    lit = 1;
    video_palette();
    *(volatile uint8_t *)0xFF90 = 0x4C;     /* CoCo 3 mode, MMU on, constant page */
    *(volatile uint8_t *)0xFF98 = 0x80;     /* graphics, 1 line a row */
    *(volatile uint8_t *)0xFF99 = 0x3E;     /* 200 lines, 160 bytes, 16 colours */
    *(volatile uint8_t *)0xFF9A = 0x00;     /* the border: colour 0 */
    *(volatile uint8_t *)0xFF9C = 0x00;
    *(volatile uint8_t *)0xFF9D = 0xC0;     /* the screen at $60000 (/8) */
    *(volatile uint8_t *)0xFF9E = 0x00;
    *(volatile uint8_t *)0xFF9F = 0x80;     /* HVEN: 256-byte lines */
#ifdef VIDEO_CARD
    {   /* The test card: the ten classes in bands of 16 lines down the
         * picture's place, each with a white square of 40 pixels by 16
         * lines (the pixel's width can be measured); under the picture,
         * the palette's sixteen colours side by side. */
        uint8_t y, c;
        uint16_t x;
        asm { orcc #$50 }
        for (y = 8; y < 200; ++y) {
            uint8_t *line;
            MMU6 = SCR_BLOCK + (y >> 5);
            line = SLOT6 + ((uint16_t)(y & 31) << 8);
            if (y < 168) {
                c = (y - 8) >> 4;
                memset(line, fill3[c], 160);
                if (c & 1)
                    memset(line + 70, P3_WHITE * 17, 20);
            } else if (y >= 176) {
                for (x = 0; x < 160; ++x)
                    line[x] = (uint8_t)(x / 10) * 17;
            }
        }
        MMU6 = ROM_BLOCK;
        asm { andcc #$EF }
    }
#endif
}

/* 1: the monitor is to be asked for */
uint8_t video_asks(void)
{
    return 1;
}

/* CLEAR: the other monitor's palette */
void video_swap(void)
{
    coco_swap ^= 1;
    video_palette();
}
