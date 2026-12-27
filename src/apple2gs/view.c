/*
 * view.c -- the picture and what moves over it, on the Apple IIgs.
 *
 * The picture is the server's SCENE (docs/PROTOCOL.md), 320 pixels by 168
 * lines of any class. The engine (engine.s) decodes it as it comes, so the
 * hole draws itself top to bottom over the last one, and keeps the bytes:
 * a text screen is drawn in the same memory, and the picture is made again
 * from them after it. (One too long to keep is asked for again.)
 *
 * The machine has no sprites. What moves is drawn into the picture and the
 * bytes under it kept: seven layers, each over the ones before it, bottom
 * to top the pole, the flag, the golfer, the aim mark, the ball's shadow,
 * the ball, the swing gauge. The game only says where things are (pm_*);
 * once a pass (ov_flush, from frame_wait) the layers from the lowest one
 * that changed are lifted off, top first, and put back, bottom first. The
 * shapes are the IBM PC's (src/msdos/view.c), in the colours every one of
 * the picture's palettes has: server/internal/apple2gs/things.go draws the
 * same, and the rig holds this to it.
 */
#include <string.h>
#include "game.h"
#include "view.h"
#include "plat.h"
#include "scr.h"
#include "a2.h"
#include "gs.h"

#define WORD_ROWS 4             /* row 0, and view.h's three */

uint8_t view_sv;
uint8_t a2_view_on;             /* the picture is on the screen (not a text screen) */
uint8_t gs_shows;               /* what the screen is set for: 0 nothing yet, 1 text, 2 the picture */

#pragma bss-name (push, "BSSG")
uint8_t words[WORD_ROWS][SCR_COLS];   /* the words under the picture, as they stand */
#pragma bss-name (pop)
static uint8_t glass[WORD_ROWS][SCR_COLS];    /* ...and as the screen has them */
static uint8_t said;                          /* rows written since they were drawn, a bit each */

static void ov_wipe(void);
static void ov_forget(void);

void view_init(void)
{
    gs_call(GS_INIT);
    memset(words, ' ', sizeof(words));
    memset(view_hdr, 0, SCENE_HDR);
}

/* a new scene begins: it draws over the last, what moved taken off first */
void view_begin(uint8_t sv)
{
    ov_wipe();                  /* (while the old picture is still whole: it knows by that) */
    view_sv = sv;
    gs_call(GS_BEGIN);
}

void view_feed(const uint8_t *p, uint8_t n)
{
    gp_t = (uint16_t)p;
    gp_n = n;
    gs_call(GS_FEED);
}

/* the picture is stale (a new hole): nothing shows till the next comes */
void view_blank(void)
{
    ov_wipe();
    gp_whole = 0;
    gp_vs = 0;
    gp_kept = 0;
    gp_lost = 0;
    if (a2_view_on)
        gs_call(GS_CLEAR);
}

/* ---- the words under the picture ---- */

static const uint8_t word_ink[WORD_ROWS] = { WS_GOLD, WS_INK, WS_INK, WS_GREY };

static void words_draw(uint8_t row, uint8_t col, uint8_t n)
{
    gp_t = (uint16_t)&words[row][col];
    gp_n = n;
    gp_x = col;
    gp_y = VIEW_H + (row << 3);
    gp_v = word_ink[row];
    gp_k = WS_PAPER;
    gs_call(GS_CELLS);
}

/* the letters the screen has: the arrows are $1C-$1F, as the game's */
uint8_t __fastcall__ gs_letter(uint8_t c)
{
    if (c >= 'a' && c <= 'z')
        return c - 32;
    return c < 0x1C || c > 0x7F ? ' ' : c;
}

/* The words are kept, and once a pass (words_flush) what of a row is not
 * what the screen has is drawn: one cleared and written again never shows
 * empty. */
void hud_text(uint8_t row, uint8_t col, const char *s)
{
    uint8_t c;
    uint8_t *w;
    if (row >= WORD_ROWS)
        return;
    w = words[row];
    for (; (c = (uint8_t)*s) != 0 && col < SCR_COLS; ++s, ++col)
        w[col] = gs_letter(c);
    said |= 1 << row;
}

static void words_flush(void)
{
    uint8_t row, from, upto;
    uint8_t *w, *g;
    if (!said || !a2_view_on)
        return;
    for (row = 0; row < WORD_ROWS; ++row) {
        if (!(said & (1 << row)))
            continue;
        w = words[row];
        g = glass[row];
        for (from = 0; from < SCR_COLS && w[from] == g[from]; ++from)
            ;
        if (from == SCR_COLS)
            continue;
        for (upto = SCR_COLS; w[upto - 1] == g[upto - 1]; --upto)
            ;
        memcpy(g + from, w + from, upto - from);
        words_draw(row, from, upto - from);
        frame_tick();
    }
    said = 0;
}

void hud_clear(uint8_t row)
{
    static const char blank[] = "                                        ";
    hud_text(row, 0, blank);
}

/* a text screen takes the screen (scr.c): what moved goes with the picture */
void view_off(void)
{
    a2_view_on = 0;
    gp_draw = 0;
    ov_forget();
}

/* The picture on, with its words: after a text screen, everything again. */
void view_show(void)
{
    uint8_t row;
    if (a2_view_on)
        return;
    gs_call(GS_DARKEN);
    gs_call(GS_WIPE);
    gs_call(GS_WORDS_ON);
    gs_shows = 2;
    a2_view_on = 1;
    gp_draw = 1;
    ov_forget();
    memcpy(glass, words, sizeof(glass));
    said = 0;
    for (row = 0; row < WORD_ROWS; ++row)
        words_draw(row, 0, SCR_COLS);
    gs_on();
    frame_tick();
    if (gp_lost) {
        gp_whole = 0;           /* more than was kept: it is sent again */
        gp_vs = 0;
        net_again();
    } else if (gp_kept) {
        gs_call(GS_REDRAW);     /* the scene as far as it has come */
        frame_tick();
    }
}

/* ---- what moves ---- */
enum { L_POLE, L_FLAG, L_GOLFER, L_AIM, L_SHADOW, L_BALL, L_BAR, L_N };

#define BALL_MAX 3                              /* the ball's rows, at most */
#define BALL_W(s) ((s) + 1)                     /* (ibmpc.BallW) */
#define AIM_W    5                              /* the mark: three pixels, the dark at each side */
#define AIM_H    5
#define FLAG_W   (FLAG_MAX * 3 / 2)
#define BAR_ROWS (BAR_MAX + BAR_LOW + 1)
#define BAR_TOP  (BAR_ZERO - BAR_MAX)
#define BAR_EDGE (GAUGE_X + GAUGE_W)            /* a thing left of this is under the gauge */
#define ACROSS(w) (((w) + 2) >> 1)              /* the bytes w pixels are in, at most */

/* what is under each: its box's bytes of the screen */
#pragma bss-name (push, "BSSG")
static uint8_t sv_pole[ACROSS(POLE_W + 1) * VIEW_H];
static uint8_t sv_flag[ACROSS(FLAG_W) * FLAG_MAX];
static uint8_t sv_golfer[ACROSS(GOLF_W) * GOLF_H];
static uint8_t sv_aim[ACROSS(AIM_W) * AIM_H];
static uint8_t sv_shadow[ACROSS(BALL_W(BALL_MAX))];
static uint8_t sv_ball[ACROSS(BALL_W(BALL_MAX) + 2) * (BALL_MAX + 2)];
static uint8_t sv_bar[GAUGE_W / 2 * BAR_ROWS];
#pragma bss-name (pop)
static uint8_t *const save[L_N] = { sv_pole, sv_flag, sv_golfer, sv_aim, sv_shadow, sv_ball, sv_bar };

uint8_t ov_on[L_N];                             /* wanted (not static: a rig looks) */
static uint8_t drawn[L_N];                      /* on the picture, its box kept */
static uint8_t b_c[L_N], b_y[L_N], b_w[L_N], b_h[L_N];  /* the box: bytes across, lines, inside the picture */
static uint8_t dirty = L_N;                     /* the lowest layer under the gauge that changed */
static uint8_t bar_dirty;                       /* the gauge is to be drawn whole */
uint8_t ov_hide;                                /* (a rig's: the picture alone, nothing over it) */
uint8_t ov_busy;                                /* the gauge moved in the last three passes (a2.h) */
#ifdef TEST_SCENES
uint8_t ov_pose = 0xFF;                         /* (a rig's: the golfer's pose, where he stands) */
#endif

/* where each is wanted: its left pixel, its top row, its size */
uint16_t ov_x[L_N];
uint8_t ov_y[L_N], ov_h[L_N], ov_w[L_N];
int16_t golf_x;                                 /* the golfer's left edge (it may be off the picture's) */
uint8_t golf_pose, golf_cut;                    /* his pose; the rows of him above the picture */
static int16_t was_x;                           /* ...and as he was drawn */
static uint8_t was_y, was_h, was_cut, golf_kept;
uint8_t bar_fill, bar_cur = 0x80;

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

/* a layer's box: kept (GS_SAVE) or put back (GS_REST) */
static void box_do(uint8_t l, uint8_t what)
{
    gp_t = (uint16_t)save[l];
    gp_x = b_c[l];
    gp_y = b_y[l];
    gp_w = b_w[l];
    gp_h = b_h[l];
    gs_call(what);
}

/* The box of w pixels by h rows from x, y, as much of it as is in the
 * picture: kept. 0: none of it is. */
static uint8_t box(uint8_t l, int16_t x, uint8_t y, uint8_t w, uint8_t h)
{
    int16_t last = x + w - 1;
    if (last < 0 || x >= VIEW_W || y >= VIEW_H || !h)
        return 0;
    if (x < 0)
        x = 0;
    if (last >= VIEW_W)
        last = VIEW_W - 1;
    if (h > VIEW_H - y)
        h = VIEW_H - y;
    b_c[l] = (uint8_t)((uint16_t)x >> 1);
    b_w[l] = (uint8_t)((uint16_t)last >> 1) - b_c[l] + 1;
    b_y[l] = y;
    b_h[l] = h;
    box_do(l, GS_SAVE);
    drawn[l] = 1;
    return 1;
}

/* w by h pixels of a colour from x, y, as many as are in the picture */
static void rect(int16_t x, int16_t y, int8_t w, int16_t h, uint8_t slot)
{
    if (x < 0) {
        w += (int8_t)x;
        x = 0;
    }
    if (y < 0) {
        h += y;
        y = 0;
    }
    if (w > VIEW_W - x)
        w = (int8_t)(VIEW_W - x);
    if (h > VIEW_H - y)
        h = VIEW_H - y;
    if (w <= 0 || h <= 0)
        return;
    gp_x = (uint16_t)x;
    gp_y = (uint16_t)y;
    gp_w = w;
    gp_h = (uint16_t)h;
    gp_v = slot;
    gs_call(GS_RECT);
}

/* The swing gauge's rows, h above the line or under it: their zones and
 * kinds are bar_empty's and bar_filled's (gen/apple2gs/gs0.s). */
static void bar_put(uint8_t row, uint8_t kind)
{
    gp_y = row;
    gp_v = kind;
    gs_call(GS_GAUGE);
}

#define bar_row(h)  bar_empty[(uint8_t)((h) + BAR_LOW)]
#define bar_full(h) bar_filled[(uint8_t)((h) + BAR_LOW)]

static void bar_as_it_is(int8_t h)
{
    bar_put(BAR_ZERO - h, h > 0 && (uint8_t)h <= bar_fill ? bar_full(h) : bar_row(h));
}

/* the falling mark's row: a gap in the fill, a line under it */
static void bar_mark(int8_t c)
{
    uint8_t kind;
    if (c > 0 && (uint8_t)c <= bar_fill)
        kind = GZ_SWING * GK_KINDS + GK_EMPTY;
    else                                /* (a line is the same in every zone) */
        kind = GZ_SWING * GK_KINDS + GK_LINE;
    bar_put(BAR_ZERO - c, kind);
}

/* The golfer: where he stands as he stood (a new pose) what is under him
 * is not kept again, and he never blinks. */
static void golfer_put(void)
{
    if (!golf_kept) {
        if (!box(L_GOLFER, golf_x, ov_y[L_GOLFER], GOLF_W, ov_h[L_GOLFER]))
            return;
        was_x = golf_x;
        was_y = ov_y[L_GOLFER];
        was_h = ov_h[L_GOLFER];
        was_cut = golf_cut;
        frame_tick();
    }
    golf_kept = 0;
    gp_t = (uint16_t)gs_golfer + gs_pose[golf_pose];
    gp_s = (uint16_t)sv_golfer;
    gp_c = golf_cut;
    gp_a = golf_x & 1;
    gp_b = (uint16_t)((golf_x - (golf_x & 1)) / 2);     /* (rounded down, to the left of the screen too) */
    gp_x = b_c[L_GOLFER];
    gp_y = b_y[L_GOLFER];
    gp_w = b_w[L_GOLFER];
    gp_h = b_h[L_GOLFER];
    gs_call(GS_GOLFER);
}

static void draw(uint8_t l)
{
    int8_t h;
    int16_t x = (int16_t)ov_x[l];
    uint8_t y = ov_y[l], w = ov_w[l], n = ov_h[l];
    switch (l) {
    case L_POLE:                        /* the pole, the dark at its right */
        if (box(l, x, y, POLE_W + 1, n)) {
            rect(x, y, POLE_W, n, GS_WHITE);
            rect(x + POLE_W, y, 1, n, GS_BLACK);
        }
        break;
    case L_FLAG:
        if (box(l, x, y, w, n))
            rect(x, y, w, n, GS_RED);
        break;
    case L_AIM:                         /* (its x is its middle) */
        x -= AIM_W / 2;
        if (box(l, x, y, AIM_W, n)) {
            rect(x, y, AIM_W, n, GS_BLACK);
            rect(x + 1, y, AIM_W - 2, n, GS_WHITE);
        }
        break;
    case L_SHADOW:
        if (box(l, x, y, w, 1))
            rect(x, y, w, 1, GS_BLACK);
        break;
    case L_BALL:                        /* the dark all round it, but at its corners */
        if (box(l, x - 1, y ? y - 1 : 0, w + 2, y ? n + 2 : n + 1)) {
            rect(x, (int16_t)y - 1, w, n + 2, GS_BLACK);
            rect(x - 1, y, w + 2, n, GS_BLACK);
            rect(x, y, w, n, GS_WHITE);
        }
        break;
    case L_GOLFER:
        golfer_put();
        break;
    case L_BAR:
        box(l, GAUGE_X, BAR_TOP, GAUGE_W, BAR_ROWS);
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
}

/* the gauge stands at the picture's left edge, where little else comes:
 * it is lifted for a change under it only when that change is there */
static uint8_t under_bar(void)
{
    uint8_t l;
    for (l = dirty; l < L_BAR; ++l) {
        if (drawn[l] && b_c[l] < BAR_EDGE / 2)
            return 1;
        if (ov_on[l] && (l == L_GOLFER ? golf_x < BAR_EDGE : ov_x[l] < BAR_EDGE + 2))
            return 1;
    }
    return 0;
}

/* The screen is bank $E1's; what is drawn in bank 1 is copied there as it is
 * written. Off, what is being drawn does not show. */
#define SHADOW (*(volatile uint8_t *)0xC035)
#define SHADOW_OFF() (SHADOW |= 0x08)
#define SHADOW_ON()  (SHADOW &= 0xF7)

/* What changed since the last pass, drawn: the layers from the lowest one
 * that changed come off, the top one first, and go back on, out of sight;
 * then the boxes they left and the boxes they are in are shown, as they
 * have become: nothing blinks. Nothing is
 * drawn into a picture that is still arriving (it would be painted over,
 * and the bytes kept under it would be the last picture's), nor on a text
 * screen. */
void ov_flush(void)
{
    static uint8_t o_c[L_N], o_y[L_N], o_w[L_N], o_h[L_N];     /* the boxes left (o_w 0: none) */
    uint8_t l, lo, top = L_BAR;
    words_flush();
#ifdef TEST_SCENES
    if (ov_pose != 0xFF && ov_pose != golf_pose && ov_on[L_GOLFER]) {
        golf_pose = ov_pose;
        touch(L_GOLFER);
    }
#endif
    lo = dirty;
    if (!a2_view_on || !view_whole || ov_hide || (lo >= L_BAR && !bar_dirty))
        return;
    if (bar_dirty || under_bar())
        top = L_N;
    if (lo > L_BAR)
        lo = L_BAR;                     /* the gauge alone */
    SHADOW_OFF();
    for (l = top; l-- > lo;) {
        o_w[l] = 0;
        if (!drawn[l])
            continue;
        if (l == L_GOLFER && lo == L_GOLFER && ov_on[l] && was_x == golf_x && was_y == ov_y[l] &&
            was_h == ov_h[l] && was_cut == golf_cut) {
            golf_kept = 1;              /* where he was: the new pose is made from what is kept */
            continue;
        }
        box_do(l, GS_REST);
        drawn[l] = 0;
        o_c[l] = b_c[l];
        o_y[l] = b_y[l];
        o_w[l] = b_w[l];
        o_h[l] = b_h[l];
    }
    for (l = lo; l < top; ++l)
        if (ov_on[l])
            draw(l);
    SHADOW_ON();
    for (l = lo; l < top; ++l) {
        if (o_w[l] && !(drawn[l] && o_c[l] == b_c[l] && o_y[l] == b_y[l] && o_w[l] == b_w[l] && o_h[l] == b_h[l])) {
            gp_x = o_c[l];
            gp_y = o_y[l];
            gp_w = o_w[l];
            gp_h = o_h[l];
            gs_call(GS_SHOW);
        }
        if (drawn[l])
            box_do(l, GS_SHOW);
        frame_tick();
    }
    dirty = L_N;
    bar_dirty = 0;
}

/* nothing is on the screen any more (a text screen's, or the picture just
 * back): all that is wanted is to be drawn */
static void ov_forget(void)
{
    memset(drawn, 0, sizeof(drawn));
    dirty = 0;
    golf_kept = 0;
    bar_dirty = ov_on[L_BAR];
}

/* everything off, and forgotten (a new picture is coming) */
static void ov_wipe(void)
{
    uint8_t l;
    if (a2_view_on && view_whole) {
        for (l = L_N; l--;)
            if (drawn[l])
                box_do(l, GS_REST);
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
    uint8_t w;
    if (size > BALL_MAX)
        size = BALL_MAX;
    w = BALL_W(size);
    if (x >= VIEW_W)
        size = 0, sy = 0xFF;
    want(L_SHADOW, x, sy, w, sy < VIEW_H);
    /* its foot stays on y */
    want(L_BALL, x, y + 1 >= size ? y + 1 - size : 0, w, y < VIEW_H ? size : 0);
}

/* the aim mark at xq (quarter pixels), above row; row 0xFF hides it */
void pm_aim(uint16_t xq, uint8_t row)
{
    if (row == 0xFF || row > VIEW_H) {
        want(L_AIM, 0, 0, 0, 0);
        return;
    }
    if (row >= AIM_H)
        want(L_AIM, xq >> 2, row - AIM_H, AIM_W, AIM_H);
    else
        want(L_AIM, xq >> 2, 0, AIM_W, row);
}

/* the pin: its foot at x, y; h rows tall (0: none). The flag is a block
 * beside its top, a third of its height (ibmpc.FlagSize); what of either
 * is above the picture is not drawn. */
void pm_pin(uint16_t x, uint8_t y, uint8_t h)
{
    uint8_t rows, cut = 0;
    if (!h || y >= VIEW_H || x >= VIEW_W) {
        want(L_POLE, 0, 0, 0, 0);
        want(L_FLAG, 0, 0, 0, 0);
        return;
    }
    rows = h / 3;
    if (rows < 2)
        rows = 2;
    if (rows > FLAG_MAX)
        rows = FLAG_MAX;
    if (h > y + 1)
        cut = h - (y + 1);
    want(L_POLE, x, y + 1 - (h - cut), POLE_W + 1, h - cut);
    want(L_FLAG, x + POLE_W, y + 1 - (h - cut), rows * 3 / 2, rows > cut ? rows - cut : 0);
}

/* the golfer: pose 0xFF hides him. He stands left of the ball at bx, by. */
void pm_golfer(uint8_t pose, uint16_t bx, uint8_t by)
{
    int16_t x = (int16_t)bx - GOLF_DX;
    uint8_t cut = 0;
    if (pose >= GOLF_POSES || by >= VIEW_H || bx >= VIEW_W + GOLF_DX || x <= -GOLF_W) {
        want(L_GOLFER, 0, 0, 0, 0);
        return;
    }
    if (by < GOLF_DY)
        cut = GOLF_DY - by;
    if (pose != golf_pose || x != golf_x || cut != golf_cut) {
        golf_pose = pose;
        golf_x = x;
        golf_cut = cut;
        if (ov_on[L_GOLFER])
            touch(L_GOLFER);
    }
    want(L_GOLFER, (uint16_t)x, by + cut - GOLF_DY, GOLF_W, GOLFER_H - cut);
}

/* ---- the swing gauge ---- */
void pm_bar_off(void)
{
    if (drawn[L_BAR]) {                 /* the top layer: straight off */
        box_do(L_BAR, GS_REST);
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
    uint8_t was;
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
    was = bar_fill;
    while (bar_fill < level) {
        ++bar_fill;
        bar_put(BAR_ZERO - bar_fill, bar_full(bar_fill));
    }
    while (bar_fill > level) {
        bar_put(BAR_ZERO - bar_fill, bar_row(bar_fill));
        --bar_fill;
    }
    if (cursor == bar_cur && was == level)
        return;                         /* (as it stands) */
    if (bar_cur != 0x80 && bar_cur != cursor)   /* the old mark's row as it was */
        bar_as_it_is((int8_t)bar_cur);
    bar_cur = cursor;
    if (cursor != 0x80)
        bar_mark(c);
}
