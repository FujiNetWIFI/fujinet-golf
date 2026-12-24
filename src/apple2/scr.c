/*
 * scr.c -- text screens (scr.h) on the Apple II: text page 1, 40x24, the
 * machine's own characters (upper case: a II+ has no other). No colours: a
 * row's palette is normal (white on black) or inverse (TITLE, HEAD and
 * HILITE: black on white, so a title is a white bar); scr_inverse swaps
 * cells between the two. (FujiBarrage's.)
 */
#ifdef __APPLE2__

#include <string.h>
#include "scr.h"
#include "plat.h"
#include "a2.h"

/* the rows' addresses: $0400 + (r & 7) * $80 + (r >> 3) * $28 */
static const uint16_t rowad[SCR_ROWS] = {
    0x400, 0x480, 0x500, 0x580, 0x600, 0x680, 0x700, 0x780,
    0x428, 0x4A8, 0x528, 0x5A8, 0x628, 0x6A8, 0x728, 0x7A8,
    0x450, 0x4D0, 0x550, 0x5D0, 0x650, 0x6D0, 0x750, 0x7D0,
};
static uint8_t inv[SCR_ROWS];   /* 1: the row is inverse */

#define ROW(r) ((uint8_t *)rowad[r])

/* (view.c: hi-res's words under the picture are rows 20-23) */
uint8_t *text_row(uint8_t r)
{
    return ROW(r);
}

/* a cell the other way: normal <-> inverse */
static uint8_t flip(uint8_t c)
{
    if (c & 0x80)
        return c & 0x3F;
    return c < 0x20 ? c | 0xC0 : c | 0x80;
}

void scr_init(void)
{
    scr_begin();
    scr_show();
}

void scr_begin(void)
{
    uint8_t r;
    a2_view_on = 0;             /* (the picture's words stay out of this) */
    for (r = 0; r < SCR_ROWS; ++r) {
        inv[r] = 0;
        memset(ROW(r), 0xA0, SCR_COLS);
    }
}

void scr_row(uint8_t row, uint8_t p)
{
    uint8_t want = p == PAL_TITLE || p == PAL_HEAD || p == PAL_HILITE, i;
    uint8_t *d;
    if (want == inv[row])
        return;
    inv[row] = want;
    d = ROW(row);
    for (i = 0; i < SCR_COLS; ++i)
        d[i] = flip(d[i]);
}

/* s at (row, col), as the row is (normal or inverse): txt.s */
static void put(uint8_t row, uint8_t col, const char *s, uint8_t v)
{
    if (col >= SCR_COLS)
        return;
    txt_dst = ROW(row) + col;
    txt_max = SCR_COLS - col;
    txt_inv = v;
    txt_put(s);
}

void scr_text(uint8_t row, uint8_t col, const char *s)
{
    put(row, col, s, inv[row]);
}

void scr_inverse(uint8_t row, uint8_t col, uint8_t n)
{
    uint8_t *d = ROW(row);
    while (n-- && col < SCR_COLS) {
        d[col] = flip(d[col]);
        ++col;
    }
}

void scr_scroll(uint8_t row, uint8_t n, uint8_t up)
{
    uint8_t i;
    if (n < 2)
        return;
    if (up) {
        for (i = row; i < row + n - 1; ++i) {
            memcpy(ROW(i), ROW(i + 1), SCR_COLS);
            inv[i] = inv[i + 1];
        }
    } else {
        for (i = row + n - 1; i > row; --i) {
            memcpy(ROW(i), ROW(i - 1), SCR_COLS);
            inv[i] = inv[i - 1];
        }
    }
}

void scr_clear_row(uint8_t row)
{
    memset(ROW(row), inv[row] ? 0x20 : 0xA0, SCR_COLS);
}

void scr_show(void)
{
    frame_wait();
    a2_view_on = 0;
    text_on();
}

#endif
