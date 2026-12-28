/*
 * title.c -- the Apple IIgs's title: a hole from its tee with the game's
 * name over it (server/internal/look/apple2gs.go draws the same), its
 * tune, and the disk's other two programs a key away.
 */
#include <string.h>
#include "game.h"
#include "scr.h"
#include "input.h"
#include "plat.h"
#include "sound.h"
#include "a2.h"
#include "gs.h"

void plat_switch(uint8_t flags);

#define SIZE  3                         /* the name's letters: so many times as large */
#define LEFT  ((320 - 12 * 8 * SIZE) / 2)
#define TOP   8

#define NAME_LETTERS 12                 /* (title_font: gen/apple2gs/gs0.s) */

/* The name once in one colour: its letters' pixels SIZE wide, moved by dx
 * and dy, each `more` wider and `tall` high. (apple2gs.Screen.Big.) */
static void coat(int8_t dx, int8_t dy, uint8_t more, uint8_t tall, uint8_t slot)
{
    uint8_t at, row, col, from, bits;
    const uint8_t *glyph = title_font;
    for (at = 0; at < NAME_LETTERS; ++at) {
        for (row = 0; row < 8; ++row) {
            bits = *glyph++;
            for (col = 0; bits; ++col, bits <<= 1) {
                if (!(bits & 0x80))
                    continue;
                from = col;             /* a run of its pixels, in one go */
                while (bits & 0x80) {
                    bits <<= 1;
                    ++col;
                }
                gp_x = LEFT + dx + at * (8 * SIZE) + from * SIZE;
                gp_y = TOP + dy + row * SIZE;
                gp_w = (col - from) * SIZE + more;
                gp_h = tall;
                gp_v = slot;
                gs_call(GS_RECT);
            }
        }
        frame_tick();
    }
}

void title(void)
{
    const uint8_t *p = title_scene;
    uint16_t left = TITLE_LEN;
    uint8_t n;
    uint16_t bx;

    view_blank();
    hud_clear(0);
    hud_clear(1);
    hud_clear(2);
    hud_clear(3);
    hud_text(0, 7, "EIGHT PLAYERS, ANY MACHINE");
    hud_text(1, 3, "COURSES BY EVERYONE: BUILD YOUR OWN");
    hud_text(2, 14, "PRESS " TXT_FIRE);
    hud_text(3, 1, "H: HI-RES  D: DOUBLE HI-RES  ESC: QUIT");
    view_show();
    view_begin(0);
    while (left) {
        n = left > 200 ? 200 : (uint8_t)left;
        view_feed(p, n);
        frame_tick();
        p += n;
        left -= n;
    }
    coat(-1, -1, 3, SIZE + 4, GS_BLACK);
    coat(1, 2, 0, SIZE, GS_RED);
    coat(0, 0, 0, SIZE, GS_WHITE);
    bx = LE16(view_hdr + SN_BALLX);
    pm_pin(LE16(view_hdr + SN_PINX), view_hdr[SN_PINY], view_hdr[SN_PINH]);
    pm_ball(bx, view_hdr[SN_BALLY], 2, 0xFF);
    pm_golfer(4, bx, view_hdr[SN_BALLY]);
    snd_tune();
    do {
        tick();
        if (ev_key == 'H')
            plat_switch(0);
        else if (ev_key == 'D')
            plat_switch(A2F_DHGR);
        else if (ev_key == KEY_ESC)
            plat_quit();
    } while (!ev_btn && ev_key == KEY_NONE);
    snd_cue(UI_GO, 0);
    view_blank();                       /* (its scene is not the game's) */
    hud_clear(0);
    hud_clear(1);
    hud_clear(2);
    hud_clear(3);
}
