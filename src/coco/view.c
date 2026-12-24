/*
 * view.c -- the picture and what moves over it, on the CoCo 1/2 and the
 * CoCo 3 (view.h).
 *
 * The picture is the server's SCENE (docs/PROTOCOL.md): a header, then rows
 * of runs of classes, which draw2.asm or draw3.asm turns into the screen's
 * bytes as they come: the hole draws itself top to bottom over the last
 * one. The CoCo 3 shows a class as one of its sixteen colours; the CoCo 1/2
 * as a fill of PMODE 3's four, four pixels by four rows (gen/coco).
 *
 * Each machine has one screen, and a screen of words (the scorecard asked
 * for in the middle of a hole) is drawn over the picture. So the scene's
 * bytes are kept as they come, and the picture is drawn again from them
 * when it is wanted back (view_show); while words are showing, a scene
 * that arrives is read (its header, and that it is whole) and not drawn.
 * The words round the picture are kept the same way: a row above it, three
 * rows under on the CoCo 3 and six on the CoCo 1/2.
 *
 * The machines have no sprites. What moves is drawn into the picture and
 * the bytes under it kept (the Apple II's scheme, src/apple2/view.c):
 * seven layers, each over the ones before it, bottom to top the pole, the
 * flag, the golfer, the aim mark, the ball's shadow, the ball, the swing
 * gauge. The game only says where things are (pm_*); once a pass (ov_flush,
 * from frame_wait) the layers from the lowest one that changed are lifted
 * off, top first, and put back, bottom first. So a flying ball costs the
 * ball and its shadow, and the golfer is drawn only for a new pose.
 */
#include <string.h>
#include "cocoplat.h"
#include "cocotab.h"
#include "cocodraw.h"
#include "game.h"
#include "scr.h"
#include "plat.h"

uint8_t view_sv, view_whole;
uint8_t view_hdr[SCENE_HDR];
uint8_t vw_words = 1;           /* (nothing yet: as good as words) */

/* the decoder's (drawN.asm): the row being made and how far along it, a
 * long run's class while its length is awaited, and whether the screen is
 * to be left alone */
uint8_t vw_row, vw_st, vw_cls, vw_dry = 1;
const uint8_t *vw_fills;        /* each class's fill: a view's, or the map's */
#ifdef COCO3
uint16_t vw_x;
uint8_t vw_line[VIEW_W / 2];    /* the row being made */
extern const uint8_t fill3[], map3[];
#define FILLS fill3
#define MAPS  map3
#else
uint8_t vw_x;
uint8_t vw_keep[144];           /* the row's bytes as they came (129 at most): for the rows that repeat it */
uint8_t vw_kn, vw_kdone;
extern const uint8_t fill2[], map2[];
#define FILLS fill2
#define MAPS  map2
#endif

extern uint8_t vw_scene[];      /* the scene's rows as they came (bufsN.asm: SCENE_MAX) */
static uint16_t scene_n;
static uint8_t scene_kept, got;
static char hud[1 + HUD_ROWS][SCR_COLS];        /* the words round the picture */

static void ov_wipe(void);
extern uint8_t nst_quiet;       /* (src/coco/nstrans.c) */

/* the words' colours: the heading, the rows under, and the last of them */
#ifdef COCO3
#define HEAD_INK    P3_GOLD
#define HEAD_GROUND P3_BLACK
#define HUD_INK     P3_WHITE
#define HUD_DIM     P3_GREY
#define HUD_GROUND  P3_BLACK
#define BLANK       P3_BLACK
#else
#define HEAD_INK    C2_YELLOW
#define HEAD_GROUND C2_RED
#define HUD_INK     C2_YELLOW
#define HUD_DIM     C2_GREEN
#define HUD_GROUND  C2_BLUE
#define BLANK       C2_BLUE
#endif

static uint8_t hud_at(uint8_t row)
{
    return row ? HUD_FIRST - 1 + row : 0;
}

static void home(void)
{
    vw_row = 0;
    vw_x = 0;
    vw_st = 0;
#ifndef COCO3
    vw_kn = vw_kdone = 0;
#endif
}

void view_init(void)
{
    memset(hud, ' ', sizeof(hud));
    vw_fills = FILLS;
    home();
}

/* a new scene begins: it draws over the last, what moved taken off first */
void view_begin(uint8_t sv)
{
    ov_wipe();                  /* (while the old picture is still whole: it knows by that) */
    view_sv = sv;
    view_whole = 0;
    got = 0;
    scene_n = 0;
    scene_kept = 1;
    home();
}

void view_feed(const uint8_t *p, uint8_t n)
{
    for (; n && got < SCENE_HDR; --n) {
        view_hdr[got++] = *p++;
        if (got == SCENE_HDR)
            vw_fills = view_hdr[SN_KIND] == SK_MAP ? MAPS : FILLS;
    }
    if (!n || view_whole)
        return;
    if (scene_n + n <= SCENE_MAX) {
        memcpy(vw_scene + scene_n, p, n);
        scene_n += n;
    } else {
        scene_kept = 0;
    }
    vw_feed(p, n);
    if (vw_row >= VIEW_H)
        view_whole = 1;
}

/* the picture is stale (a new hole): nothing shows till the next comes */
void view_blank(void)
{
    ov_wipe();
    view_whole = 0;
    scene_n = 0;
    scene_kept = 0;
    got = SCENE_HDR;            /* (no scene is coming) */
    home();
    vw_row = VIEW_H;
    if (!vw_words)
        sc_fill(TOP_LINE, VIEW_H, PX_ALL(BLANK));
}

/* ---- the words round the picture ---- */
void hud_text(uint8_t row, uint8_t col, const char *s)
{
    uint8_t n = (uint8_t)strlen(s);
    if (row > HUD_ROWS || col >= SCR_COLS)
        return;
    if (n > SCR_COLS - col)
        n = SCR_COLS - col;
    memcpy(hud[row] + col, s, n);
    if (!vw_words)
        tx_put(hud_at(row), col, s, n);
}

void hud_clear(uint8_t row)
{
    if (row > HUD_ROWS)
        return;
    memset(hud[row], ' ', SCR_COLS);
    if (!vw_words)
        tx_put(hud_at(row), 0, hud[row], SCR_COLS);
}

/* the picture and its words, where a screen of words was */
void view_show(void)
{
    uint8_t r, k;
    uint16_t off;
    if (!vw_words)
        return;
    video_light(0);
    for (r = 0; r <= HUD_ROWS; ++r) {
        tx_hue(hud_at(r), r ? r == HUD_ROWS ? HUD_DIM : HUD_INK : HEAD_INK, r ? HUD_GROUND : HEAD_GROUND);
        tx_put(hud_at(r), 0, hud[r], SCR_COLS);
    }
    vw_words = 0;
    vw_dry = 0;
    if (!view_whole || !scene_kept)
        sc_fill(TOP_LINE, VIEW_H, PX_ALL(BLANK));
    if (scene_n && scene_kept) {        /* what has come of the scene, again */
        home();
        for (off = 0; off < scene_n; off += k) {
            k = scene_n - off > 200 ? 200 : (uint8_t)(scene_n - off);
            vw_feed(vw_scene + off, k);
        }
    }
    video_border(BLANK);
    video_light(1);
}

/* ---- what moves ---- */
enum { L_POLE, L_FLAG, L_GOLFER, L_AIM, L_SHADOW, L_BALL, L_BAR, L_N };

#define POLE_MAX 128
#define FLAG_MAX 10
#define BAR_ROWS (BAR_MAX + BAR_LOW + 1)
#define BAR_TOP  (BAR_ZERO - BAR_MAX)
#define GOLF_W   (16 * WIDE)            /* the golfer's pixels */
#define GOLF_DX  (15 * WIDE)            /* his left edge, from the ball */
#define BAR_W    (8 * WIDE)             /* the gauge's */
#define BALL_W(s) ((s) > 2 ? 4 * WIDE : 2 * WIDE)
#define ART_ROW  8                      /* the golfer's art: bytes a row, 40 rows a pose */

/* a box's bytes for w pixels with a pixel of rim at each side, wherever it starts */
#define BOXW(w, rim) (((w) + 2 * (rim) + 2 * PXB - 2) / PXB)
#define AIM_RIM (INK_AIM_EDGE != NO_INK)
#define S_POLE   (BOXW(WIDE, 0) * POLE_MAX)
#define S_FLAG   (BOXW(FLAG_MAX * WIDE, 0) * FLAG_MAX)
#define S_GOLFER (GOLF_BYTES * GOLFER_H)
#define S_AIM    (BOXW(WIDE, AIM_RIM) * 5)
#define S_SHADOW BOXW(4 * WIDE, 0)
#define S_BALL   (BOXW(4 * WIDE, 1) * 3)
#define S_BAR    (GAUGE_BYTES * BAR_ROWS)
#define S_ALL    (S_POLE + S_FLAG + S_GOLFER + S_AIM + S_SHADOW + S_BALL + S_BAR)

extern uint8_t ov_save[];               /* what is under each (bufsN.asm: S_ALL bytes at least) */
static const uint16_t save_at[L_N] = {
    0,
    S_POLE,
    S_POLE + S_FLAG,
    S_POLE + S_FLAG + S_GOLFER,
    S_POLE + S_FLAG + S_GOLFER + S_AIM,
    S_POLE + S_FLAG + S_GOLFER + S_AIM + S_SHADOW,
    S_POLE + S_FLAG + S_GOLFER + S_AIM + S_SHADOW + S_BALL,
};
#define save(l) (ov_save + save_at[l])
static const uint8_t rim[L_N] = { 0, 0, 0, AIM_RIM, 0, 1, 0 };

uint8_t ov_on[L_N];                     /* wanted (not static: a rig looks) */
static uint8_t drawn[L_N];              /* on the picture, its box kept */
static uint8_t b_col[L_N], b_row[L_N], b_w[L_N], b_h[L_N];
static uint8_t dirty = L_N;             /* the lowest layer under the gauge that changed */
static uint8_t bar_dirty;               /* the gauge is to be drawn whole */
uint8_t ov_hide;                        /* (a rig's: the picture alone, nothing over it) */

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

static void off(uint8_t l)
{
    if (ov_on[l]) {
        ov_on[l] = 0;
        touch(l);
    }
}

/* a layer is to be at x, y, w pixels by h rows (h 0: nowhere) */
static void want(uint8_t l, uint16_t x, uint8_t y, uint8_t w, uint8_t h)
{
    uint8_t r = rim[l];
    if (!h || !w || y >= VIEW_H) {
        off(l);
        return;
    }
    if (x < r)                          /* (its rim on the picture too) */
        x = r;
    if (x + w + r > VIEW_W)
        x = VIEW_W - w - r;
    if (h > VIEW_H - y)
        h = VIEW_H - y;
    if (ov_on[l] && ov_x[l] == x && ov_y[l] == y && ov_w[l] == w && ov_h[l] == h)
        return;
    ov_on[l] = 1;
    ov_x[l] = x;
    ov_y[l] = y;
    ov_w[l] = w;
    ov_h[l] = h;
    touch(l);
}

static void lift(uint8_t l)
{
    bx_rest(save(l), b_col[l], b_row[l], b_w[l], b_h[l]);
    drawn[l] = 0;
}

/* a layer's box: the bytes its pixels (and its rim's) are in; kept */
static void keep(uint8_t l)
{
    uint16_t x = ov_x[l] - rim[l];
    uint8_t c = (uint8_t)(x / PXB);
    b_col[l] = c;
    b_w[l] = (uint8_t)((x + ov_w[l] + 2 * rim[l] - 1) / PXB) - c + 1;
    if (l == L_GOLFER)                  /* (his box is as wide wherever he starts in a byte) */
        b_w[l] = GOLF_BYTES;
    b_row[l] = ov_y[l];
    b_h[l] = ov_h[l];
    bx_save(save(l), c, b_row[l], b_w[l], b_h[l]);
}

/* a rectangle of ink, a pixel of edge at each side of it (NO_INK: none) */
static void rect(uint8_t l, uint8_t ink, uint8_t edge)
{
    keep(l);
    if (edge != NO_INK)
        px_rect(ov_x[l] - 1, ov_y[l], ov_w[l] + 2, ov_h[l], edge);
    px_rect(ov_x[l], ov_y[l], ov_w[l], ov_h[l], ink);
}

/* The swing gauge's rows (as the Atari's view.c has them): h rows above
 * the line, or under it. A tick every tenth of the power: 90 times the
 * square root. */
static const uint8_t ticks[9] = { 28, 40, 49, 57, 64, 70, 75, 80, 85 };

static void gauge_put(uint8_t row, uint8_t k)
{
    bx_rest(gauge_tab + (uint8_t)(k * GAUGE_BYTES), 0, row, GAUGE_BYTES, 1);
}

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
    uint8_t j, n;
    switch (l) {
    case L_POLE:
        rect(l, INK_POLE, NO_INK);
        break;
    case L_AIM:
        rect(l, INK_AIM, INK_AIM_EDGE);
        break;
    case L_BALL:
        rect(l, INK_BALL, INK_EDGE);
        break;
    case L_SHADOW:
        rect(l, INK_SHADOW, NO_INK);
        break;
    case L_FLAG:                        /* a pennant: each row shorter than the one above */
        keep(l);
        n = ov_w[l];
        for (j = 0; j < ov_h[l] && n; ++j, n = n > WIDE ? n - WIDE : 0)
            px_rect(ov_x[l], ov_y[l] + j, n, 1, j ? INK_FLAG : INK_TRIM);
        break;
    case L_GOLFER:
        if (!golf_kept)
            keep(l);
        golf_kept = 0;                  /* (he is made over what is kept: no pose shows a gap) */
        gf_draw(golfer_art + (uint16_t)golf_pose * (ART_ROW * 40), ov_x[l], ov_y[l], ov_h[l], save(l));
        break;
    case L_BAR:
        b_col[l] = 0;
        b_row[l] = BAR_TOP;
        b_w[l] = GAUGE_BYTES;
        b_h[l] = BAR_ROWS;
        bx_save(save(l), 0, BAR_TOP, GAUGE_BYTES, BAR_ROWS);
        for (h = -BAR_LOW; h <= (int8_t)BAR_MAX; ++h)
            bar_as_it_is(h);
        if (bar_cur != 0x80)
            bar_mark((int8_t)bar_cur);
        break;
    }
    drawn[l] = 1;
}

/* the gauge stands at the picture's left edge, where little else comes:
 * it is lifted for a change under it only when that change is there */
static uint8_t under_bar(void)
{
    uint8_t l;
    for (l = dirty; l < L_BAR; ++l)
        if ((drawn[l] && b_col[l] < GAUGE_BYTES) || (ov_on[l] && ov_x[l] <= BAR_W))
            return 1;
    return 0;
}

/* What changed since the last pass, drawn: the layers from the lowest one
 * that changed come off, the top one first, and go back on. Nothing is
 * drawn into a picture that is still arriving (it would be painted over,
 * and the bytes kept under it would be the last picture's), nor into a
 * screen of words. */
void ov_flush(void)
{
    uint8_t l, lo = dirty, top = L_BAR;
    if (vw_words || !view_whole || ov_hide || (lo >= L_BAR && !bar_dirty))
        return;
    if (bar_dirty || under_bar())
        top = L_N;
    if (lo > L_BAR)
        lo = L_BAR;                     /* the gauge alone */
    for (l = top; l-- > lo;) {
        if (!drawn[l])
            continue;
        if (l == L_GOLFER && lo == L_GOLFER && ov_on[l] && b_col[l] == (uint8_t)(ov_x[l] / PXB)
            && b_row[l] == ov_y[l] && b_h[l] == ov_h[l]) {
            golf_kept = 1;              /* where he was: the new pose is made from what is kept */
            continue;
        }
        lift(l);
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
    if (view_whole && !vw_words)
        for (l = L_N; l--;)
            if (drawn[l])
                lift(l);
    memset(ov_on, 0, sizeof(ov_on));
    memset(drawn, 0, sizeof(drawn));
    dirty = L_N;
    bar_dirty = golf_kept = 0;
    bar_fill = 0;
    bar_cur = 0x80;
}

/* a screen of words is drawn over the picture: nothing is on it any more,
 * and what is wanted is drawn again when it is back */
void view_lost(void)
{
    if (vw_words)
        return;
    vw_words = 1;
    vw_dry = 1;
    memset(drawn, 0, sizeof(drawn));
    dirty = 0;
    golf_kept = 0;
    bar_dirty = ov_on[L_BAR];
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
        off(L_AIM);
        return;
    }
    if (row < 5)
        row = 5;
    want(L_AIM, xq >> 2, row - 5, WIDE, 5);
}

/* the pin: its foot at x, y; h rows tall (0: none) */
void pm_pin(uint16_t x, uint8_t y, uint8_t h)
{
    uint8_t flag;
    if (!h || y >= VIEW_H || x + 2 * WIDE > VIEW_W) {
        off(L_POLE);
        off(L_FLAG);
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
    y = y + 1 - h;
    x += WIDE;                          /* (the flag flies beside the pole; no wider than the picture) */
    want(L_FLAG, x, y, (uint16_t)flag * WIDE > VIEW_W - x ? (uint8_t)(VIEW_W - x) : flag * WIDE, flag);
    want(L_POLE, x - WIDE, y, WIDE, h);
}

/* the golfer: pose 0xFF hides him. He stands left of the ball at bx, by. */
void pm_golfer(uint8_t pose, uint16_t bx, uint8_t by)
{
    uint8_t y = by + 3 >= GOLFER_H ? by + 3 - GOLFER_H : 0;
    if (pose >= GOLFER_POSES || bx < GOLF_DX || bx - GOLF_DX > VIEW_W - GOLF_BYTES * PXB || y >= VIEW_H) {
        off(L_GOLFER);
        return;
    }
    if (pose != golf_pose) {
        golf_pose = pose;
        if (ov_on[L_GOLFER])
            touch(L_GOLFER);
    }
    bx -= GOLF_DX;
#ifdef COCO3
    bx &= 0xFFFE;                       /* (a pixel of his art is a byte of the screen) */
#endif
    want(L_GOLFER, bx, y, GOLF_W, GOLFER_H);
}

/* ---- the swing gauge ---- */
void pm_bar_off(void)
{
    if (drawn[L_BAR])                   /* the top layer: straight off */
        lift(L_BAR);
    ov_on[L_BAR] = 0;
    bar_dirty = 0;
    bar_fill = 0;
    bar_cur = 0x80;
}

/* The gauge filled level rows above the line (0-BAR_MAX); cursor: the
 * falling mark's place in rows above the line (negative under it; 0x80:
 * none). Once it is on the picture only the rows that change are put. The
 * link is left alone while it moves: a call to it masks the clock's
 * interrupt, and the swing is timed by the clock. */
void pm_bar(uint8_t level, uint8_t cursor)
{
    int8_t c = (int8_t)cursor;
    nst_quiet = 3;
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
