/*
 * view.c -- view.h on the Atari 7800: the picture on and off, the words
 * round it, and what moves (view.s decodes the picture, spr.s makes the
 * lists of what stands on it).
 *
 * There is one picture: the next one draws itself over the last, from the
 * top, as its bytes come. What moves is MARIA's objects, in lists of two
 * sets, one shown while the other is made: a frame shows all of a move.
 */
#include <string.h>
#include "a78.h"
#include "game.h"
#include "scr.h"
#include "plat.h"
#include "input.h"

#define NOT 0xFF

uint8_t view_sv, view_whole;
uint8_t view_hdr[SCENE_HDR];
static uint8_t got;                     /* the header's bytes so far; past it: the rows */
uint8_t view_dark;                      /* the picture's colors are black: view_blank */
static uint8_t spr_dirty;
uint8_t bar_at;                         /* the gauge as drawn is filled so many rows */

void view_init(void)
{
    spr_init();
    got = SCENE_HDR;
    vw_row = VIEW_H;
    view_dark = 1;
    pm_wipe();
    ga_from = ga_set = 0;               /* the gauge, empty (under its line always full) */
    ga_end = BAR_MAX + BAR_LOW + 1;
    ga_rows();
}

void view_begin(uint8_t sv)
{
    view_sv = sv;
    view_whole = 0;
    got = 0;
    if (view_dark)
        vw_clear();
    pm_wipe();
    spr_frame();                        /* (off before the new picture is under them) */
    vw_home();
}

void view_feed(const uint8_t *p, uint8_t n)
{
    while (n && got < SCENE_HDR) {
        view_hdr[got++] = *p++;
        --n;
        if (got == SCENE_HDR) {
            col_kind = view_hdr[SN_KIND] != SK_VIEW;
            col_set();
            view_dark = 0;
        }
    }
    if (!n || view_whole)
        return;
    input_poll();
    vw_left = n;
    vw_feed(p);
    if (vw_row >= VIEW_H)
        view_whole = 1;
}

/* The picture is not this hole's: black, until the next one draws itself. */
void view_blank(void)
{
    view_whole = 0;
    got = SCENE_HDR;
    vw_row = VIEW_H;
    view_dark = 1;
    col_dark();
    pm_wipe();
}

void view_show(void)
{
    m_show(M_PIC);
}

/* Once a frame (plat.c): the lists made again when something moved. */
void spr_frame(void)
{
    if (!spr_dirty || flip_req)
        return;                         /* (the last ones aren't up yet) */
    spr_dirty = 0;
    spr_build();
    flip_req = 1;
}

/* ---- the words ---- */
void hud_text(uint8_t row, uint8_t col, const char *s)
{
    if (row > HUD_ROWS)
        return;
    input_poll();
    ce_to = HUD_ROW(row) + col;
    ce_from = (const uint8_t *)s;
    ce_room = SCR_COLS - col;
    cells();
}

void hud_clear(uint8_t row)
{
    if (row <= HUD_ROWS)
        memset(HUD_ROW(row), 0, SCR_COLS);
}

/* ---- what moves ---- */
/* is any of it on the picture? (16 pixels wide at most; one left of it is
 * MARIA's number for that as its low byte) */
static uint8_t seen(uint16_t x)
{
    return (uint16_t)(x + 15) < VIEW_W + 15;
}

void pm_wipe(void)
{
    sp_ball = sp_pin_h = sp_bar = 0;
    sp_aim_y = sp_pose = sp_mark_y = NOT;
    spr_dirty = 1;
}

void pm_ball(uint16_t x, uint8_t y, uint8_t size, uint8_t sy)
{
    sp_ball = !seen(x - 1) ? 0 : size > 3 ? 3 : size;
    sp_ball_x = (uint8_t)x;
    sp_ball_y = y;
    sp_shad_y = sy;
    spr_dirty = 1;
}

void pm_aim(uint16_t xq, uint8_t row)
{
    uint8_t x = (uint8_t)(xq >> 2) - 2;
    if (row == sp_aim_y && x == sp_aim_x)
        return;
    sp_aim_x = x;
    sp_aim_y = row;
    spr_dirty = 1;
}

void pm_pin(uint16_t x, uint8_t y, uint8_t h)
{
    if (!seen(x) || y >= VIEW_H)
        h = 0;
    else if (h == 1)
        h = 2;
    if (h > y + 9)                      /* (the flag well over the picture's top: the pole is all) */
        h = y + 9;
    sp_pin_x = (uint8_t)x;
    sp_pin_y = y;
    sp_pin_h = h;
    spr_dirty = 1;
}

/* he wears his seat's color */
void pm_golfer(uint8_t pose, uint16_t bx, uint8_t by)
{
    uint8_t seat = st[O_SUBJECT];
    sp_pose = pose != NOT && seen(bx - 15) && by < VIEW_H ? pose : NOT;
    sp_man_x = (uint8_t)bx;
    sp_man_y = by;
    shirt = seat < SEATS ? seat : 0;
    spr_dirty = 1;
}

void pm_bar_off(void)
{
    if (sp_bar) {
        sp_bar = 0;
        spr_dirty = 1;
    }
}

/* The gauge filled level rows above the line (to BAR_MAX); cursor: the
 * falling mark's place in rows above the line (under it: negative; 0x80:
 * none). Only the rows between the last level and this one are drawn. */
void pm_bar(uint8_t level, uint8_t cursor)
{
    uint8_t mark = cursor == 0x80 ? NOT : BAR_ZERO - cursor;
    if (level > BAR_MAX)
        level = BAR_MAX;
    if (level != bar_at) {
        ga_set = level > bar_at;
        ga_from = BAR_MAX - (ga_set ? level : bar_at);
        ga_end = BAR_MAX - (ga_set ? bar_at : level);
        ga_rows();
        bar_at = level;
    }
    if (!sp_bar || mark != sp_mark_y) {
        sp_bar = 1;
        sp_mark_y = mark;
        spr_dirty = 1;
    }
}
