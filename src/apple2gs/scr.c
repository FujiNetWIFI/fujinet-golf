/*
 * scr.c -- text screens (scr.h) on the Apple IIgs: 24 rows of 40 letters
 * drawn in Super Hi-Res, four lines over them and four under. Each line's
 * palette is one of fifteen, whose paper and bars are a step further down
 * from blue to green (server/internal/apple2gs/words.go).
 *
 * The letters are kept here (cells), and what the screen has of them
 * (glass): a screen is made unseen (scr_begin to scr_show), and only what
 * is different is drawn, once a pass (scr_flush, from frame_wait): a row
 * cleared and written again never shows empty. Coming from the picture the screen goes black
 * while it is made.
 */
#include <string.h>
#include "scr.h"
#include "plat.h"
#include "a2.h"
#include "gs.h"

#define PAL_NONE 0xFF

#pragma bss-name (push, "BSSG")
uint8_t cells[SCR_ROWS][SCR_COLS];      /* (not static: a rig looks) */
static uint8_t glass[SCR_ROWS][SCR_COLS];
#pragma bss-name (pop)
uint8_t cell_pal[SCR_ROWS];
static uint8_t glass_pal[SCR_ROWS];
static uint8_t shown;                   /* what is written goes to the screen */
static uint8_t todo[SCR_ROWS];          /* rows written since */
static uint8_t some;                    /* ...there are some */

void scr_init(void)
{
    scr_begin();
    scr_show();
}

static void mark(uint8_t row)
{
    todo[row] = some = 1;
}

/* a row's cells that are not on the screen yet */
static void flush(uint8_t row)
{
    uint8_t *c = cells[row], *g = glass[row];
    uint8_t from = 0, upto = SCR_COLS, pal = cell_pal[row];
    uint8_t ink = WS_INK, paper = WS_PAPER;
    if (pal == glass_pal[row]) {
        while (from < SCR_COLS && c[from] == g[from])
            ++from;
        if (from == SCR_COLS)
            return;
        while (c[upto - 1] == g[upto - 1])
            --upto;
    }
    glass_pal[row] = pal;
    memcpy(g + from, c + from, upto - from);
    switch (pal) {
    case PAL_TEXT:
        break;
    case PAL_TITLE:
        ink = WS_GOLD;
        paper = WS_BAND;
        break;
    case PAL_HEAD:
        ink = WS_GOLD;
        break;
    case PAL_HILITE:
        paper = WS_BAR;
        break;
    case PAL_DIM:
        ink = WS_GREY;
        break;
    default:
        ink = WS_SEAT + ((pal - PAL_SEAT) & 7);
    }
    gp_t = (uint16_t)(c + from);
    gp_n = upto - from;
    gp_x = from;
    gp_y = TEXT_TOP + (row << 3);
    gp_v = ink;
    gp_k = paper;
    gp_i = WS_INK;                      /* (scr_inverse's: a name's cursor) */
    gp_j = paper == WS_BAR ? WS_BAND : WS_BAR;
    gs_call(GS_CELLS);
    frame_tick();
}

void scr_begin(void)
{
    shown = 0;
    memset(cells, ' ', sizeof(cells));
    memset(cell_pal, PAL_TEXT, sizeof(cell_pal));
}

void scr_row(uint8_t row, uint8_t p)
{
    cell_pal[row] = p;
    mark(row);
}

void scr_text(uint8_t row, uint8_t col, const char *s)
{
    uint8_t *c = cells[row];
    for (; *s && col < SCR_COLS; ++s, ++col)
        c[col] = gs_letter((uint8_t)*s);
    mark(row);
}

void scr_inverse(uint8_t row, uint8_t col, uint8_t n)
{
    uint8_t *c = cells[row];
    for (; n && col < SCR_COLS; --n, ++col)
        c[col] ^= 0x80;
    mark(row);
}

void scr_scroll(uint8_t row, uint8_t n, uint8_t up)
{
    uint8_t i;
    if (n < 2)
        return;
    if (up) {
        for (i = row; i < row + n - 1; ++i) {
            memcpy(cells[i], cells[i + 1], SCR_COLS);
            cell_pal[i] = cell_pal[i + 1];
        }
    } else {
        for (i = row + n - 1; i > row; --i) {
            memcpy(cells[i], cells[i - 1], SCR_COLS);
            cell_pal[i] = cell_pal[i - 1];
        }
    }
    for (i = row; i < row + n; ++i)
        mark(i);
}

void scr_clear_row(uint8_t row)
{
    memset(cells[row], ' ', SCR_COLS);
    mark(row);
}

/* what was written since the last pass, if a text screen is up */
void scr_flush(void)
{
    uint8_t row;
    if (!some || !shown || gs_shows != 1)
        return;
    some = 0;
    for (row = 0; row < SCR_ROWS; ++row)
        if (todo[row]) {
            todo[row] = 0;
            flush(row);
        }
}

void scr_show(void)
{
    uint8_t row, from = gs_shows != 1;
    if (from) {                         /* the picture is there (or nothing yet) */
        view_off();
        gs_call(GS_DARKEN);
        gs_call(GS_WIPE);
        frame_tick();
        memset(glass, ' ', sizeof(glass));
        memset(glass_pal, PAL_TEXT, sizeof(glass_pal));
    }
    for (row = 0; row < SCR_ROWS; ++row)
        flush(row);
    if (from) {
        gs_call(GS_TEXT_ON);
        gs_shows = 1;
        gs_on();
    }
    shown = 1;
}
