/*
 * view.c -- view.h on the NES: the picture on and off, the words under it,
 * and what moves (src/nes/view.s decodes the picture, src/nes/spr.s makes
 * the sprites).
 *
 * The next picture is written to the tiles' other copy while the last one
 * shows; when it is whole and what stands on it is known (a pass of the
 * game later), both go up at a frame's start (crt0.s's flip).
 */
#include <string.h>
#include "nes.h"
#include "game.h"
#include "scr.h"
#include "plat.h"

#define COLS 32

/* a row's letters: the font's form (scr.c's forms: 0 to 2 an ink, 3 white
 * on a bar). The hole on blue; whose shot, yellow; how far; the club, cyan;
 * the green's fall; what the last shot did; the keys, green. */
static const uint8_t hud_form[HUD_ROWS + 1] = { 3, 1, 0, 1, 0, 0, 2 };

void view_init(void)
{
    pm_wipe();
}

void view_show(void)
{
    disp_mode = DM_PIC;
    ppu_direct = 0;
}

/* The picture is not this hole's: black, until the next one is up. (A flip
 * asked for and not made yet would be the old one's.) */
void view_blank(void)
{
    uint8_t i;
    flip_req = 0;
    view_done = 0;
    for (i = 1; i < 16; ++i)
        pal_pic[i] = 0x0F;
    pm_wipe();
}

/* Once a frame (plat.c): the sprites made again when something moved; with
 * a picture that is ready, they and it are shown together. */
void spr_frame(void)
{
    uint8_t page;
    if (flip_req || oam_next)
        return;                 /* (the last ones aren't up yet) */
    if (!view_done && !spr_dirty)
        return;
    page = spr_build();
    flip_shirt = sp_shirt;
    spr_dirty = 0;
    if (view_done) {
        view_done = 0;
        oam_flip = page;
        flip_req = 1;
    } else {
        oam_next = page;
    }
}

/* ---- the words ---- */
void hud_text(uint8_t row, uint8_t col, const char *s)
{
    uint8_t cells[COLS], n = 0, form;
    if (row > HUD_ROWS)
        return;
    form = hud_form[row];
    while (*s && col + n < COLS)
        cells[n++] = nes_cell(*s++, form);
    if (n)
        nes_put(NT_PIC + (uint16_t)(HUD_ROW + row) * 32 + col, cells, n);
}

void hud_clear(uint8_t row)
{
    if (row <= HUD_ROWS)
        nes_fill(NT_PIC + (uint16_t)(HUD_ROW + row) * 32, nes_cell(' ', hud_form[row]), COLS);
}

/* ---- what moves ---- */
void pm_wipe(void)
{
    sp_ball = sp_pin_h = sp_bar = 0;
    sp_aim_y = sp_pose = 0xFF;
    spr_dirty = 1;
}

void pm_ball(uint16_t x, uint8_t y, uint8_t size, uint8_t sy)
{
    sp_ball_x = x;
    sp_ball_y = y;
    sp_ball = size > 3 ? 3 : size;
    sp_shade = sy;
    spr_dirty = 1;
}

void pm_aim(uint16_t xq, uint8_t row)
{
    int16_t x = (int16_t)(xq >> 2) - 3;
    if (row == sp_aim_y && x == sp_aim_x)
        return;
    sp_aim_x = x;
    sp_aim_y = row;
    spr_dirty = 1;
}

void pm_pin(uint16_t x, uint8_t y, uint8_t h)
{
    sp_pin_x = x;
    sp_pin_y = y;
    sp_pin_h = h;
    spr_dirty = 1;
}

/* he wears his seat's colour (the scorecard's row) */
void pm_golfer(uint8_t pose, uint16_t bx, uint8_t by)
{
    uint8_t s = st[O_SUBJECT];
    sp_pose = pose;
    sp_man_x = bx;
    sp_man_y = by;
    sp_shirt = nes_shirts[s < SEATS ? s : 0];
    spr_dirty = 1;
}

void pm_bar(uint8_t level, uint8_t cursor)
{
    if (sp_bar && level == sp_level && cursor == sp_mark)
        return;
    sp_bar = 1;
    sp_level = level;
    sp_mark = cursor;
    spr_dirty = 1;
}

void pm_bar_off(void)
{
    if (sp_bar) {
        sp_bar = 0;
        spr_dirty = 1;
    }
}
