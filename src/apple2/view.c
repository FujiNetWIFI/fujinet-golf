/*
 * view.c -- the picture and what moves over it, on the Apple II.
 *
 * The picture is the server's SCENE (docs/PROTOCOL.md): a header, then rows
 * of runs of classes, which vw.s turns into the page's bytes as they come:
 * the hole draws itself top to bottom over the last one. A class's fill
 * changes down the rows, so a repeated row is not a copy of the bytes above
 * but the same runs again: the row's bytes of the stream are kept for that.
 * The picture is the screen's top 160 lines. Hi-res: 280 dots a row, and
 * the server keeps blue and green out of a byte (FAM_PAL); double hi-res:
 * 140 pixels of sixteen colours.
 *
 * The machine has no sprites. What moves is drawn into the picture and the
 * bytes under it kept: seven layers, each over the ones before it, bottom
 * to top the pole, the flag, the golfer, the aim mark, the ball's shadow,
 * the ball, the swing gauge. The game only says where things are (pm_*);
 * once a pass (ov_flush, from frame_wait) the layers from the lowest one
 * that changed are lifted off, top first, and put back, bottom first. So a
 * flying ball costs the ball and its shadow, and the golfer is redrawn only
 * for a new pose. In hi-res they are white with a black dot at each side
 * (or black), which any byte can show whatever its palette bit.
 *
 * The four rows of words are under the picture: in hi-res the machine's
 * text (mixed mode: rows 20-23 of the text page, which the text screens
 * use too, so the words are kept here and put back by view_show); in
 * double hi-res letters drawn in the page, only where they changed.
 */
#ifdef __APPLE2__

#include <string.h>
#include "game.h"
#include "view.h"
#include "plat.h"
#include "a2.h"
#include "a2tab.h"

uint8_t view_sv, view_whole;
uint8_t view_hdr[SCENE_HDR];
uint8_t a2_view_on;

enum { V_IDLE, V_HDR, V_ROWS, V_LEN };
static uint8_t vs, got, ink;

/* the row's bytes as they came: for the rows that repeat it */
#define ROW_KEEP 200
static uint8_t rowbuf[ROW_KEEP], rowlen, rowbad, rowdone, row_at;

#ifndef DHGR
static uint8_t on_map;
#endif

static void run(uint8_t c, uint16_t n)
{
#ifndef DHGR
    if (c == C_LEAF && on_map)
        c = A2_MAP_LEAF;
#endif
    if (c >= N_CLASSES)
        c = 0;
    vw_run(c, n);
}

static void keep(uint8_t c)
{
    if (rowdone)
        rowlen = rowbad = rowdone = 0;
    if (rowlen < ROW_KEEP)
        rowbuf[rowlen++] = c;
    else
        rowbad = 1;
}

/* the row above, n times more */
static void again(uint8_t n)
{
    uint8_t i, c;
    while (n--) {
        if (vw_row >= VIEW_H)
            return;
        if (rowbad || !rowdone) {
            vw_dup();
            continue;
        }
        for (i = 0; i < rowlen; ++i) {
            c = rowbuf[i];
            if (c & 15)
                run(c >> 4, c & 15);
            else
                run(c >> 4, (uint16_t)rowbuf[++i] + 16);
        }
        frame_tick();
    }
}

static void ov_wipe(void);
static char words[4][40];               /* the words under the picture, as shown */

void view_init(void)
{
    vw_fills = fill_tab;
#ifndef DHGR
    if (a2_flags & A2F_MONO)
        vw_fills = fill_mono;
#endif
    vw_clear();
    memset(view_hdr, 0, sizeof(view_hdr));
#ifdef DHGR
    memset(words, 0xFF, sizeof(words));         /* (not drawn yet: the first words draw them all) */
#else
    memset(words, ' ', sizeof(words));
#endif
}

/* a new scene begins: it draws over the last, what moved taken off first */
void view_begin(uint8_t sv)
{
    ov_wipe();                  /* (while the old picture is still whole: it knows by that) */
    view_sv = sv;
    view_whole = 0;
    vs = V_HDR;
    got = 0;
    rowlen = rowbad = 0;
    rowdone = row_at = 0;
    vw_home();
}

void view_feed(const uint8_t *p, uint8_t n)
{
    uint8_t c;
    while (n--) {
        c = *p++;
        switch (vs) {
        case V_HDR:
            view_hdr[got++] = c;
            if (got == SCENE_HDR) {
                vs = V_ROWS;
#ifndef DHGR
                on_map = view_hdr[SN_KIND] == SK_MAP;
#endif
            }
            break;
        case V_ROWS:
            if ((c & 0xF0) == ROW_REPEAT) {
                again((c & 15) + 1);
            } else if (c & 15) {
                keep(c);
                run(c >> 4, c & 15);
            } else {
                keep(c);
                ink = c >> 4;
                vs = V_LEN;
                break;
            }
            goto rowend;
        case V_LEN:
            keep(c);
            run(ink, (uint16_t)c + 16);
            vs = V_ROWS;
        rowend:
            if (vw_row != row_at) {     /* a row was finished: what is kept is all of it */
                row_at = vw_row;
                rowdone = 1;
            }
            if (vw_row >= VIEW_H) {
                vs = V_IDLE;
                view_whole = 1;
            }
            break;
        }
    }
}

/* the picture is stale (a new hole): nothing shows till the next comes */
void view_blank(void)
{
    ov_wipe();
    view_whole = 0;
    vs = V_IDLE;
    vw_clear();
}

/* ---- the words under the picture ---- */

/* the stick's and the wind's arrows are not in the machine's letters */
static uint8_t letter(uint8_t c)
{
    static const char arrow[4] = { '^', 'V', '<', '>' };
    if (c >= 0x1C && c < 0x20)
        return arrow[c - 0x1C];
    if (c >= 'a' && c <= 'z')
        return c - 32;
    return c < 0x20 || c > 0x5F ? ' ' : c;
}

void hud_text(uint8_t row, uint8_t col, const char *s)
{
    uint8_t c;
    char *w;
#ifndef DHGR
    uint8_t *t;
#endif
    if (row > 3)
        return;
    w = words[row];
#ifndef DHGR
    t = text_row(20 + row);
#endif
    for (; (c = (uint8_t)*s) != 0 && col < 40; ++s, ++col) {
        c = letter(c);
        if ((uint8_t)w[col] == c)
            continue;
        w[col] = c;
#ifdef DHGR
        dh_char(col, row, c);
        frame_tick();
#else
        if (a2_view_on)
            t[col] = c | 0x80;
#endif
    }
}

void hud_clear(uint8_t row)
{
    static const char blank[] = "                                        ";
    hud_text(row, 0, blank);
}

#ifndef DHGR
/* the text screens used rows 20-23: the words again */
void view_words(void)
{
    uint8_t r, i, *t;
    for (r = 0; r < 4; ++r) {
        t = text_row(20 + r);
        for (i = 0; i < 40; ++i)
            t[i] = (uint8_t)words[r][i] | 0x80;
    }
}
#endif

void view_show(void)
{
    if (a2_view_on)
        return;
#ifndef DHGR
    view_words();
#endif
    a2_view_on = 1;
    gr_on();
}

/* ---- what moves ---- */
enum { L_POLE, L_FLAG, L_GOLFER, L_AIM, L_SHADOW, L_BALL, L_BAR, L_N };

/* The sizes, in this picture's pixels: hi-res's are dots (white, a black
 * dot at each side); double hi-res's are four dots wide, of any colour. */
#ifdef DHGR
#define INK_WHITE   DH_WHITE
#define INK_BLACK   DH_BLACK
#define INK_FLAG    DH_ORANGE
#define POLE_W      1
#define AIM_W       1
#define BALL_W(s)   ((s) > 2 ? 4 : 2)
#define FLAG_W(h)   ((h) > 24 ? 6 : 3)
#define FLAG_DX     1                   /* beside the pole */
#define GOLF_DX     15                  /* the golfer's left edge, from the ball */
#define GOLF_COL(x) ((uint8_t)(((x) << 1) / 7))
#define LEFT_EDGE   8                   /* a thing this far left is under the gauge */
#define W_NARROW    2                   /* a box's pairs of bytes */
#define W_WIDE      3
#define SAVE(w, h)  ((w) * 2 * (h))
#else
#define INK_WHITE   1
#define INK_BLACK   0
#define INK_FLAG    1
#define POLE_W      2
#define AIM_W       2
#define BALL_W(s)   ((s) > 2 ? 7 : 4)
#define FLAG_W(h)   ((h) > 24 ? 14 : 8)
#define FLAG_DX     0                   /* over the pole's top */
#define GOLF_DX     30
#define GOLF_COL(x) ((uint8_t)((x) / 7))
#define LEFT_EDGE   16
#define W_NARROW    2                   /* a box's bytes */
#define W_WIDE      4
#define SAVE(w, h)  ((w) * (h))
#endif
#define POLE_MAX 128
#define FLAG_MAX 10
#define BAR_ROWS (BAR_MAX + BAR_LOW + 1)
#define BAR_TOP  (BAR_ZERO - BAR_MAX)

static uint8_t sv_pole[SAVE(W_NARROW, POLE_MAX)];
static uint8_t sv_flag[SAVE(W_WIDE, FLAG_MAX)];
static uint8_t sv_golfer[SAVE(6, GOLFER_H)];
static uint8_t sv_aim[SAVE(W_NARROW, 5)];
static uint8_t sv_shadow[SAVE(W_WIDE, 1)];
static uint8_t sv_ball[SAVE(W_WIDE, 3)];
static uint8_t sv_bar[SAVE(2, BAR_ROWS)];
static uint8_t *const save[L_N] = { sv_pole, sv_flag, sv_golfer, sv_aim, sv_shadow, sv_ball, sv_bar };

uint8_t ov_on[L_N];                             /* wanted (not static: a rig looks) */
static uint8_t drawn[L_N];                      /* on the picture, its box kept */
static uint8_t b_col[L_N], b_row[L_N], b_w[L_N], b_h[L_N];
static uint8_t dirty = L_N;                     /* the lowest layer under the gauge that changed */
static uint8_t bar_dirty;                       /* the gauge is to be drawn whole */
uint8_t ov_hide;                                /* (a rig's: the picture alone, nothing over it) */
uint8_t ov_busy;                                /* the gauge moved in the last three passes (a2.h) */

/* where each is: its left pixel, its top row */
uint16_t ov_x[L_N];
uint8_t ov_y[L_N], ov_h[L_N], ov_w[L_N];
static uint8_t golf_pose, golf_kept;
static uint8_t bar_fill, bar_cur = 0x80;

static void touch(uint8_t l)
{
    if (l < dirty)
        dirty = l;
}

/* a layer is to be at x, y, w pixels by h rows (h 0: nowhere) */
static void want(uint8_t l, uint16_t x, uint8_t y, uint8_t w, uint8_t h)
{
    if (!h) {
        if (ov_on[l]) {
            ov_on[l] = 0;
            touch(l);
        }
        return;
    }
    if (ov_on[l] && ov_x[l] == x && ov_y[l] == y && ov_w[l] == w && ov_h[l] == h)
        return;
    ov_on[l] = 1;
    ov_x[l] = x;
    ov_y[l] = y;
    ov_w[l] = w;
    ov_h[l] = h;
    touch(l);
}

static void box_of(uint8_t l)
{
    bx_col = b_col[l];
    bx_row = b_row[l];
    bx_w = b_w[l];
    bx_h = b_h[l];
}

/* a rectangle of ink: its box kept, then stamped */
static void rect(uint8_t l, uint8_t ink)
{
    uint16_t x = ov_x[l];
    uint8_t n = ov_w[l];
#ifdef DHGR
    if (x + n > VIEW_W)
        x = VIEW_W - n;
    st_c = ink;
#else
    if (!x)
        x = 1;                          /* (room for the edge's dot) */
    if (x + n + 1 > VIEW_W)
        x = VIEW_W - n - 1;
    st_e = ink ? 1 : 0x81;
#endif
    st_n = n;
    mk_rect(x);
    bx_row = ov_y[l];
    bx_h = ov_h[l];
    b_col[l] = bx_col;
    b_row[l] = bx_row;
    b_w[l] = bx_w;
    b_h[l] = bx_h;
    box_save(save[l]);
    stamp();
}

/* The swing gauge's rows (as the Atari's view.c has them): h rows above
 * the line, or under it. A tick every tenth of the power: 90 times the
 * square root. */
static const uint8_t ticks[9] = { 28, 40, 49, 57, 64, 70, 75, 80, 85 };

/* a row with nothing in it: its zone and kind (gauge_tab's entry) */
static uint8_t bar_row(int8_t h)
{
    uint8_t i;
    if (h < 0)
        return GZ_UNDER * GK_KINDS + ((h & 1) ? GK_HATCH_A : GK_HATCH_B);
    if (h == 0 || h == BAR_G || h == 64 || h == 63)
        return GZ_SWING * GK_KINDS + GK_LINE;
    if (h == BAR_G + 1)
        return GZ_OVER * GK_KINDS + GK_LINE;
    if (h > BAR_G)
        return GZ_OVER * GK_KINDS + ((h & 1) ? GK_HATCH_A : GK_HATCH_B);
    for (i = 0; i < 9; ++i)
        if (ticks[i] == h)
            return GZ_SWING * GK_KINDS + GK_TICK;
    return GZ_SWING * GK_KINDS + GK_EMPTY;
}

/* ...and filled: solid, a tick or a line in it a gap */
static uint8_t bar_full(int8_t h)
{
    uint8_t k = bar_row(h), z = h > BAR_G ? GZ_OVER : GZ_SWING;
    k -= z * GK_KINDS;
    return z * GK_KINDS + (k == GK_EMPTY || k >= GK_HATCH_A ? GK_FILL : GK_EMPTY);
}

static void bar_as_it_is(int8_t h)
{
    gauge_put(BAR_ZERO - h, h > 0 && (uint8_t)h <= bar_fill ? bar_full(h) : bar_row(h));
}

/* the falling mark's row: a gap in the fill, a line under it */
static void bar_mark(int8_t c)
{
    if (c > 0 && (uint8_t)c <= bar_fill)
        gauge_put(BAR_ZERO - c, GZ_SWING * GK_KINDS + GK_EMPTY);
    else
        gauge_put(BAR_ZERO - c, (c < 0 ? GZ_UNDER : GZ_SWING) * GK_KINDS + GK_LINE);
}

static void draw(uint8_t l)
{
    int8_t h;
    switch (l) {
    case L_POLE:
    case L_AIM:
    case L_BALL:
        rect(l, INK_WHITE);
        break;
    case L_FLAG:
        rect(l, INK_FLAG);
        break;
    case L_SHADOW:
        rect(l, INK_BLACK);
        break;
    case L_GOLFER:
        if (!golf_kept) {
            b_col[l] = GOLF_COL(ov_x[l]);
            b_row[l] = ov_y[l];
            b_w[l] = 6;
            b_h[l] = ov_y[l] + GOLFER_H > VIEW_H ? VIEW_H - ov_y[l] : GOLFER_H;
            box_of(l);
            box_save(save[l]);
            frame_tick();
        }
        golf_kept = 0;
        gl_x = ov_x[l];
        gl_y = ov_y[l];
        gl_sv = save[l];
        golfer(golfer_art + (uint16_t)golf_pose * (GOLFER_H * 2));
        break;
    case L_BAR:
        b_col[l] = 0;
        b_row[l] = BAR_TOP;
        b_w[l] = 2;
        b_h[l] = BAR_ROWS;
        box_of(l);
        box_save(save[l]);
        for (h = -BAR_LOW; h <= (int8_t)BAR_MAX; ++h) {
            bar_as_it_is(h);
            if (!(h & 15))
                frame_tick();
        }
        if (bar_cur != 0x80)
            bar_mark((int8_t)bar_cur);
        break;
    }
    frame_tick();
    drawn[l] = 1;
}

/* the gauge stands at the picture's left edge, where little else comes:
 * it is lifted for a change under it only when that change is there */
static uint8_t under_bar(void)
{
    uint8_t l;
    for (l = dirty; l < L_BAR; ++l)
        if ((drawn[l] && b_col[l] < 2) || (ov_on[l] && ov_x[l] < LEFT_EDGE))
            return 1;
    return 0;
}

/* What changed since the last pass, drawn: the layers from the lowest one
 * that changed come off, the top one first, and go back on. Nothing is
 * drawn into a picture that is still arriving (it would be painted over,
 * and the bytes kept under it would be the last picture's). */
void ov_flush(void)
{
    uint8_t l, lo = dirty, top = L_BAR;
    if (!view_whole || ov_hide || (lo >= L_BAR && !bar_dirty))
        return;
    if (bar_dirty || under_bar())
        top = L_N;
    if (lo > L_BAR)
        lo = L_BAR;                     /* the gauge alone */
    for (l = top; l-- > lo;) {
        if (!drawn[l])
            continue;
        if (l == L_GOLFER && lo == L_GOLFER && ov_on[l] && b_col[l] == GOLF_COL(ov_x[l]) && b_row[l] == ov_y[l]) {
            golf_kept = 1;              /* where he was: the new pose is made from what is kept */
            continue;
        }
        box_of(l);
        box_rest(save[l]);
        drawn[l] = 0;
    }
    for (l = lo; l < top; ++l)
        if (ov_on[l])
            draw(l);
    dirty = L_N;
    bar_dirty = 0;
}

/* everything off, and forgotten (a new picture is coming) */
static void ov_wipe(void)
{
    uint8_t l;
    if (view_whole) {
        for (l = L_N; l--;) {
            if (drawn[l]) {
                box_of(l);
                box_rest(save[l]);
            }
        }
    }
    memset(ov_on, 0, sizeof(ov_on));
    memset(drawn, 0, sizeof(drawn));
    dirty = L_N;
    bar_dirty = golf_kept = 0;
    bar_fill = 0;
    bar_cur = 0x80;
}

void pm_wipe(void)
{
    ov_wipe();
}

/* the ball at x (pixels), y; size 0 hides it; sy 0xFF: no shadow */
void pm_ball(uint16_t x, uint8_t y, uint8_t size, uint8_t sy)
{
    uint8_t w = BALL_W(size);
    if (size > 3)
        size = 3;
    if (x >= VIEW_W)
        size = 0, sy = 0xFF;
    want(L_SHADOW, x, sy, w, sy < VIEW_H);
    /* its foot stays on y */
    want(L_BALL, x, y + 1 >= size ? y + 1 - size : 0, w, y < VIEW_H ? size : 0);
}

/* the aim mark at xq (quarter pixels), on row; row 0xFF hides it */
void pm_aim(uint16_t xq, uint8_t row)
{
    if (row == 0xFF || row > VIEW_H) {
        want(L_AIM, 0, 0, 0, 0);
        return;
    }
    if (row < 5)
        row = 5;
    want(L_AIM, xq >> 2, row - 5, AIM_W, 5);
}

/* the pin: its foot at x, y; h rows tall (0: none) */
void pm_pin(uint16_t x, uint8_t y, uint8_t h)
{
    uint8_t flag;
    if (!h || y >= VIEW_H || x >= VIEW_W) {
        want(L_POLE, 0, 0, 0, 0);
        want(L_FLAG, 0, 0, 0, 0);
        return;
    }
    if (h > y + 1)
        h = y + 1;
    if (h > POLE_MAX)
        h = POLE_MAX;
    flag = h / 3;
    if (flag < 2)
        flag = 2;
    if (flag > FLAG_MAX)
        flag = FLAG_MAX;
    want(L_POLE, x, y + 1 - h, POLE_W, h);
    want(L_FLAG, x + FLAG_DX, y + 1 - h, FLAG_W(h), flag);
}

/* the golfer: pose 0xFF hides him. He stands left of the ball at bx, by. */
void pm_golfer(uint8_t pose, uint16_t bx, uint8_t by)
{
    uint8_t y = by + 3 >= GOLFER_H ? by + 3 - GOLFER_H : 0;
    if (pose == 0xFF || bx < GOLF_DX || GOLF_COL(bx - GOLF_DX) > 34 || y >= VIEW_H) {
        want(L_GOLFER, 0, 0, 0, 0);
        return;
    }
    if (pose != golf_pose) {
        golf_pose = pose;
        if (ov_on[L_GOLFER])
            touch(L_GOLFER);
    }
    want(L_GOLFER, bx - GOLF_DX, y, 16, GOLFER_H);
}

/* ---- the swing gauge ---- */
void pm_bar_off(void)
{
    if (drawn[L_BAR]) {                 /* the top layer: straight off */
        box_of(L_BAR);
        box_rest(save[L_BAR]);
        drawn[L_BAR] = 0;
    }
    ov_on[L_BAR] = 0;
    bar_dirty = 0;
    bar_fill = 0;
    bar_cur = 0x80;
}

/* The gauge filled level rows above the line (0-BAR_MAX); cursor: the
 * falling mark's place in rows above the line (negative under it; 0x80:
 * none). Once it is on the picture only the rows that change are put. */
void pm_bar(uint8_t level, uint8_t cursor)
{
    int8_t c = (int8_t)cursor;
    ov_busy = 3;
    if (level > BAR_MAX)
        level = BAR_MAX;
    if (cursor != 0x80 && (c < -BAR_LOW || c > (int8_t)BAR_MAX))
        cursor = 0x80;
    if (!drawn[L_BAR]) {                /* it comes on whole, with the pass's drawing */
        ov_on[L_BAR] = 1;
        bar_fill = level;
        bar_cur = cursor;
        bar_dirty = 1;
        return;
    }
    while (bar_fill < level) {
        ++bar_fill;
        gauge_put(BAR_ZERO - bar_fill, bar_full(bar_fill));
    }
    while (bar_fill > level) {
        gauge_put(BAR_ZERO - bar_fill, bar_row(bar_fill));
        --bar_fill;
    }
    if (bar_cur != 0x80)                /* the old mark's row as it was */
        bar_as_it_is((int8_t)bar_cur);
    bar_cur = cursor;
    if (cursor != 0x80)
        bar_mark(c);
}

#endif
