/*
 * scr.c -- the text screens on the Challenger 1P: 24 rows of 24 columns,
 * written where they show (no copy of the screen).
 *
 * The 24x24 screen is the TV's window of the 600's 32x32; the 48x12 one
 * (64x16) shows the same 24x24 folded: text rows 0-11 on its left half,
 * 12-23 on its right, so a screen of rows (the rooms, the waiting room) has
 * one layout. What reads better across (the title, a message, the
 * scorecard) asks for whole lines of the screen: scr_line, SCR_WIDE letters.
 *
 * A row's palette is the 630's colour of its cells: text white on black,
 * headings and seats in a colour (the 630 draws a coloured cell's
 * background as a dim version of it), the chosen row inverted (colour 0
 * with its invert bit: black on white). With no 630 (or its colour off) a
 * chosen row of a list is marked with '>' in its first column, which every
 * list leaves blank.
 */
#include <stdint.h>
#include <string.h>
#include "scr.h"
#include "osi.h"

#define MARK '>'

uint8_t scr_up = 1;
static uint8_t row_pal[SCR_ROWS];

static const uint8_t pal_colour[] = {
    HUE_PLAIN,                    /* PAL_TEXT */
    HUE_YELLOW,                   /* PAL_TITLE */
    HUE_CYAN,                     /* PAL_HEAD */
    HUE_PLAIN | HUE_INVERT,         /* PAL_HILITE */
    HUE_PLAIN,                    /* PAL_DIM */
    /* PAL_SEAT + s: the eight seats, six hues between them */
    HUE_CYAN, HUE_YELLOW, HUE_GREEN, HUE_MAGENTA, HUE_RED, HUE_BLUE, HUE_WHITE, HUE_PLAIN
};

/* the screen cell of text row, col */
static uint8_t *cell_at(uint8_t row, uint8_t col)
{
#if OSI_LAYOUT == 48
    if (row >= 12) {
        row -= 12;
        col += 24;
    }
#endif
    return OSI_VRAM + VFIRST + (uint16_t)row * VSTRIDE + col;
}

void osi_clear(void)
{
    memset(OSI_VRAM, ' ', 0x400);
    if (osi_board)
        memset(OSI_CRAM, HUE_PLAIN, 0x400);
}

void scr_init(void)
{
    osi_clear();
}

/* a chosen row's sign where there is no colour to say it */
static void mark(uint8_t pal, uint8_t *cell)
{
    if (osi_color)
        return;
    if (pal == PAL_HILITE) {
        if (cell[0] == ' ' && cell[1] != ' ')
            cell[0] = MARK;
    } else if (cell[0] == MARK) {
        cell[0] = ' ';
    }
}

void scr_begin(void)
{
    scr_up = 1;
    osi_clear();
    memset(row_pal, PAL_TEXT, sizeof(row_pal));
}

void scr_row(uint8_t row, uint8_t pal)
{
    uint8_t *cell = cell_at(row, 0);
    row_pal[row] = pal;
    if (osi_color)
        memset(cell + HUES, pal_colour[pal], SCR_COLS);
    mark(pal, cell);
}

void scr_text(uint8_t row, uint8_t col, const char *text)
{
    uint8_t *cell = cell_at(row, col);
    uint8_t chr;
    while ((chr = (uint8_t)*text++) != 0 && col < SCR_COLS) {
        *cell++ = chr;
        ++col;
    }
    mark(row_pal[row], cell_at(row, 0));
    kb_tick();
}

/* a whole line of the screen (SCR_WIDE letters), in a palette */
void scr_line(uint8_t row, uint8_t pal, const char *text)
{
    uint8_t *cell = OSI_VRAM + VFIRST + (uint16_t)row * VSTRIDE;
    static uint8_t col;
    for (col = 0; col < SCR_WIDE; ++col)
        cell[col] = *text ? (uint8_t)*text++ : ' ';
    if (osi_color)
        memset(cell + HUES, pal_colour[pal], SCR_WIDE);
    mark(pal, cell);
    kb_tick();
}

void scr_clear_row(uint8_t row)
{
    memset(cell_at(row, 0), ' ', SCR_COLS);
}

void scr_show(void)
{
}
