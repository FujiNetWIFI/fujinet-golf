/*
 * tmsc.c -- scr.h and view.h on the TMS9918A, for the clients written in C
 * (the Coleco Adam's). The drawing is src/tms9918's assembler (tmsc.h).
 *
 * The machine has one bitmap: a screen of words (the scorecard asked for
 * in the middle of a hole) is drawn over the picture. So the scene's bytes
 * are kept as they come, and the picture is drawn again from them when it
 * is wanted back; while words are showing, a scene that arrives is read
 * (the client needs its header and to know it is whole) and not drawn. The
 * words around the picture are kept the same way.
 */
#include <string.h>
#include "game.h"
#include "scr.h"
#include "plat.h"
#include "tmsc.h"

#define SCENE_MAX 2048          /* (the server's are 1.7K at most for this screen) */
#define COLS 32

static uint8_t words = 1;       /* the screen is words (or nothing yet), not the picture */
static uint8_t w_lo[SCR_ROWS], w_hi[SCR_ROWS];  /* a row's cells with letters: lo to hi-1 */
static uint8_t v_col[SCR_ROWS], v_n[SCR_ROWS];  /* ...and those shown inverse */
static uint8_t scene[SCENE_MAX];
static uint16_t scene_n;
static uint8_t scene_sv, scene_kept;
static char hud[1 + HUD_ROWS][COLS];

/* TEXT, TITLE, HEAD, HILITE, DIM */
static const uint8_t pal[] = {
    INK(C_WHITE, C_DGREEN), INK(C_WHITE, C_DRED), INK(C_WHITE, C_DBLUE),
    INK(C_BLACK, C_LYELLOW), INK(C_MGREEN, C_DGREEN),
};
/* a seat's row, and the golfer's top */
static const uint8_t seat_row[SEATS] = {
    INK(C_WHITE, C_MRED), INK(C_WHITE, C_LBLUE), INK(C_BLACK, C_DYELLOW), INK(C_WHITE, C_MAGENTA),
    INK(C_BLACK, C_CYAN), INK(C_BLACK, C_GRAY), INK(C_BLACK, C_LRED), INK(C_BLACK, C_WHITE),
};
#define HUD_INK INK(C_WHITE, C_DBLUE)

/* ---- words ---- */
static void plain(uint8_t row)          /* a row's inverse cells as the rest */
{
    if (!v_n[row])
        return;
    TG_DE(row, v_col[row]);
    TG_B(v_n[row]);
    tg_a = 0;
    tg_tx_tint();
    v_n[row] = 0;
}

static void colour(uint8_t row, uint8_t c)
{
    if (tx_rows[row] == c && !v_n[row])
        return;
    v_n[row] = 0;
    TG_DE(row, c);
    tg_tx_colour();
}

static void put(uint8_t row, uint8_t col, const char *s)
{
    uint8_t n = strlen(s);
    if (col >= COLS || !n)
        return;
    if (n > COLS - col)
        n = COLS - col;
    if (col < w_lo[row])
        w_lo[row] = col;
    if (col + n > w_hi[row])
        w_hi[row] = col + n;
    tg_hl = (uint16_t)s;
    TG_DE(row, col);
    tg_tx_put();
}

static void wipe(uint8_t row)
{
    plain(row);
    if (w_hi[row] > w_lo[row]) {
        TG_DE(row, w_lo[row]);
        TG_B(w_hi[row] - w_lo[row]);
        tg_tx_wipe();
    }
    w_lo[row] = COLS;
    w_hi[row] = 0;
}

static void border(uint8_t c)
{
    tg_a = c;
    tg_border();
}

void scr_init(void)
{
}

void scr_begin(void)
{
    uint8_t r;
    tms_off();
    sp_hidden = 1;                      /* (the sprites keep their places for the picture's return) */
    sp_dirty = 1;
    tg_sp_flush();
    for (r = 0; r < SCR_ROWS; ++r) {
        if (words) {
            wipe(r);
        } else {                        /* the picture was here: all of it */
            TG_DE(r, 0);
            tg_tx_clear();
            w_lo[r] = COLS;
            w_hi[r] = 0;
        }
        colour(r, pal[PAL_TEXT]);
    }
    if (!words) {
        words = 1;
        tv_dry = 1;
    }
    border(C_DGREEN);
}

void scr_row(uint8_t row, uint8_t p)
{
    colour(row, p >= PAL_SEAT ? seat_row[(p - PAL_SEAT) & 7] : pal[p]);
}

void scr_text(uint8_t row, uint8_t col, const char *s)
{
    plain(row);
    put(row, col, s);
}

void scr_inverse(uint8_t row, uint8_t col, uint8_t n)
{
    plain(row);
    if (col >= COLS || !n)
        return;
    if (n > COLS - col)
        n = COLS - col;
    v_col[row] = col;
    v_n[row] = n;
    TG_DE(row, col);
    TG_B(n);
    tg_a = 1;
    tg_tx_tint();
}

void scr_scroll(uint8_t row, uint8_t n, uint8_t up)
{
    (void)row;
    (void)n;
    (void)up;
}

void scr_clear_row(uint8_t row)
{
    wipe(row);
}

void scr_show(void)
{
    tms_on();
}

/* ---- the picture ---- */
static uint8_t hud_at(uint8_t row)
{
    return row ? 17 + row : 0;          /* (tms.inc: HUD_ROW1 is 18) */
}

void view_init(void)
{
    uint8_t r;
    memset(hud, ' ', sizeof(hud));
    for (r = 0; r < SCR_ROWS; ++r)
        w_lo[r] = COLS;
    tv_dry = 1;
}

void view_begin(uint8_t sv)
{
    scene_n = 0;
    scene_sv = sv;
    scene_kept = 1;
    tg_sp_wipe();
    tg_a = sv;
    tg_tv_begin();
}

void view_feed(const uint8_t *p, uint8_t n)
{
    if (scene_n + n <= SCENE_MAX) {
        memcpy(scene + scene_n, p, n);
        scene_n += n;
    } else {
        scene_kept = 0;
    }
    tg_hl = (uint16_t)p;
    TG_B(n);
    tg_tv_feed();
}

void view_blank(void)
{
    scene_n = 0;
    scene_kept = 0;
    tg_sp_wipe();
    tg_tv_blank();
}

/* the picture and its words, where a screen of words was */
void view_show(void)
{
    uint8_t r, k;
    uint16_t off;
    static char line[COLS + 1];
    if (!words) {
        tms_on();
        return;
    }
    tms_off();
    for (r = 0; r < SCR_ROWS; ++r) {
        wipe(r);
        if (r == 0 || r > 17)
            colour(r, HUD_INK);
        else
            tx_rows[r] = 0;             /* the picture's: its colours are no row's any more */
    }
    border(C_BLACK);
    words = 0;
    tv_dry = 0;
    for (r = 0; r <= HUD_ROWS; ++r) {
        memcpy(line, hud[r], COLS);
        line[COLS] = 0;
        put(hud_at(r), 0, line);
    }
    if (scene_n && scene_kept) {        /* what has come of the scene, again */
        tg_a = scene_sv;
        tg_tv_begin();
        for (off = 0; off < scene_n; off += k) {
            k = scene_n - off > 200 ? 200 : (uint8_t)(scene_n - off);
            tg_hl = (uint16_t)(scene + off);
            TG_B(k);
            tg_tv_feed();
        }
    } else {
        tg_tv_blank();
    }
    sp_hidden = 0;
    sp_dirty = 1;
    tg_sp_flush();
    tms_on();
}

void hud_text(uint8_t row, uint8_t col, const char *s)
{
    uint8_t n = strlen(s);
    if (row > HUD_ROWS || col >= COLS)
        return;
    if (n > COLS - col)
        n = COLS - col;
    memcpy(hud[row] + col, s, n);
    if (!words) {
        static char b[COLS + 1];
        memcpy(b, s, n);
        b[n] = 0;
        put(hud_at(row), col, b);
    }
}

void hud_clear(uint8_t row)
{
    if (row > HUD_ROWS)
        return;
    memset(hud[row], ' ', COLS);
    if (!words)
        wipe(hud_at(row));
}

/* ---- what moves ---- */
void pm_wipe(void)
{
    tg_sp_wipe();
    pm_bar_off();
}

void pm_ball(uint16_t x, uint8_t y, uint8_t size, uint8_t sy)
{
    tg_hl = x;
    TG_DE(y, size);
    TG_B(sy);
    tg_sp_ball();
}

void pm_aim(uint16_t xq, uint8_t row)
{
    tg_hl = xq;
    TG_DE(row, 0);
    tg_sp_aim();
}

void pm_pin(uint16_t x, uint8_t y, uint8_t h)
{
    tg_hl = x;
    TG_DE(y, h);
    tg_sp_pin();
}

/* he wears his seat's colour (the scorecard's row) */
void pm_golfer(uint8_t pose, uint16_t bx, uint8_t by)
{
    uint8_t s = st[O_SUBJECT];
    tg_a = pose;
    tg_hl = bx;
    TG_DE(by, s < SEATS ? seat_row[s] & 15 : C_WHITE);
    tg_sp_golfer();
}

void pm_bar(uint8_t level, uint8_t cursor)
{
    if (words)
        return;
    tg_a = level;
    tg_bc = cursor;
    tg_bar_set();
}

void pm_bar_off(void)
{
    if (!words)
        tg_bar_off();
}

void tms_frame(void)
{
    tg_sp_flush();
}
