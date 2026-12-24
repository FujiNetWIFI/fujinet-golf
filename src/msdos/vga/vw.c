/*
 * vw.c -- GOLFVGA.EXE's picture (vw.h): the server sends classes, and the
 * shading is made here, as server/internal/ibmpc/vga.go makes it for
 * refview (the same integers: the gate compares the bytes). The sky is a
 * ramp of the DAC's colours from the picture's top to the horizon; a
 * ground class a ramp from the horizon to the bottom row; a tree's runs
 * down the whole picture; a level is a step of the ramp and two bits of
 * the way to the next, which a row's even and odd pixels share out; the
 * map is one step throughout. So a class in a row is two colours, one at
 * even x and one at odd (vw_pair, made when the row begins), and the
 * grain, where the class has one, adds to some pixels (vwa.asm).
 */
#include <string.h>
#include <i86.h>
#include <dos.h>
#include "game.h"
#include "view.h"
#include "vw.h"
#include "pctab.h"

uint16_t vw_base;               /* the place: its line's offset in the screen, */
uint16_t vw_x;                  /*  the pixels of the row so far */
uint8_t vw_pair[N_CLASSES * 2]; /* each class's colours in this row: at even x, at odd */
uint16_t vw_off;                /* the row's grain begins this far into the noise */
static uint8_t horizon, flat;   /* the scene's: the horizon's row (0: none), a map */

/* which of a row's two pixels take the next step, by the quarter */
static const uint8_t dither[2][2] = { { 0, 2 }, { 3, 1 } };     /* [x & 1][y & 1] */

/* level t as row y's two steps, none past top */
static void steps(uint16_t t, uint8_t y, uint8_t top, uint8_t *r)
{
    uint8_t s = (uint8_t)(t >> 2), f = (uint8_t)t & 3, x, v;
    for (x = 0; x < 2; ++x) {
        v = s;
        if (f > dither[x][y & 1])
            ++v;
        r[x] = v > top ? top : v;
    }
}

void vw_scene(void)
{
    flat = view_hdr[SN_KIND] == SK_MAP;
    horizon = view_hdr[SN_HORIZON];
    if (horizon == NO_HORIZON)
        horizon = 0;
}

void vw_row(uint8_t y)
{
    uint8_t sky[2], ground[2], tree[2], c, *p = vw_pair;
    const uint8_t *s;
    vw_base = VW_LINE(y + VIEW_TOP);
    vw_x = 0;
    vw_off = pc_rowoff[y & 63];
    sky[0] = sky[1] = SKY_SHADES - 1;
    ground[0] = ground[1] = 0;
    if (flat) {
        ground[0] = ground[1] = tree[0] = tree[1] = MAP_STEP;
    } else {
        if (y < horizon && horizon > 1)
            steps((uint16_t)y * (4 * SKY_SHADES - 1) / (uint16_t)(horizon - 1), y, SKY_SHADES - 1, sky);
        if (y >= horizon && horizon < VIEW_H - 1)
            steps((uint16_t)(y - horizon) * (4 * RAMP_TOP - 1) / (uint16_t)(VIEW_H - 1 - horizon), y, RAMP_TOP, ground);
        steps((uint16_t)y * (4 * RAMP_TOP - 1) / (VIEW_H - 1), y, RAMP_TOP, tree);
    }
    for (c = 0; c < N_CLASSES; ++c, p += 2) {
        switch (pc_kind[c]) {
        case VK_SKY:
            s = sky;
            break;
        case VK_GROUND:
            s = ground;
            break;
        case VK_TREE:
            s = tree;
            break;
        default:
            p[0] = p[1] = pc_start[c];
            continue;
        }
        p[0] = pc_start[c] + s[0];
        p[1] = pc_start[c] + s[1];
    }
}

/* lines 8-175 */
void vw_clear(void)
{
    _fmemset(MK_FP(VW_SEG, VW_LINE(VIEW_TOP)), pc_things[PT_PAPER], (uint16_t)VIEW_H * 320);
}
