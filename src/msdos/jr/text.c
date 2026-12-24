/*
 * text.c -- GOLFJR.EXE's text cells (text.h): a glyph's line is 8 pixels,
 * 4 bytes, each pair of pixels a byte through a 4-entry table for the
 * row's ink and ground (scra.asm's jr_run). The colours are the sixteen
 * RGBI ones, as mode 9 sets them; the picture's words' are the server's
 * (view_init).
 */
#include <string.h>
#include <i86.h>
#include <dos.h>
#include "scr.h"
#include "plat.h"
#include "msdos.h"
#include "text.h"
#include "jr.h"

/* each look's ink and ground */
uint8_t txt_look[N_LOOKS][2] = {
    { 15, 1 },          /* PAL_TEXT: white on blue */
    { 14, 4 },          /* PAL_TITLE: yellow on red */
    { 0, 7 },           /* PAL_HEAD: black on grey */
    { 0, 14 },          /* PAL_HILITE: black on yellow */
    { 7, 1 },           /* PAL_DIM */
    { 15, 1 }, { 12, 1 }, { 10, 1 }, { 14, 1 },     /* PAL_SEAT + 0..7: each seat's ink */
    { 11, 1 }, { 13, 1 }, { 7, 1 }, { 6, 1 },
    { 15, 0 },          /* LOOK_HUD: the words under the picture (view_init) */
    { 14, 0 },          /* LOOK_HEAD: ...and above it */
};

static uint8_t tab[4], tab_ink = 0xFF, tab_ground = 0xFF;

static void make(uint8_t ink, uint8_t ground)
{
    if (ink == tab_ink && ground == tab_ground)
        return;
    tab_ink = ink;
    tab_ground = ground;
    tab[0] = (uint8_t)(ground << 4 | ground);
    tab[1] = (uint8_t)(ground << 4 | ink);
    tab[2] = (uint8_t)(ink << 4 | ground);
    tab[3] = (uint8_t)(ink << 4 | ink);
}

void txt_cells(uint8_t row, uint8_t col, uint8_t n, uint8_t inv)
{
    const uint8_t *l = txt_look[scr_look(row)];
    if (inv)
        make(l[1], l[0]);
    else
        make(l[0], l[1]);
    jr_run((uint16_t)row * 320 + col * 4, scr_ch[row] + col, n, tab);
}

/* a text row is 8 lines: two in each of the four banks */
void txt_blank(uint8_t row)
{
    uint8_t ground = txt_look[scr_look(row)][1], k;
    for (k = 0; k < 4; ++k)
        _fmemset(MK_FP(jr_seg, (uint16_t)k * 0x2000 + (uint16_t)row * 320), ground * 0x11, 320);
}

void txt_begin(void)
{
}

void txt_show(void)
{
}
