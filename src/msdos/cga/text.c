/*
 * text.c -- GOLF.EXE's text cells (text.h): a glyph's line is 8 pixels, 2
 * bytes, each of its 4-pixel halves a byte through a 16-entry table for
 * the row's ink and ground (scra.asm's cga_run).
 *
 * The text screens are palette 1's light colours on blue (0 blue, 1 light
 * cyan, 2 light magenta, 3 white: txt_begin). The picture has its own
 * palette (video.c's video_picture: the server's), and its words are in
 * it: their ink and ground are the server's too (view_init).
 */
#include <string.h>
#include <i86.h>
#include <dos.h>
#include "scr.h"
#include "plat.h"
#include "msdos.h"
#include "text.h"
#include "cga.h"

/* each look's ink and ground, among the screen's four colours */
uint8_t txt_look[N_LOOKS][2] = {
    { 3, 0 },           /* PAL_TEXT */
    { 3, 2 },           /* PAL_TITLE */
    { 0, 1 },           /* PAL_HEAD */
    { 0, 3 },           /* PAL_HILITE */
    { 1, 0 },           /* PAL_DIM */
    { 0, 3 }, { 0, 1 }, { 0, 2 }, { 3, 2 },     /* PAL_SEAT + 0..7: four colours */
    { 1, 0 }, { 2, 0 }, { 3, 0 }, { 1, 2 },     /*  can't tell eight apart */
    { 3, 0 },           /* LOOK_HUD: the words under the picture (view_init) */
    { 3, 0 },           /* LOOK_HEAD: ...and above it */
};

static uint8_t tab[16], tab_ink = 0xFF, tab_ground = 0xFF;

static void make(uint8_t ink, uint8_t ground)
{
    uint8_t n, x, b;
    if (ink == tab_ink && ground == tab_ground)
        return;
    tab_ink = ink;
    tab_ground = ground;
    for (n = 0; n < 16; ++n) {
        b = 0;
        for (x = 0; x < 4; ++x)
            b = (uint8_t)(b << 2 | (n & (8 >> x) ? ink : ground));
        tab[n] = b;
    }
}

void txt_cells(uint8_t row, uint8_t col, uint8_t n, uint8_t inv)
{
    const uint8_t *l = txt_look[scr_look(row)];
    if (inv)
        make(l[1], l[0]);
    else
        make(l[0], l[1]);
    cga_run((uint16_t)row * 320 + col * 2, scr_ch[row] + col, n, tab);
}

void txt_blank(uint8_t row)
{
    uint8_t ground = txt_look[scr_look(row)][1], k;
    for (k = 0; k < 8; ++k)
        _fmemset(MK_FP(0xB800, (uint16_t)row * 320 + (k >> 1) * 80 + (k & 1) * 0x2000),
                 ground * 0x55, 80);
}

/* a text screen comes: its four colours */
void txt_begin(void)
{
    cga_palette(1, 1, 1);
}

void txt_show(void)
{
}
