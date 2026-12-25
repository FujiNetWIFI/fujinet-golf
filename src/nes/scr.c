/*
 * scr.c -- the NES's text screens (scr.h), and the display's set-up: 32
 * columns by 24 rows, the second name table's rows 3-26 (the picture's
 * table is left as it was under them). The font (the ART bank's 64
 * letters, the arrows among them) is in CHR-RAM twice, each time in four
 * forms: ink 1, 2 or 3 on black, and a fourth: under the picture white on a
 * bar of ink 3, on the text screens black on a bar of white.
 *
 * Two rows share their colours (the attribute table's 16 lines). So the
 * plain rows and the bars are in ink 1, white in all four palettes, and
 * take what palette their pair has; a title, a heading and a seat's row
 * set it. The seats are in pairs, two to a palette, as the waiting room and
 * the card have them.
 *
 * While the display is off (scr_begin to scr_show) the PPU is written
 * directly; while it shows, through the queue (crt0.s).
 */
#include <string.h>
#include "nes.h"
#include "scr.h"
#include "plat.h"

#define COLS 32
#define ROW_AT(r) (NT_TEXT + (uint16_t)((r) + TEXT_ROW) * 32)

#define PPUADDR (*(volatile uint8_t *)0x2006)
#define PPUDATA (*(volatile uint8_t *)0x2007)
#define PPUSTAT (*(volatile uint8_t *)0x2002)

extern const uint8_t nes_sprpal[16], nes_hudpal[16];

static const uint8_t text_colours[16] = {
    0x0F, 0x30, 0x16, 0x21,             /* seats 1, 2 */
    0x0F, 0x30, 0x28, 0x24,             /* 3, 4; a title */
    0x0F, 0x30, 0x2C, 0x27,             /* 5, 6; a heading */
    0x0F, 0x30, 0x10, 0x25,             /* 7, 8 */
};

#define KEEP 0xFF
/* PAL_TEXT, TITLE, HEAD, HILITE, DIM: the palette (KEEP: the pair's), the form */
static const uint8_t pal_no[] = { KEEP, 1, 2, KEEP, KEEP };
static const uint8_t pal_form[] = { 0, 1, 1, 3, 0 };

static uint8_t row_form[SCR_ROWS];
static uint8_t direct;                  /* the display is off: write the PPU */

/* ---- the PPU: directly or queued ---- */
static void at(uint16_t addr)
{
    (void)PPUSTAT;
    PPUADDR = (uint8_t)(addr >> 8);
    PPUADDR = (uint8_t)addr;
}

/* a command's first four bytes, once there is room for all n of it */
static uint8_t q_head(uint8_t op, uint8_t bank, uint16_t addr, uint8_t n)
{
    uint8_t h;
    while (Q_ROOM() < n)
        ;
    h = qhead;
    ppuq[h++] = op;
    ppuq[h++] = bank;
    ppuq[h++] = (uint8_t)(addr >> 8);
    ppuq[h++] = (uint8_t)addr;
    return h;
}

void nes_put(uint16_t addr, const uint8_t *cells, uint8_t n)
{
    uint8_t h;
    if (direct) {
        at(addr);
        while (n--)
            PPUDATA = *cells++;
        return;
    }
    h = q_head(n, Q_NOBANK, addr, n + 4);
    while (n--)
        ppuq[h++] = *cells++;
    qhead = h;
}

void nes_fill(uint16_t addr, uint8_t cell, uint8_t n)
{
    uint8_t h;
    if (direct) {
        at(addr);
        while (n--)
            PPUDATA = cell;
        return;
    }
    h = q_head(0x80 | n, Q_NOBANK, addr, 5);
    ppuq[h++] = cell;
    qhead = h;
}

/* n cells at addr (16 at most): their letters in another form */
#define Q_MAP  1                        /* (op $80's: crt0.s) */
static void remap(uint16_t addr, uint8_t n, uint8_t form)
{
    uint8_t h, i;
    h = q_head(0x80, Q_MAP, addr, 9);
    ppuq[h++] = n;
    for (i = 0; i < 4; ++i)
        ppuq[h++] = form << 6;
    qhead = h;
    if (direct)
        ppu_drain(255);
}

/* a character's cell: the arrows (1C to 1F) are where [ to ^ would be */
uint8_t nes_cell(char c, uint8_t form)
{
    uint8_t ch = (uint8_t)c;
    if (ch >= 'a' && ch <= 'z')
        ch -= 32;
    if (ch >= 0x1C && ch < 0x20)
        ch += '[' - 0x1C;
    else if (ch < ' ' || ch > '_' || (ch > 'Z' && ch < '_'))
        ch = '?';
    return (uint8_t)(ch - ' ') | (uint8_t)(form << 6);
}

/* ---- start-up ---- */
static void load_font(uint8_t bank, uint8_t bar)
{
    uint8_t form, g, i, b;
    const uint8_t *p;
    mmc3_chr((uint16_t)bank << 8);
    mmc3_chr(1 | (uint16_t)(bank + 2) << 8);
    at(0x0000);
    for (form = 0; form < 4; ++form) {
        for (g = 0; g < 64; ++g) {
            p = nes_font + g * 8;
            for (i = 0; i < 8; ++i) {   /* plane 0 */
                b = p[i];
                PPUDATA = form == 1 ? 0 : form == 3 ? (bar ? 0xFF : (uint8_t)~b) : b;
            }
            for (i = 0; i < 8; ++i) {   /* plane 1 */
                b = p[i];
                PPUDATA = form == 0 ? 0 : form == 3 ? (bar ? (uint8_t)~b : 0) : b;
            }
        }
    }
}

void scr_init(void)
{
    uint8_t save = r6_bank, r, c;
    uint16_t i;
    ppu_direct = 1;
    ppu_off = 0;
    while (!ppu_off)
        ;
    prg_r6(ART_BANK);
    load_font(CHR_HUD, 1);
    load_font(CHR_TEXT, 0);
    at(0x1000);
    for (i = 0; i < sizeof(nes_spr); ++i)
        PPUDATA = nes_spr[i];
    prg_r6(save);
    /* the picture's name table: a tile of its own for each cell, four rows
     * to a bank; the font's blank (its third form's, in the half that is
     * the font's there) over and under them */
    at(NT_PIC);
    for (r = 0; r < 30; ++r)
        for (c = 0; c < 32; ++c)
            PPUDATA = r >= PIC_ROW && r < PIC_ROW + 18 ? (uint8_t)(((r - PIC_ROW) & 7) * 32 + c) : 128;
    for (c = 0; c < 64; ++c)            /* (the words' two palettes: rows 20-23, 24-27) */
        PPUDATA = c >= 48 ? 0x55 : 0;
    memset(pal_pic, 0x0F, 16);
    memcpy(pal_hud, nes_hudpal, 16);
    memcpy(pal_text, text_colours, 16);
    memcpy(pal_spr, nes_sprpal, 16);
    pal_spr_dirty = 1;
    disp_mode = DM_OFF;
    ppu_direct = 0;
}

/* ---- the text screens ---- */
void scr_begin(void)
{
    uint16_t i;
    direct = 1;
    ppu_direct = 1;
    ppu_off = 0;
    while (!ppu_off)
        ;
    while (qhead != qtail)              /* (what waits for the picture's words) */
        ppu_drain(255);
    memset(row_form, 0, sizeof(row_form));
    at(NT_TEXT);
    for (i = 0; i < 1024; ++i)
        PPUDATA = 0;
    disp_mode = DM_OFF;
}

void scr_show(void)
{
    direct = 0;
    disp_mode = DM_TEXT;
    ppu_direct = 0;
}

void scr_row(uint8_t row, uint8_t pal)
{
    uint8_t set, form, line, pair;
    if (row >= SCR_ROWS)
        return;
    if (pal >= PAL_SEAT) {
        pal -= PAL_SEAT;
        set = (pal >> 1) & 3;
        form = 1 + (pal & 1);
    } else {
        set = pal_no[pal];
        form = pal_form[pal];
    }
    row_form[row] = form;
    if (set == KEEP)
        return;
    /* the pair's half of its row of the attribute table, the other half as
     * its pair left it */
    line = row + TEXT_ROW;
    pair = line >> 2;
    set |= set << 2;
    {
        static uint8_t attr[8];
        if (line & 2)
            attr[pair] = (attr[pair] & 0x0F) | set << 4;
        else
            attr[pair] = (attr[pair] & 0xF0) | set;
        nes_fill(NT_TEXT + 0x3C0 + pair * 8, attr[pair], 8);
    }
}

void scr_text(uint8_t row, uint8_t col, const char *s)
{
    uint8_t cells[COLS], n = 0;
    if (row >= SCR_ROWS)
        return;
    while (*s && col + n < COLS)
        cells[n++] = nes_cell(*s++, row_form[row]);
    if (n)
        nes_put(ROW_AT(row) + col, cells, n);
}

void scr_inverse(uint8_t row, uint8_t col, uint8_t n)
{
    if (row >= SCR_ROWS || col >= COLS)
        return;
    if (n > 16)
        n = 16;
    if (col + n > COLS)
        n = COLS - col;
    if (n)
        remap(ROW_AT(row) + col, n, row_form[row] == 3 ? 0 : 3);
}

void scr_clear_row(uint8_t row)
{
    if (row < SCR_ROWS)
        nes_fill(ROW_AT(row), row_form[row] << 6, COLS);
}

/* (no screen of the game's scrolls) */
void scr_scroll(uint8_t row, uint8_t n, uint8_t up)
{
    (void)row;
    (void)n;
    (void)up;
}
