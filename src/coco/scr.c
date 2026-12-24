/*
 * scr.c -- the CoCo's text (scr.h), on the one screen each machine has
 * (src/coco2/video.c, src/coco3/video.c): letters drawn in the graphics
 * screen a cell at a time (draw2.asm, draw3.asm), each row in an ink and a
 * ground. The CoCo 3 has 40 letters a row, eight pixels each, in the
 * palette's sixteen colours; the CoCo 1/2 has 32 of four pixels (three and
 * a gap) in PMODE 3's four. What each cell holds is kept, so only the cells
 * that change are drawn. A row cleared is not drawn at once either: a
 * screen that clears a row and writes it again every pass (the name) would
 * blink, so what the row showed is kept and scr_flush (the next pass, from
 * frame_wait) draws the cells that are no longer the same.
 *
 * The picture is on the same screen: scr_begin takes its place (view_lost)
 * and view_show draws it again. While a CoCo 3's screen is drawn its
 * palette is black; scr_show puts it up.
 */
#include <string.h>
#include "cocoplat.h"
#include "cocotab.h"
#include "cocodraw.h"
#include "game.h"
#include "scr.h"
#include "input.h"
#include "plat.h"

static uint8_t scr_ch[TX_ROWS][SCR_COLS];       /* what each cell holds */
static uint8_t rink[TX_ROWS], rground[TX_ROWS];
#define INV_N (SCR_COLS / 8)
static uint8_t inv[TX_ROWS][INV_N];             /* cells shown inverse */

/* TEXT, TITLE, HEAD, HILITE, DIM: ink and ground */
#ifdef COCO3
static const uint8_t pal_ink[] = { P3_WHITE, P3_WHITE, P3_WHITE, P3_BLACK, P3_GREY };
static const uint8_t pal_ground[] = { P3_NAVY, P3_RED, P3_ROUGH, P3_GOLD, P3_NAVY };
/* a seat's row: black on its colour (white on the first's red) */
static const uint8_t seat_ground[8] = {
    P3_RED, P3_SKY, P3_SAND, P3_SKIN, P3_FAIRWAY, P3_GREY, P3_GREEN, P3_WHITE,
};
#define SEAT_INK(n) ((n) ? P3_BLACK : P3_WHITE)
#define GROUND      P3_NAVY
/* a nibble's four pixels, all set, as the screen's two bytes */
static const cell_t mask[16] = {
    0x0000, 0x000F, 0x00F0, 0x00FF, 0x0F00, 0x0F0F, 0x0FF0, 0x0FFF,
    0xF000, 0xF00F, 0xF0F0, 0xF0FF, 0xFF00, 0xFF0F, 0xFFF0, 0xFFFF,
};
#define ALL(c) ((cell_t)(c) * 0x1111)
#else
/* (The mode's four colours are two light ones and two dark: letters three
 * pixels wide read in yellow on blue or on red, and in blue on yellow, and
 * poorly in anything on green. So a heading and a seat's row are a title's
 * yellow on red, and the highlighted row alone is yellow.) */
static const uint8_t pal_ink[] = { C2_YELLOW, C2_YELLOW, C2_YELLOW, C2_BLUE, C2_GREEN };
static const uint8_t pal_ground[] = { C2_BLUE, C2_RED, C2_RED, C2_YELLOW, C2_BLUE };
#define GROUND      C2_BLUE
static const cell_t mask[16] = {
    0x00, 0x03, 0x0C, 0x0F, 0x30, 0x33, 0x3C, 0x3F,
    0xC0, 0xC3, 0xCC, 0xCF, 0xF0, 0xF3, 0xFC, 0xFF,
};
#define ALL(c) ((cell_t)((c) * 0x55))
#endif

/* the table that turns a glyph row's nibble into the screen's bytes, for
 * ink on ground: made when the colours change */
static cell_t tab[16];
static uint8_t tab_ink = 0xFF, tab_ground = 0xFF;

static const cell_t *table(uint8_t ink, uint8_t ground)
{
    uint8_t n;
    cell_t g, x;
    if (ink != tab_ink || ground != tab_ground) {
        tab_ink = ink;
        tab_ground = ground;
        g = ALL(ground);
        x = ALL(ink) ^ g;
        for (n = 0; n < 16; ++n)
            tab[n] = g ^ (mask[n] & x);
    }
    return tab;
}

static const uint8_t bit8[8] = { 1, 2, 4, 8, 16, 32, 64, 128 };

static uint8_t inverse(uint8_t row, uint8_t col)
{
    return inv[row][col >> 3] & bit8[col & 7];
}

/* cells col.. (n) of a row drawn from what they hold: a run a call */
static void cells(uint8_t row, uint8_t col, uint8_t n)
{
    uint8_t *ip = inv[row], k, v;
    if (!(ip[0] | ip[1] | ip[2] | ip[3]
#ifdef COCO3
          | ip[4]
#endif
        )) {
        tx_run(row, col, scr_ch[row] + col, n, table(rink[row], rground[row]));
        return;
    }
    while (n) {                         /* (a cursor in the row: runs of cells alike) */
        v = inverse(row, col);
        for (k = 1; k < n && !inverse(row, col + k) == !v; ++k)
            ;
        tx_run(row, col, scr_ch[row] + col, k,
               v ? table(rground[row], rink[row]) : table(rink[row], rground[row]));
        col += k;
        n -= k;
    }
}

/* a row cleared and not drawn since (0xFF: none), and what it showed */
static uint8_t pend = 0xFF;
static uint8_t was_ch[SCR_COLS], was_inv[INV_N];

/* the cleared row as it is now: the cells that changed */
void scr_flush(void)
{
    uint8_t row = pend, c = 0, from, i, x, *cp;
    if (row == 0xFF)
        return;
    pend = 0xFF;
    cp = scr_ch[row];
    for (;;) {
        c += tx_same(cp + c, (const char *)was_ch + c, SCR_COLS - c);
        if (c >= SCR_COLS)
            break;
        from = c;
        while (c < SCR_COLS && cp[c] != was_ch[c])
            ++c;
        cells(row, from, c - from);
    }
    for (i = 0; i < INV_N; ++i) {       /* ...and the cursor's */
        x = inv[row][i] ^ was_inv[i];
        for (c = i << 3; x; x >>= 1, ++c)
            if (x & 1)
                cells(row, c, 1);
    }
}

/* n characters of s at (row, col): only the cells that change are drawn */
void tx_put(uint8_t row, uint8_t col, const char *s, uint8_t n)
{
    uint8_t *cp = scr_ch[row], k, from;
    if (row == pend)
        scr_flush();
    if (col >= SCR_COLS)
        return;
    if (n > SCR_COLS - col)
        n = SCR_COLS - col;
    while (n) {
        k = tx_same(cp + col, s, n);
        col += k;
        s += k;
        n -= k;
        from = col;
        for (; n && cp[col] != (uint8_t)*s; --n)
            cp[col++] = (uint8_t)*s++;
        if (col != from)
            cells(row, from, col - from);
    }
}

static void blank_row(uint8_t row)
{
    memset(scr_ch[row], ' ', SCR_COLS);
    memset(inv[row], 0, INV_N);
    sc_fill(row << 3, 8, PX_ALL(rground[row]));
}

void tx_hue(uint8_t row, uint8_t ink, uint8_t ground)
{
    if (row == pend)
        pend = 0xFF;
    rink[row] = ink;
    rground[row] = ground;
    blank_row(row);
}

static void set_pal(uint8_t row, uint8_t p)
{
    if (p >= PAL_SEAT) {
        p -= PAL_SEAT;
#ifdef COCO3
        p &= 7;
        rink[row] = SEAT_INK(p);
        rground[row] = seat_ground[p];
#else
        rink[row] = pal_ink[PAL_TITLE];
        rground[row] = pal_ground[PAL_TITLE];
#endif
    } else {
        rink[row] = pal_ink[p];
        rground[row] = pal_ground[p];
    }
}

void scr_init(void)
{
    scr_begin();
}

void scr_begin(void)
{
    uint8_t r;
    ART_BACK();                 /* (an appkey's bus call may have come before: the letters are in the art) */
    pend = 0xFF;
    view_lost();
    video_light(0);
    sc_fill(0, TX_ROWS * 8, PX_ALL(GROUND));
    for (r = 0; r < TX_ROWS; ++r) {
        set_pal(r, PAL_TEXT);
        memset(scr_ch[r], ' ', SCR_COLS);
        memset(inv[r], 0, INV_N);
    }
}

void scr_row(uint8_t row, uint8_t p)
{
    uint8_t ink = rink[row], ground = rground[row];
    if (row == pend)
        scr_flush();
    set_pal(row, p);
    if (ink != rink[row] || ground != rground[row])
        cells(row, 0, SCR_COLS);        /* (the cells cover the row) */
}

void scr_text(uint8_t row, uint8_t col, const char *s)
{
    uint8_t n = (uint8_t)strlen(s);
    if (row != pend) {
        tx_put(row, col, s, n);
        return;
    }
    if (col >= SCR_COLS)                /* a cleared row: drawn by scr_flush */
        return;
    if (n > SCR_COLS - col)
        n = SCR_COLS - col;
    memcpy(scr_ch[row] + col, s, n);
}

void scr_inverse(uint8_t row, uint8_t col, uint8_t n)
{
    uint8_t c = col, k = n;
    for (; k && c < SCR_COLS; --k, ++c)
        inv[row][c >> 3] ^= bit8[c & 7];
    if (c != col && row != pend)
        cells(row, col, c - col);
}

void scr_clear_row(uint8_t row)
{
    scr_flush();
    memcpy(was_ch, scr_ch[row], SCR_COLS);
    memcpy(was_inv, inv[row], INV_N);
    memset(scr_ch[row], ' ', SCR_COLS);
    memset(inv[row], 0, INV_N);
    pend = row;
}

/* rows row..row+n-1 move a row: each shows what its neighbour held */
void scr_scroll(uint8_t row, uint8_t n, uint8_t up)
{
    uint8_t i, last, from;
    scr_flush();
    if (n < 2)
        return;
    last = row + n - 1;
    for (i = up ? row : last; i != (up ? last : row); i = from) {
        from = up ? i + 1 : i - 1;
        memcpy(inv[i], inv[from], INV_N);
        rink[i] = rink[from];
        rground[i] = rground[from];
        memset(scr_ch[i], 0, SCR_COLS); /* (as good as unknown: all of it drawn) */
        tx_put(i, 0, (const char *)scr_ch[from], SCR_COLS);
    }
}

void scr_show(void)
{
    scr_flush();
    frame_wait();
    video_border(GROUND);
    video_light(1);
}

/* A CoCo 3's monitor, asked once a power-on: R or C (the palette for it);
 * ENTER or the button goes on, and so does waiting 8 s (RGB). CLEAR
 * switches it later too (input.c). */
void video_question(void)
{
    uint16_t i;
    scr_begin();
    scr_row(8, PAL_HEAD);
    centre(8, "MONITOR?");
    centre(11, "R: RGB    C: COMPOSITE");
    centre(13, "CLEAR SWITCHES IT LATER");
    centre(15, "ENTER: GO ON");
    scr_show();
    for (i = 0; i < 480; ++i) {
        tick();
        if ((ev_key == 'R' || ev_key == 'C') && (ev_key == 'C') != coco_swap)
            video_swap();
        if (ev_key == 'R' || ev_key == 'C' || ev_key == KEY_RETURN || ev_btn)
            break;
    }
}
