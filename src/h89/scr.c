/*
 * scr.c -- the text screens (scr.h) on the H19: the game's 24 rows of 40,
 * in the middle of the terminal's 80 columns. No colours: a title and the
 * chosen row are reverse video, the rest plain. Every cell written is a
 * cell wanted (h19.c): only what differs from what the terminal shows is
 * sent, once a pass.
 */
#include <string.h>
#include "scr.h"
#include "game.h"
#include "view.h"
#include "h19.h"
#include "h89.h"

#define LEFT ((H19_COLS - SCR_COLS) / 2)

static uint8_t rowrev[SCR_ROWS];        /* the row's cells are reverse video */
uint8_t scr_up;                         /* a text screen is on (view.c: the picture is not) */

void scr_init(void)
{
}

void scr_begin(void)
{
    memset(rowrev, 0, sizeof(rowrev));
    view_off();
    h19_wipe();
    h19_clear();
    scr_up = 1;
}

/* the row's palette: a title and the chosen row are reverse video */
void scr_row(uint8_t row, uint8_t pal)
{
    uint8_t idx, rev, *spot;
    if (row >= SCR_ROWS)
        return;
    rev = pal == PAL_TITLE || pal == PAL_HILITE ? H19_REV : 0;
    if (rev == rowrev[row])
        return;
    rowrev[row] = rev;
    spot = h19_row[row] + LEFT;
    for (idx = 0; idx < SCR_COLS; ++idx)
        spot[idx] = (spot[idx] & 0x7F) | rev;
    h19_touch(row);
}

void scr_text(uint8_t row, uint8_t col, const char *text)
{
    if (row < SCR_ROWS && col < SCR_COLS)
        h19_text(row, LEFT + col, text, rowrev[row]);
}

void scr_inverse(uint8_t row, uint8_t col, uint8_t count)
{
    uint8_t *spot;
    if (row >= SCR_ROWS)
        return;
    spot = h19_row[row] + LEFT + col;
    for (; count && col < SCR_COLS; ++col, --count)
        *spot++ |= H19_REV;
    h19_touch(row);
}

void scr_clear_row(uint8_t row)
{
    if (row >= SCR_ROWS)
        return;
    memset(h19_row[row] + LEFT, ' ' | rowrev[row], SCR_COLS);
    h19_touch(row);
}

/* rows row..row+n-1 move a row: up (the second takes the first's place) or
 * down, by the terminal's own hand; the row left over is the caller's to
 * draw */
void scr_scroll(uint8_t row, uint8_t count, uint8_t upward)
{
    uint8_t line;
    if (count < 2 || row + count > SCR_ROWS)
        return;
    if (upward) {
        for (line = row; line + 1 < row + count; ++line) {
            memcpy(h19_row[line], h19_row[line + 1], H19_COLS);
            rowrev[line] = rowrev[line + 1];
        }
    } else {
        for (line = row + count - 1; line > row; --line) {
            memcpy(h19_row[line], h19_row[line - 1], H19_COLS);
            rowrev[line] = rowrev[line - 1];
        }
    }
    h19_scroll(row, count, upward);
}

void scr_show(void)
{
}
