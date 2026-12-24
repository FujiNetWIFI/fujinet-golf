/*
 * scr.c -- the PC's text screens (scr.h): 40 columns by 24 rows of 8x8
 * cells in the Namco font, on the same 320x200 screen as the picture, all
 * three programs' (from FujiBarrage's src/msdos/scr.c). Each program draws
 * the cells in its own colours (text.h: src/msdos/<screen>/text.c).
 *
 * The screen is a bitmap, slow to write, and the game's screens write a
 * row more than once a pass (the name's row is cleared, written and its
 * cursor turned over every frame). So what the game writes is only kept
 * here (scr_ch, the cells turned over, each row's look), and once a pass
 * (scr_flush, from frame_wait) the rows that were touched are held to
 * what the screen shows: only the cells that differ are drawn, and a row
 * cleared and written again as it was costs nothing and never blinks.
 *
 * A text screen (scr_begin) takes the picture off the screen at once, and
 * view_show (view.c) puts it back. The picture's words are text rows 0 and
 * 22-24 (scr_hud).
 */
#ifdef __MSDOS__

#include <string.h>
#include "scr.h"
#include "plat.h"
#include "text.h"
#include "vw.h"

uint8_t scr_ch[TXT_ROWS][TXT_COLS];         /* what each cell is to hold */
#define ch scr_ch
static uint8_t inv[TXT_ROWS][5];            /* ...and which are inverse, a bit each */
uint8_t txt_pal[TXT_ROWS];
static uint8_t shown[TXT_ROWS][TXT_COLS];   /* what the screen holds */
static uint8_t sinv[TXT_ROWS][5];
static uint8_t slook[TXT_ROWS];             /* the look it was drawn in (0xFF: draw it all) */
static uint8_t dirty[TXT_ROWS], any;
static const uint8_t none[5];

uint8_t scr_look(uint8_t row)
{
    uint8_t p = txt_pal[row];
    return p == TP_HUD ? (row ? LOOK_HUD : LOOK_HEAD) : p >= LOOK_HUD ? PAL_TEXT : p;
}

#define IS_INV(bits, col) (((bits)[(col) >> 3] >> ((col) & 7)) & 1)

static void touch(uint8_t row)
{
    dirty[row] = 1;
    any = 1;
}

/* cells col.. (n) of a row drawn from what they are to hold, in runs of
 * plain and inverse (a call each: a cell a call, the C would cost more
 * than the drawing) */
static void cells(uint8_t row, uint8_t col, uint8_t n)
{
    uint8_t k, iv, *ip = inv[row];
    if (!memcmp(ip, none, 5)) {             /* (most: no cell inverse) */
        txt_cells(row, col, n, 0);
        return;
    }
    while (n) {
        iv = IS_INV(ip, col);
        for (k = 1; k < n && IS_INV(ip, col + k) == iv; ++k)
            ;
        txt_cells(row, col, k, iv);
        col += k;
        n -= k;
    }
}

/* a row held to what the screen shows */
static void flush_row(uint8_t r)
{
    uint8_t *w = ch[r], *s = shown[r], col = 0, n = TXT_COLS, k, from;
    uint8_t look = scr_look(r);

    if (look != slook[r]) {                 /* its colours changed: all of it */
        slook[r] = look;
        for (k = 0; k < TXT_COLS && w[k] == ' '; ++k)
            ;
        if (k == TXT_COLS && !memcmp(inv[r], none, 5))
            txt_blank(r);
        else
            cells(r, 0, TXT_COLS);
        memcpy(s, w, TXT_COLS);
        memcpy(sinv[r], inv[r], 5);
        return;
    }
    if (memcmp(sinv[r], inv[r], 5)) {       /* cells turned over: a cell at a time */
        for (; col < TXT_COLS; ++col) {
            if (w[col] == s[col] && IS_INV(inv[r], col) == IS_INV(sinv[r], col))
                continue;
            from = col;
            while (col + 1 < TXT_COLS &&
                   (w[col + 1] != s[col + 1] || IS_INV(inv[r], col + 1) != IS_INV(sinv[r], col + 1)))
                ++col;
            cells(r, from, (uint8_t)(col - from + 1));
        }
        memcpy(s, w, TXT_COLS);
        memcpy(sinv[r], inv[r], 5);
        return;
    }
    /* the cells that changed, a run at a time (one unchanged between two
     * changes is drawn with them: about what another call costs); the
     * unchanged passed over by txt_same */
    while (n) {
        k = txt_same(s + col, w + col, n);
        col += k;
        n -= k;
        if (!n)
            return;
        from = col;
        for (;;) {
            s[col] = w[col];
            ++col;
            if (!--n)
                break;
            k = txt_same(s + col, w + col, n);
            if (k > 1 || k == n)
                break;
            col += k;
            n -= k;
        }
        cells(r, from, (uint8_t)(col - from));
    }
}

/* once a pass (frame_wait): the rows written since, on the screen */
void scr_flush(void)
{
    uint8_t r;
    if (!any)
        return;
    any = 0;
    for (r = 0; r < TXT_ROWS; ++r)
        if (dirty[r]) {
            dirty[r] = 0;
            flush_row(r);
        }
}

void scr_redraw(uint8_t row)                /* a row drawn again, all of it */
{
    slook[row] = 0xFF;
    touch(row);
}

/* a row blank in its look, on the screen now */
static void blank_now(uint8_t row)
{
    memset(ch[row], ' ', TXT_COLS);
    memset(inv[row], 0, sizeof(inv[row]));
    memset(shown[row], ' ', TXT_COLS);
    memset(sinv[row], 0, sizeof(sinv[row]));
    slook[row] = scr_look(row);
    dirty[row] = 0;
    txt_blank(row);
}

void scr_init(void)
{
    scr_begin();
}

/* a text screen comes: the screen cleared at once (the picture is on it),
 * then its colours (CGA's palette is another: nothing shows the change) */
void scr_begin(void)
{
    uint8_t r;
    view_off();                             /* (view_show brings the picture back) */
    for (r = 0; r < TXT_ROWS; ++r) {
        txt_pal[r] = PAL_TEXT;
        blank_now(r);
    }
    txt_begin();
}

void scr_row(uint8_t row, uint8_t p)
{
    if (row >= TXT_ROWS || txt_pal[row] == p)
        return;
    txt_pal[row] = p;
    touch(row);
}

static void put(uint8_t row, uint8_t col, const char *s)
{
    uint8_t *cp = ch[row];
    for (; *s && col < TXT_COLS; ++s, ++col)
        cp[col] = (uint8_t)*s;
    touch(row);
}

void scr_text(uint8_t row, uint8_t col, const char *s)
{
    if (row < TXT_ROWS)
        put(row, col, s);
}

void scr_inverse(uint8_t row, uint8_t col, uint8_t n)
{
    if (row >= TXT_ROWS)
        return;
    while (n-- && col < TXT_COLS) {
        inv[row][col >> 3] ^= (uint8_t)(1 << (col & 7));
        ++col;
    }
    touch(row);
}

void scr_clear_row(uint8_t row)
{
    if (row >= TXT_ROWS)
        return;
    memset(ch[row], ' ', TXT_COLS);
    memset(inv[row], 0, sizeof(inv[row]));
    touch(row);
}

/* rows row..row+n-1 move a row up or down (the row left behind keeps what
 * it held: the game writes it next) */
void scr_scroll(uint8_t row, uint8_t n, uint8_t up)
{
    uint8_t i, last, from;
    if (n < 2 || row + n > TXT_ROWS)
        return;
    last = (uint8_t)(row + n - 1);
    for (i = up ? row : last; i != (up ? last : row); up ? ++i : --i) {
        from = (uint8_t)(up ? i + 1 : i - 1);
        memcpy(ch[i], ch[from], TXT_COLS);
        memcpy(inv[i], inv[from], sizeof(inv[i]));
        txt_pal[i] = txt_pal[from];
        touch(i);
    }
}

void scr_show(void)
{
    scr_flush();
    frame_wait();
    txt_show();
}

/* ---- the picture's words: text row `row` in their look ---- */

/* the row blank, on the screen now (view_show: the text screen goes) */
void scr_hud_blank(uint8_t row)
{
    txt_pal[row] = TP_HUD;
    blank_now(row);
}

void scr_hud(uint8_t row, uint8_t col, const char *s)
{
    if (txt_pal[row] != TP_HUD)
        scr_hud_blank(row);
    put(row, col, s);
}

#endif
