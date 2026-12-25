/*
 * scr.c -- text screens (scr.h) on the 7800: 24 rows of 40 in MARIA's
 * 320A, the Namco font (gen/atari7800/a78tab.s: a glyph's code is its
 * character's less 32, + 64 inverse), each row its own paper and ink
 * (maria.s's DLI). A row's 40 bytes are its characters as MARIA reads them.
 */
#include <string.h>
#include "a78.h"
#include "scr.h"
#include "input.h"

extern const uint8_t a7_seats[];        /* the seats' papers, dark: a78tab.s */

/* paper, ink */
static const uint8_t pal[][2] = {
    { 0xD1, 0x0F },                     /* TEXT: white on green */
    { 0x82, 0x1D },                     /* TITLE: yellow on blue */
    { 0xD3, 0x1D },                     /* HEAD: yellow on a lighter green */
    { 0x1C, 0x00 },                     /* HILITE: black on yellow */
    { 0xD1, 0x09 },                     /* DIM */
};

const uint16_t row_at[SCR_ROWS] = {
    0x000, 0x028, 0x050, 0x078, 0x0A0, 0x0C8, 0x100, 0x128, 0x150, 0x178, 0x1A0, 0x1C8,
    0x200, 0x228, 0x250, 0x278, 0x2A0, 0x2C8, 0x300, 0x328, 0x350, 0x378, 0x3A0, 0x3C8,
};

uint8_t __fastcall__ hue(uint8_t c)
{
    return m_ntsc || c < 0x10 ? c : c >= 0xF0 ? c - 0xD0 : c + 0x10;
}

/* The rows' colors are staged, and shown at the next frame_wait (or
 * scr_show) all at once: a bar leaves one row and reaches the next in the
 * same frame, though the rows' words come between. */
#pragma bss-name (push, "CONSBSS")
static uint8_t s_bg[SCR_ROWS], s_ink[SCR_ROWS], s_new;
#pragma bss-name (pop)

void scr_commit(void)
{
    if (!s_new)
        return;
    s_new = 0;
    memcpy(r_bg, s_bg, SCR_ROWS);
    memcpy(r_ink, s_ink, SCR_ROWS);
}

void scr_init(void)
{
    m_init();
}

void scr_begin(void)
{
    uint8_t row;
    m_show(M_NONE);
    memset(TXT_ROW(0), 0, 0x400);
    for (row = 0; row < SCR_ROWS; ++row)
        scr_row(row, PAL_TEXT);
}

void scr_row(uint8_t row, uint8_t p)
{
    if (row >= SCR_ROWS)
        return;
    input_poll();
    s_new = 1;
    if (p >= PAL_SEAT) {
        s_bg[row] = hue((a7_seats[(p - PAL_SEAT) & 7] & 0xF0) | 3);    /* (dark, for white words) */
        s_ink[row] = 0x0F;
        return;
    }
    s_bg[row] = hue(pal[p][0]);
    s_ink[row] = hue(pal[p][1]);
}

void scr_text(uint8_t row, uint8_t col, const char *s)
{
    if (row >= SCR_ROWS)
        return;
    input_poll();
    ce_to = TXT_ROW(row) + col;
    ce_from = (const uint8_t *)s;
    ce_room = SCR_COLS - col;
    cells();
}

void scr_inverse(uint8_t row, uint8_t col, uint8_t n)
{
    uint8_t *to = TXT_ROW(row);
    while (n-- && col < SCR_COLS)
        to[col++] ^= 0x40;
}

void scr_clear_row(uint8_t row)
{
    memset(TXT_ROW(row), 0, SCR_COLS);
}

/* (no screen of the game's scrolls) */
void scr_scroll(uint8_t row, uint8_t n, uint8_t up)
{
    (void)row;
    (void)n;
    (void)up;
}

void scr_show(void)
{
    scr_commit();
    m_show(M_TEXT);
}
