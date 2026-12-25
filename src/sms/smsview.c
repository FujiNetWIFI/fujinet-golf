/*
 * smsview.c -- view.h on the Master System: the picture on and off, and what
 * moves on it (view.asm decodes the picture, spr.asm makes the sprites,
 * text.asm the words round it).
 *
 * The next picture is made while the last one shows; when it is whole and
 * what stands on it is known (a pass of the game later), both go up in one
 * blank (smsint.asm).
 */
#include <string.h>
#include "sms.h"
#include "game.h"
#include "scr.h"
#include "plat.h"

uint8_t spr_hold;
static uint8_t spr_dirty;

void view_init(void)
{
    pm_wipe();
}

/* The picture's own tiles, art, words and colors into the chip again, after
 * a screen of words had it. */
void view_show(void)
{
    if (!view_dry)
        return;
    vdp_reg(1, R1_OFF);
    view_dry = 0;
    va_addr = VR_NAMES;
    va_len = 24 * 64;
    va_val = 0;
    va_fill();
    vw_upload();
    hud_load();
    sp_load();
    sp_none();
    va_addr = 0;
    va_len = 32;
    va_src = st_pic_pal;
    va_cram();
    if (sp_bar)
        sp_gauge();
    spr_dirty = 1;
    scr_show();
}

/* The picture is not this hole's: dark, until the next one is up. */
void view_blank(void)
{
    vw_dark();
    pm_wipe();
}

/* Once a frame (plat.c): the sprites made again when something moved; with
 * a picture that is ready, they and it are shown together. */
void spr_frame(void)
{
    if (flip_req || sat_req)
        return;                 /* (the last ones aren't up yet) */
    if (!view_done) {
        vw_settle();
        if (!spr_dirty || spr_hold || view_dry)
            return;
    } else if (view_dry) {
        return;                 /* (it goes up when the words go) */
    }
    sp_build();
    sp_seat = sp_shirt;
    spr_dirty = 0;
    if (view_done) {
        view_done = 0;
        spr_hold = 0;
        flip_req = 1;
    } else {
        sat_req = 1;
    }
}

/* ---- what moves ---- */
void pm_wipe(void)
{
    sp_ball = sp_pin_h = sp_bar = 0;
    sp_aim_y = sp_pose = 0xFF;
    spr_dirty = 1;
}

void pm_ball(uint16_t col, uint8_t line, uint8_t size, uint8_t shade)
{
    sp_ball_x = col;
    sp_ball_y = line;
    sp_ball = size > 3 ? 3 : size;
    sp_shade = shade;
    spr_dirty = 1;
}

void pm_aim(uint16_t quarter, uint8_t row)
{
    int16_t col = (int16_t)(quarter >> 2) - 3;
    if (row == sp_aim_y && col == sp_aim_x)
        return;
    sp_aim_x = col;
    sp_aim_y = row;
    spr_dirty = 1;
}

void pm_pin(uint16_t col, uint8_t line, uint8_t high)
{
    sp_pin_x = col;
    sp_pin_y = line;
    sp_pin_h = high;
    spr_dirty = 1;
}

/* he wears his seat's color (the scorecard's row) */
void pm_golfer(uint8_t pose, uint16_t foot_x, uint8_t foot_y)
{
    uint8_t seat = st[O_SUBJECT];
    sp_pose = pose;
    sp_man_x = foot_x;
    sp_man_y = foot_y;
    sp_shirt = seat < SEATS ? seat : 0;
    spr_dirty = 1;
}

void pm_bar(uint8_t level, uint8_t cursor)
{
    if (sp_bar && level == sp_level && cursor == sp_mark)
        return;
    sp_bar = 1;
    sp_level = level;
    sp_mark = cursor;
    sp_gauge();
    spr_dirty = 1;
}

void pm_bar_off(void)
{
    if (sp_bar) {
        sp_bar = 0;
        spr_dirty = 1;
    }
}
