/*
 * zxview.c -- scr.h and view.h on the ZX Spectrum: 24 rows of 32 letters,
 * or the picture (17 rows of cells) between a row of words and six more.
 *
 * There is one screen. While words are up the picture goes on being kept,
 * clean, in memory (view.asm: a scene that comes is decoded and not shown),
 * so its return is a copy and not a decoding.
 *
 * What moves is given here to thing.asm in cells: where a thing is, and
 * which cells it left and came to. The geometry is server/internal/zx/
 * things.go's.
 */
#include <string.h>
#include "game.h"
#include "scr.h"
#include "view.h"
#include "zx.h"

#define FEED_PART 24

static uint8_t words = 1;       /* the screen is words, not the picture */
static uint8_t hidden;          /* ...and not to be seen till scr_show */
static uint8_t row_attr[SCR_ROWS];
static uint8_t row_from[SCR_ROWS], row_past[SCR_ROWS];  /* a row's cells with letters */
static uint8_t turn_col[SCR_ROWS], turn_len[SCR_ROWS];  /* ...and those shown inverse */
static char hud[1 + HUD_ROWS][SCR_COLS];                /* the picture's words */

/* TEXT, TITLE, HEAD, HILITE, DIM */
static const uint8_t palette[] = {
    ZX_ATTR(ZX_WHITE, ZX_BLACK), ZX_ATTR(ZX_BLACK, ZX_GREEN), ZX_ATTR(ZX_WHITE, ZX_BLUE),
    ZX_ATTR(ZX_BLACK, ZX_YELLOW), ZX_DULL(ZX_GREEN, ZX_BLACK),
};

/* ---- words ---- */
static void colour(uint8_t row)         /* a row's, all of it */
{
    turn_len[row] = 0;
    if (!hidden)
        zs_attr(row, 0, SCR_COLS, row_attr[row]);
}

void scr_init(void)
{
}

void scr_begin(void)
{
    zt_flush();                         /* (no cell stays marked while the picture is away) */
    zv_dry = 1;
    words = hidden = 1;
    zx_border(ZX_BLACK);
    zs_clear();
    memset(row_attr, palette[PAL_TEXT], sizeof(row_attr));
    memset(row_from, SCR_COLS, sizeof(row_from));
    memset(row_past, 0, sizeof(row_past));
    memset(turn_len, 0, sizeof(turn_len));
}

void scr_row(uint8_t row, uint8_t pal)
{
    uint8_t attr = pal >= PAL_SEAT ? zt_seats[(pal - PAL_SEAT) & 7] : palette[pal];
    if (row_attr[row] == attr && !turn_len[row])
        return;
    row_attr[row] = attr;
    colour(row);
}

void scr_text(uint8_t row, uint8_t col, const char *text)
{
    uint8_t len = strlen(text);
    if (turn_len[row])
        colour(row);
    if (col >= SCR_COLS || !len)
        return;
    if (len > SCR_COLS - col)
        len = SCR_COLS - col;
    if (col < row_from[row])
        row_from[row] = col;
    if (col + len > row_past[row])
        row_past[row] = col + len;
    zs_put(row, col, text, len);
}

void scr_inverse(uint8_t row, uint8_t col, uint8_t len)
{
    uint8_t attr = row_attr[row];
    if (turn_len[row])
        colour(row);
    if (col >= SCR_COLS || !len)
        return;
    if (len > SCR_COLS - col)
        len = SCR_COLS - col;
    turn_col[row] = col;
    turn_len[row] = len;
    if (!hidden)
        zs_attr(row, col, len, (attr & 0x40) | (attr & 7) << 3 | (attr >> 3 & 7));
}

void scr_clear_row(uint8_t row)
{
    if (turn_len[row])
        colour(row);
    if (row_past[row] > row_from[row])
        zs_wipe(row, row_from[row], row_past[row] - row_from[row]);
    row_from[row] = SCR_COLS;
    row_past[row] = 0;
}

void scr_scroll(uint8_t row, uint8_t len, uint8_t rise)
{
    (void)row;
    (void)len;
    (void)rise;
}

void scr_show(void)
{
    uint8_t row, len;
    if (!hidden)
        return;
    hidden = 0;
    for (row = 0; row < SCR_ROWS; ++row) {
        len = turn_len[row];
        colour(row);
        if (len)
            scr_inverse(row, turn_col[row], len);
    }
}

/* ---- the picture's words ---- */
static uint8_t hud_at(uint8_t row)
{
    return row ? ZX_HUD_TOP - 1 + row : 0;
}

/* Only the letters that are not there already are drawn: a row is written
 * again whole for a number that changed. */
void hud_text(uint8_t row, uint8_t col, const char *text)
{
    char *kept = hud[row] + col;
    uint8_t spot, first = 0xFF, last = 0;
    if (row > HUD_ROWS)
        return;
    for (spot = col; spot < SCR_COLS && *text; ++spot, ++text, ++kept)
        if (*kept != *text) {
            *kept = *text;
            if (first == 0xFF)
                first = spot;
            last = spot;
        }
    if (!words && first != 0xFF)
        zs_put(hud_at(row), first, hud[row] + first, last - first + 1);
}

void hud_clear(uint8_t row)
{
    if (row > HUD_ROWS)
        return;
    memset(hud[row], ' ', SCR_COLS);
    if (!words)
        zs_wipe(hud_at(row), 0, SCR_COLS);
}

/* ---- what is on the picture ---- */

/* as the game last said it: the rigs hold the screen to the model with this
 * (server/cmd/zxcheck reads it, field by field) */
struct {
    uint16_t pin_x;
    uint8_t pin_y, pin_h;
    uint16_t aim_x;
    uint8_t aim_row;            /* 0xFF: none */
    uint8_t pose, seat;         /* 0xFF: nobody */
    uint16_t man_x;
    uint8_t man_y;
    uint16_t ball_x;
    uint8_t ball_y, size, shade;
    uint8_t level, mark;        /* 0xFF: no gauge */
} zt_said;

static struct zx_box pin_box, aim_box, man_box, ball_box, dark_box, was;
static const struct zx_box bar_box = { ZX_GAUGE_TOP, ZX_GAUGE_COL, ZX_PIC_R - ZX_GAUGE_TOP, 1 };

static void moved(struct zx_box *box)   /* from was to there */
{
    zt_mark(&was);
    zt_mark(box);
}

/* The mark is an arrow, all of it in one row of cells: under the horizon's,
 * and under the pin's foot. */
static void aim_place(void)
{
    uint16_t left;
    uint8_t row, line, art, shift;
    was = aim_box;
    aim_box.rows = zt_aim_on = 0;
    if (zt_said.aim_row != 0xFF) {
        left = zt_said.aim_x >> 2;
        left = left > ZX_AIM_WIDE / 2 ? left - ZX_AIM_WIDE / 2 : 0;
        if (left > ZX_PIC_W - ZX_AIM_WIDE)
            left = ZX_PIC_W - ZX_AIM_WIDE;
        row = zt_said.aim_row;
        if (zt_said.pin_h && zt_said.pin_y > row)
            row = zt_said.pin_y;
        row = (row >> 3) + 1;
        if (row > ZX_AIM_LAST)
            row = ZX_AIM_LAST;
        shift = (uint8_t)left & 7;
        for (line = 0; line < 8; ++line) {
            art = zt_aim[line];
            zt_aim_bits[line] = art >> shift;
            zt_aim_bits[8 + line] = shift ? art << (8 - shift) : 0;
        }
        aim_box.row = zt_aim_row = row;
        aim_box.col = zt_aim_col = (uint8_t)left >> 3;
        aim_box.cols = zt_aim_wide = shift + ZX_AIM_WIDE > 8 ? 2 : 1;
        aim_box.rows = zt_aim_on = 1;
    }
    moved(&aim_box);
}

void pm_aim(uint16_t aim_x, uint8_t row)
{
    if (zt_said.aim_row == row && (row == 0xFF || zt_said.aim_x == aim_x))
        return;
    zt_said.aim_x = aim_x;
    zt_said.aim_row = row;
    aim_place();
}

/* The pole one pixel wide, or two when it is near; the flag, a third of its
 * height, to the right of its top. */
void pm_pin(uint16_t pin_x, uint8_t pin_y, uint8_t tall)
{
    uint8_t col, high = tall, wide = 1, flag, head, line, len, from, dot, *bits;
    uint16_t pole;
    zt_said.pin_x = pin_x;
    zt_said.pin_y = pin_y;
    zt_said.pin_h = tall;
    was = pin_box;
    pin_box.rows = zt_pin_on = 0;
    if (tall && pin_x < ZX_PIC_W && pin_y < ZX_PIC_H) {
        if (high > pin_y + 1)
            high = pin_y + 1;
        if (high >= ZX_PIN_NEAR)
            wide = 2;
        flag = high / 3;
        if (flag < 2)
            flag = 2;
        if (flag > 8)
            flag = 8;
        head = pin_y + 1 - high;
        col = (uint8_t)pin_x & 7;
        pole = (wide == 2 ? 0xC000 : 0x8000) >> col;
        zt_pin_pole[0] = pole >> 8;
        zt_pin_pole[1] = (uint8_t)pole;
        zt_pin_pole[2] = 0;
        memset(zt_pin_flag, 0, sizeof(zt_pin_flag));
        for (line = 0; line < flag; ++line) {
            bits = zt_pin_flag + (head & 7) + line;
            /* (a mask that moves, not 0x80 >> n: zsdcc -SO2 lost the n) */
            dot = 0x80;
            for (from = col + wide; from & 7; --from)
                dot >>= 1;
            if (col + wide >= 8)
                bits += 16;
            for (len = flag - line; len; --len) {
                *bits |= dot;
                dot >>= 1;
                if (!dot) {
                    dot = 0x80;
                    bits += 16;
                }
            }
        }
        pin_box.row = zt_pin_top = head >> 3;
        zt_pin_end = pin_y >> 3;
        pin_box.rows = zt_pin_end - zt_pin_top + 1;
        pin_box.col = zt_pin_col = (uint8_t)pin_x >> 3;
        pin_box.cols = 3;
        zt_pin_head = head;
        zt_pin_foot = pin_y;
        zt_pin_on = 1;
    }
    moved(&pin_box);
    aim_place();
}

/* He stands on cells, in his seat's colour to the belt. */
void pm_golfer(uint8_t pose, uint16_t ball_x, uint8_t ball_y)
{
    uint8_t seat = st[O_SUBJECT];
    if (seat >= SEATS)
        seat = 2;
    zt_said.pose = pose;
    zt_said.seat = seat;
    zt_said.man_x = ball_x;
    zt_said.man_y = ball_y;
    was = man_box;
    man_box.rows = zt_man_on = 0;
    if (pose != 0xFF) {
        zt_man_art = zt_golfer + (uint16_t)pose * (ZX_GOLFER_ROWS * ZX_GOLFER_COLS * 8);
        zt_man_ink = zt_shirts[seat & 3];
        zt_man_stripe = seat & 4;
        man_box.row = zt_man_row = (uint8_t)(((int16_t)ball_y - ZX_GOLFER_BALL) >> 3);
        man_box.col = zt_man_col = (uint8_t)(((ball_x + 1) >> 3) - ZX_GOLFER_COLS);
        man_box.rows = ZX_GOLFER_ROWS;
        man_box.cols = ZX_GOLFER_COLS;
        zt_man_on = 1;
    }
    moved(&man_box);
}

/* A place `wide` pixels wide moved on to where one cell has it all. */
static uint8_t snug(uint8_t place, uint8_t wide)
{
    return (place & 7) + wide > 8 ? (place & 0xF8) + 8 : place;
}

void pm_ball(uint16_t ball_x, uint8_t ball_y, uint8_t size, uint8_t dark_y)
{
    static struct zx_box dark_was;
    uint8_t col = (uint8_t)ball_x, wide, high, left, top;
    zt_said.ball_x = ball_x;
    zt_said.ball_y = ball_y;
    zt_said.size = size;
    zt_said.shade = dark_y;
    was = ball_box;
    dark_was = dark_box;
    ball_box.rows = dark_box.rows = zt_ball_on = zt_dark_on = 0;
    if (size && ball_x < ZX_PIC_W) {
        wide = high = 2;
        if (size == 1)
            high = 1;
        if (size >= 3)
            wide = high = 3;
        left = snug(size >= 3 && col ? col - 1 : col, wide);
        top = ball_y + 1 > high ? snug(ball_y + 1 - high, high) : 0;
        if (ball_y < ZX_PIC_H && top < ZX_PIC_H && (left || !col || col == 1)) {
            ball_box.row = zt_ball_row = top >> 3;
            ball_box.col = zt_ball_col = left >> 3;
            ball_box.rows = ball_box.cols = 1;
            zt_ball_line = top & 7;
            zt_ball_high = high;
            zt_ball_mask = (wide == 2 ? 0xC0 : 0xE0) >> (left & 7);
            zt_ball_on = 1;
        }
        left = snug(col, ZX_SHADOW_WIDE);
        if (dark_y < ZX_PIC_H && (left || !col)) {
            dark_box.row = zt_dark_row = dark_y >> 3;
            dark_box.col = zt_dark_col = left >> 3;
            /* (the ball has the cell they are both in) */
            if (!zt_ball_on || zt_dark_row != zt_ball_row || zt_dark_col != zt_ball_col) {
                dark_box.rows = dark_box.cols = 1;
                zt_dark_line = dark_y & 7;
                zt_dark_mask = 0xE0 >> (left & 7);
                zt_dark_on = 1;
            }
        }
    }
    moved(&ball_box);
    zt_mark(&dark_was);
    zt_mark(&dark_box);
}

/* the gauge's cells from one row over the line to another are to be drawn */
static void bar_rows(int8_t low, int8_t high)
{
    static struct zx_box box;
    if (high > ZX_GAUGE_MAX)
        high = ZX_GAUGE_MAX;
    if (low < -ZX_GAUGE_LOW)
        low = -ZX_GAUGE_LOW;
    if (low > high)
        return;
    box.col = ZX_GAUGE_COL;
    box.cols = 1;
    box.row = (uint8_t)(ZX_GAUGE_ZERO - high) >> 3;
    box.rows = ((uint8_t)(ZX_GAUGE_ZERO - low) >> 3) - box.row + 1;
    zt_mark(&box);
}

void pm_bar(uint8_t level, uint8_t cursor)
{
    uint8_t mark = zt_said.mark, from = zt_said.level;
    zt_said.level = zt_bar_level = level;
    zt_said.mark = zt_bar_mark = cursor;
    if (!zt_bar_on) {
        zt_bar_on = 1;
        zt_mark(&bar_box);
        return;
    }
    if (from < level)
        bar_rows(from + 1, level);
    else if (from > level)
        bar_rows(level + 1, from);
    if (mark != cursor) {
        if (mark != 0x80)
            bar_rows((int8_t)mark, (int8_t)mark + 1);
        if (cursor != 0x80)
            bar_rows((int8_t)cursor, (int8_t)cursor + 1);
    }
}

void pm_bar_off(void)
{
    zt_said.level = 0xFF;
    zt_said.mark = 0x80;
    if (!zt_bar_on)
        return;
    zt_bar_on = 0;
    zt_mark(&bar_box);
}

void pm_wipe(void)
{
    pm_pin(0, 0, 0);
    pm_aim(0, 0xFF);
    pm_golfer(0xFF, 0, 0);
    pm_ball(0, 0, 0, 0xFF);
    pm_bar_off();
}

/* ---- the picture ---- */
void view_init(void)
{
    memset(hud, ' ', sizeof(hud));
    zv_dry = 1;
    pm_wipe();
    zv_blank();
}

void view_begin(uint8_t vers)
{
    pm_wipe();
    zv_begin(vers);
}

/* (a frame of the link's is some 130 bytes, up to forty milliseconds of
 * decoding: the next one is asked for and read meanwhile) */
void view_feed(const uint8_t *data, uint8_t len)
{
    uint8_t part;
    while (len) {
        part = len > FEED_PART ? FEED_PART : len;
        zv_feed(data, part);
        data += part;
        len -= part;
        nst_ahead();
    }
}

void view_blank(void)
{
    pm_wipe();
    zv_blank();
}

/* the picture and its words, where a screen of words was */
void view_show(void)
{
    uint8_t row;
    if (!words)
        return;
    zs_clear();
    words = zv_dry = 0;
    for (row = 0; row <= HUD_ROWS; ++row) {
        zs_put(hud_at(row), 0, hud[row], SCR_COLS);
        zs_attr(hud_at(row), 0, SCR_COLS, zt_hud[row]);
    }
    zv_paint();
    zt_mark(&pin_box);
    zt_mark(&aim_box);
    zt_mark(&man_box);
    zt_mark(&ball_box);
    zt_mark(&dark_box);
    if (zt_bar_on)
        zt_mark(&bar_box);
    zt_flush();
}
