/*
 * view.c -- the picture, its words and what moves over it, on the PC: all
 * three programs'.
 *
 * The picture is the server's SCENE (docs/PROTOCOL.md): a header, then
 * rows of runs of classes, 320 pixels by 168 rows, on screen lines 8-175.
 * Each program turns a run into its own screen's bytes (vw.h: CGA's
 * dithers, the sixteen colours, VGA's shading), as it comes: the hole
 * draws itself top to bottom over the last one. A class's fill changes
 * down the rows, so a repeated row is not a copy of the bytes above but
 * the same runs again: the row's bytes of the stream are kept for that.
 * The words are text rows of the same screen (scr.c's scr_hud): row 0
 * above the picture, rows 22-24 under it.
 *
 * The screen is one bitmap, and the text screens (the scorecard asked for
 * in mid-hole, the waiting room) are drawn on it too. So a scene's bytes
 * are kept as they come (4K: the longest of the built-in courses' is
 * under 2K), and while a text screen is up a scene that arrives is only
 * kept and counted; view_show writes the words again and runs what was
 * kept through the decoder.
 *
 * A PC has no sprites. What moves is drawn into the picture and the bytes
 * under it kept: seven layers, each over the ones before it, bottom to top
 * the pole, the flag, the golfer, the aim mark, the ball's shadow, the
 * ball, the swing gauge (the Apple II's way, src/apple2/view.c). The game
 * only says where things are (pm_*); once a pass (ov_flush, from
 * frame_wait) the layers from the lowest one that changed are lifted off,
 * top first, and put back, bottom first. So a flying ball costs the ball
 * and its shadow, and the golfer is drawn again only for a new pose. Their
 * pixel values, the gauge's rows and the golfer are the server's
 * (gen/msdos: server/cmd/pcgen), each screen's own.
 */
#ifdef __MSDOS__

#include <string.h>
#include <i86.h>
#include <dos.h>
#include "game.h"
#include "view.h"
#include "plat.h"
#include "scr.h"
#include "text.h"
#include "msdos.h"
#include "vw.h"
#include "pctab.h"

uint8_t view_sv, view_whole;
uint8_t view_hdr[SCENE_HDR];
uint8_t view_on;                /* the picture is on the screen */

/* the scene as it came: for the picture's return (XFLAGS=-DKEEP=512: a
 * rig's, to see a scene too long for it asked for again) */
#ifndef KEEP
#define KEEP 4096
#endif
static uint8_t kept[KEEP];
static uint16_t kept_n;
uint8_t view_lost;              /* it was longer than that: it is asked for again */

enum { V_IDLE, V_HDR, V_ROWS, V_LEN };
static uint8_t vs, got, ink;
static uint16_t at_x;           /* the place: pixels of the row so far, */
static uint8_t at_row;          /*  the rows whole */

/* the row's bytes as they came: for the rows that repeat it (a row is 320
 * runs at most, a byte each) */
#define ROW_KEEP 320
static uint8_t rowbuf[ROW_KEEP];
static uint16_t rowlen;
static uint8_t rowdone, rowbad;

static char words[4][TXT_COLS + 1];     /* the words as they stand, each row a string */

static void ov_wipe(void);
static void ov_forget(void);

/* a run of n pixels of class c; `draw`: on the screen too */
static void run(uint8_t c, uint16_t n, uint8_t draw)
{
    if (at_row >= VIEW_H)
        return;
    if (n > VIEW_W - at_x)      /* (a run never passes its row's end) */
        n = VIEW_W - at_x;
    if (draw) {
        if (!at_x)
            vw_row(at_row);
        vw_run(c < N_CLASSES ? c : 0, n);
    }
    at_x += n;
    if (at_x >= VIEW_W) {
        at_x = 0;
        ++at_row;
        rowdone = 1;            /* what is kept is all of a row */
    }
}

static void keep(uint8_t c)
{
    if (rowdone) {
        rowlen = 0;
        rowbad = rowdone = 0;
    }
    if (rowlen < ROW_KEEP)
        rowbuf[rowlen++] = c;
    else
        rowbad = 1;
}

/* the row above, n times more */
static void again(uint8_t n, uint8_t draw)
{
    uint16_t i;
    uint8_t c;
    while (n-- && at_row < VIEW_H) {
        if (!draw || !rowdone || rowbad || at_x) {
            ++at_row;
            continue;
        }
        for (i = 0; i < rowlen; ++i) {
            c = rowbuf[i];
            if (c & 15)
                run(c >> 4, c & 15, 1);
            else
                run(c >> 4, (uint16_t)rowbuf[++i] + 16, 1);
        }
    }
}

static void decode(const uint8_t *p, uint16_t n, uint8_t draw)
{
    uint8_t c;
    while (n--) {
        c = *p++;
        switch (vs) {
        case V_HDR:
            view_hdr[got++] = c;
            if (got == SCENE_HDR) {
                vs = V_ROWS;
                if (draw)
                    vw_scene();
            }
            break;
        case V_ROWS:
            if ((c & 0xF0) == ROW_REPEAT) {
                again((uint8_t)((c & 15) + 1), draw);
            } else if (c & 15) {
                keep(c);
                run(c >> 4, c & 15, draw);
            } else {
                keep(c);
                ink = c >> 4;
                vs = V_LEN;
                break;
            }
            goto rowend;
        case V_LEN:
            keep(c);
            run(ink, (uint16_t)c + 16, draw);
            vs = V_ROWS;
        rowend:
            if (at_row >= VIEW_H) {
                vs = V_IDLE;
                view_whole = 1;
            }
            break;
        }
    }
}

static void start(void)
{
    vs = V_HDR;
    got = 0;
    at_x = 0;
    at_row = 0;
    rowlen = 0;
    rowbad = rowdone = 0;
    view_whole = 0;
}

static void bar_init(void);

void view_init(void)
{
    uint8_t r;
    bar_init();
    for (r = 0; r < 4; ++r) {
        memset(words[r], ' ', TXT_COLS);
        words[r][TXT_COLS] = 0;
    }
    memset(view_hdr, 0, sizeof(view_hdr));
    /* the words' colours are the picture's own (the server's) */
    txt_look[LOOK_HUD][0] = pc_things[PT_INK];
    txt_look[LOOK_HUD][1] = pc_things[PT_PAPER];
    txt_look[LOOK_HEAD][0] = pc_things[PT_HEAD];
    txt_look[LOOK_HEAD][1] = pc_things[PT_HEADP];
}

/* a new scene begins: it draws over the last, what moved taken off first */
void view_begin(uint8_t sv)
{
    ov_wipe();                  /* (while the old picture is still whole: it knows by that) */
    view_sv = sv;
    kept_n = 0;
    view_lost = 0;
    start();
}

void view_feed(const uint8_t *p, uint8_t n)
{
    if (kept_n + n <= KEEP) {
        memcpy(kept + kept_n, p, n);
        kept_n += n;
    } else {
        view_lost = 1;
    }
    decode(p, n, view_on);
}

/* the picture is stale (a new hole): nothing shows till the next comes */
void view_blank(void)
{
    ov_wipe();
    view_whole = 0;
    vs = V_IDLE;
    kept_n = 0;
    view_lost = 0;
    if (view_on)
        vw_clear();
}

/* ---- the words ---- */

static uint8_t text_row(uint8_t row)
{
    return row ? (uint8_t)(HUD_ROW + row - 1) : 0;
}

/* the stick's and the wind's arrows are not in the font */
static char letter(uint8_t c)
{
    static const char arrow[4] = { '^', 'V', '<', '>' };
    if (c >= 0x1C && c < 0x20)
        return arrow[c - 0x1C];
    return (char)(c < 0x20 || c > 0x7F ? ' ' : c);
}

void hud_text(uint8_t row, uint8_t col, const char *s)
{
    uint8_t k;
    char *w;
    if (row > 3 || col >= TXT_COLS)
        return;
    w = words[row];
    for (k = col; *s && k < TXT_COLS; ++s, ++k)
        w[k] = letter((uint8_t)*s);
    if (view_on)                /* (scr.c draws the cells that changed, once a pass) */
        scr_hud(text_row(row), col, w + col);
}

void hud_clear(uint8_t row)
{
    if (row > 3)
        return;
    memset(words[row], ' ', TXT_COLS);
    if (view_on)
        scr_hud(text_row(row), 0, words[row]);
}

/* a text screen takes the screen (scr.c): what moved is gone with the
 * picture, and comes back with it */
void view_off(void)
{
    view_on = 0;
    ov_forget();
}

/* The picture on, with its words: after a text screen, everything again. */
void view_show(void)
{
    uint8_t r;
    if (view_on)
        return;
    for (r = 0; r < TXT_ROWS; ++r)      /* (the text screen's rows off: the picture's lines blank) */
        scr_hud_blank(r);
    video_picture();
    view_on = 1;
    ov_forget();
    for (r = 0; r < 4; ++r)
        scr_hud(text_row(r), 0, words[r]);
    scr_flush();
    if (view_lost) {
        /* a scene past what is kept can't be drawn again: it is sent again */
        view_whole = 0;
        vs = V_IDLE;
        net_again();
    } else if (kept_n) {                /* the scene as far as it has come */
        start();
        decode(kept, kept_n, 1);
    }
}

/* ---- what moves ---- */
enum { L_POLE, L_FLAG, L_GOLFER, L_AIM, L_SHADOW, L_BALL, L_BAR, L_N };

#define T(i)     pc_things[i]
#define BALL_MAX 3                              /* the ball's rows, at most */
#define BALL_W(s) ((s) + 1)                     /* (ibmpc.BallW) */
#define AIM_W    5                              /* the mark: three pixels, the dark at each side */
#define AIM_H    5
#define FLAG_W   (FLAG_MAX * 3 / 2)
#define BAR_ROWS (BAR_MAX + BAR_LOW + 1)
#define BAR_TOP  (BAR_ZERO - BAR_MAX)
#define BAR_EDGE (GAUGE_X + GAUGE_W)            /* a thing left of this is under the gauge */
#define SPAN(x, w) ((((x) + (w) - 1) >> VW_SHIFT) - ((x) >> VW_SHIFT) + 1)

/* what is under each: its box's bytes of the screen */
static uint8_t sv_pole[VW_BYTES(POLE_W + 1) * VIEW_H];
static uint8_t sv_flag[VW_BYTES(FLAG_W) * FLAG_MAX];
static uint8_t sv_golfer[VW_BYTES(GOLF_W) * GOLFER_H];
static uint8_t sv_aim[VW_BYTES(AIM_W) * AIM_H];
static uint8_t sv_shadow[VW_BYTES(BALL_W(BALL_MAX))];
static uint8_t sv_ball[VW_BYTES(BALL_W(BALL_MAX) + 2) * (BALL_MAX + 2)];
static uint8_t sv_bar[SPAN(GAUGE_X, GAUGE_W) * BAR_ROWS];
static uint8_t *const save[L_N] = { sv_pole, sv_flag, sv_golfer, sv_aim, sv_shadow, sv_ball, sv_bar };

uint8_t ov_on[L_N];                             /* wanted (not static: a rig looks) */
static uint8_t drawn[L_N];                      /* on the picture, its box kept */
static uint16_t b_x[L_N];                       /* the box: pixels, rows, inside the picture */
static uint8_t b_y[L_N], b_w[L_N], b_h[L_N];
static uint8_t dirty = L_N;                     /* the lowest layer under the gauge that changed */
static uint8_t bar_dirty;                       /* the gauge is to be drawn whole */
uint8_t ov_hide;                                /* (a rig's: the picture alone, nothing over it) */
#ifdef TEST_SCENES
uint8_t ov_pose = 0xFF;                         /* (a rig's: the golfer's pose, where he stands) */
#endif

/* where each is wanted: its left pixel, its top row, its size */
uint16_t ov_x[L_N];
uint8_t ov_y[L_N], ov_h[L_N], ov_w[L_N];
static int16_t golf_x;                          /* the golfer's left edge (it may be off the picture's) */
static uint8_t golf_pose, golf_cut;             /* his pose; the rows of him above the picture */
static int16_t was_x;                           /* ...and as he was drawn */
static uint8_t was_y, was_h, was_cut, was_pose, golf_skip, golf_kept;
static uint8_t rowb[VW_BYTES(GOLF_W)];          /* a row of him as the screen's bytes */
static uint8_t bar_fill, bar_cur = 0x80;

/* a row of a layer: its pixel values (0xFF: none), the first one's pixel */
static uint8_t rowv[GOLF_W];
static int16_t row_x;
static uint8_t row_w, row_skip;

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

/* rows j.. (n of them) of a layer's box: kept, or (back) put back */
static void box_rows(uint8_t l, uint8_t j, uint8_t n, uint8_t back)
{
    uint16_t first = b_x[l] >> VW_SHIFT;
    uint8_t nb = (uint8_t)(((b_x[l] + b_w[l] - 1) >> VW_SHIFT) - first + 1);
    vw_blit(VW_LINE(b_y[l] + j + VIEW_TOP) + first, save[l] + (uint16_t)j * nb, nb, n | (uint16_t)back << 8);
}

/* A layer's box: rows y.. (h) of row_w pixels from row_x, as much of it
 * as is in the picture (row_skip: the pixels off its left edge); kept.
 * 0: none of it is. */
static uint8_t box(uint8_t l, uint8_t y, uint8_t h)
{
    int16_t x = row_x;
    uint8_t w = row_w;
    row_skip = 0;
    if (x < 0) {
        if (-x >= (int16_t)w)
            return 0;
        row_skip = (uint8_t)-x;
        w -= row_skip;
        x = 0;
    }
    if (x >= VIEW_W || y >= VIEW_H || !h)
        return 0;
    if (x + w > VIEW_W)
        w = (uint8_t)(VIEW_W - x);
    if (y + h > VIEW_H)
        h = VIEW_H - y;
    b_x[l] = (uint16_t)x;
    b_y[l] = y;
    b_w[l] = w;
    b_h[l] = h;
    box_rows(l, 0, h, 0);
    return 1;
}

/* row j of a layer's box: rowv's pixels */
static void row_put(uint8_t l, uint8_t j, uint8_t skip)
{
    vw_put(VW_LINE(b_y[l] + j + VIEW_TOP), b_x[l], b_w[l], rowv + skip);
}

/* The swing gauge's rows (as the Atari's view.c has them, and
 * server/internal/ibmpc/gauge.go): h rows above the line, or under it. A
 * tick every tenth of the power: 90 times the square root. */
static const uint8_t ticks[9] = { 28, 40, 49, 57, 64, 70, 75, 80, 85 };

/* a row of it: pc_gauge's bytes copied in (it begins and ends on a byte of
 * every screen) */
#define GAUGE_B  (GAUGE_W >> VW_SHIFT)
static void gauge_put(uint8_t row, uint8_t kind)
{
    vw_blit(VW_LINE(row + VIEW_TOP) + (GAUGE_X >> VW_SHIFT), (uint8_t *)pc_gauge + (uint16_t)kind * GAUGE_B,
            GAUGE_B, 0x0101);
}

/* a row with nothing in it: its zone and kind (pc_gauge's entry) */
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

/* each row's two kinds, worked out once (view_init): [h + BAR_LOW] */
static uint8_t bar_empty[BAR_ROWS], bar_solid[BAR_ROWS];

static void bar_as_it_is(int8_t h)
{
    gauge_put(BAR_ZERO - h, (h > 0 && (uint8_t)h <= bar_fill ? bar_solid : bar_empty)[h + BAR_LOW]);
}

static void bar_init(void)
{
    int8_t h;
    for (h = -BAR_LOW; h <= (int8_t)BAR_MAX; ++h) {
        bar_empty[h + BAR_LOW] = bar_row(h);
        bar_solid[h + BAR_LOW] = h > 0 ? bar_full(h) : bar_row(h);
    }
}

/* the falling mark's row: a gap in the fill, a line under it */
static void bar_mark(int8_t c)
{
    if (c > 0 && (uint8_t)c <= bar_fill)
        gauge_put(BAR_ZERO - c, GZ_SWING * GK_KINDS + GK_EMPTY);
    else
        gauge_put(BAR_ZERO - c, (c < 0 ? GZ_UNDER : GZ_SWING) * GK_KINDS + GK_LINE);
}

/* The golfer (ibmpc.GolferRuns): a row is the x of its first pixel, a
 * count of runs, the runs: code << 3 | length - 1, a code two pixel values
 * (pc_codes) for the even and the odd of x + row; code 0 is clear. A row
 * is made in memory, from the bytes kept under him and his runs, and goes
 * to the screen in one copy. Where he stands as he stood (a new pose) his
 * box is not kept again, he never blinks, and a row that is the same in
 * both poses (his legs, mostly) is left alone: the gauge is rising when
 * his pose changes, and must not wait for him. */
static void golfer(void)
{
    const uint8_t *p = pc_golfer + pc_pose[golf_pose], *q = pc_golfer + pc_pose[was_pose], *cv;
    uint8_t r, j, x, n, c, k, ph, whole, nb, *sv, kept = golf_kept, same;
    uint16_t first, line;
    if (!golf_kept) {
        row_x = golf_x;
        row_w = GOLF_W;
        if (!box(L_GOLFER, ov_y[L_GOLFER], ov_h[L_GOLFER]))
            return;
        golf_skip = row_skip;
        was_x = golf_x;
        was_y = ov_y[L_GOLFER];
        was_h = ov_h[L_GOLFER];
        was_cut = golf_cut;
    }
    golf_kept = 0;
    /* (all of his width is in the picture, as good as always: vwa.asm draws
     * a row from its runs; else a row of values is made and what is in is
     * put) */
    whole = !golf_skip && b_w[L_GOLFER] == GOLF_W;
    first = b_x[L_GOLFER] >> VW_SHIFT;
    nb = (uint8_t)(((b_x[L_GOLFER] + b_w[L_GOLFER] - 1) >> VW_SHIFT) - first + 1);
    sv = save[L_GOLFER];
    for (r = 0; r < GOLFER_H; ++r, q += q[1] + 2) {
        x = p[0];
        n = p[1];
        p += 2;
        j = r - was_cut;
        if (r < was_cut || j >= b_h[L_GOLFER]) {
            p += n;
            continue;
        }
        same = kept && q[0] == x && q[1] == n && !memcmp(q + 2, p, n);
        if (same || (!kept && !n)) {    /* as it is on the screen: nothing to do */
            p += n;
            sv += nb;
            continue;
        }
        line = VW_LINE(b_y[L_GOLFER] + j + VIEW_TOP);
        if (whole) {
            memcpy(rowb, sv, nb);
            if (n)
                vw_gol(rowb, (b_x[L_GOLFER] & ((1 << VW_SHIFT) - 1)) + x, p, n | (uint16_t)((x + r) & 1) << 8);
            vw_blit(line + first, rowb, nb, 0x0101);
            p += n;
            sv += nb;
            continue;
        }
        if (kept)
            vw_blit(line + first, sv, nb, 0x0101);
        sv += nb;
        memset(rowv, 0xFF, GOLF_W);
        for (; n; --n) {
            c = *p >> 3;
            k = (*p++ & 7) + 1;
            if (c) {
                cv = pc_codes + c * 2;
                ph = (x + r) & 1;
                for (; k; --k, ph ^= 1)
                    rowv[x++] = cv[ph];
            } else {
                x += k;
            }
        }
        vw_put(line, b_x[L_GOLFER], b_w[L_GOLFER], rowv + golf_skip);
    }
    was_pose = golf_pose;
    drawn[L_GOLFER] = 1;
}

static void draw(uint8_t l)
{
    int8_t h;
    uint8_t j, k, w = ov_w[l];
    row_x = (int16_t)ov_x[l];
    row_w = w;
    switch (l) {
    case L_POLE:                        /* the pole, the dark at its right */
        memset(rowv, T(PT_POLE), POLE_W);
        rowv[POLE_W] = T(PT_EDGE);
        break;
    case L_FLAG:
        memset(rowv, T(PT_FLAG), w);
        break;
    case L_AIM:                         /* (its x is its middle) */
        memset(rowv, T(PT_AIM), AIM_W);
        rowv[0] = rowv[AIM_W - 1] = T(PT_EDGE);
        row_x -= AIM_W / 2;
        break;
    case L_SHADOW:
        memset(rowv, T(PT_EDGE), w);
        break;
    case L_BALL:                        /* the dark all round it, but at its corners */
        --row_x;
        row_w = w + 2;
        k = ov_y[l] ? 0 : 1;            /* (its ring's top row is off the picture) */
        if (!box(l, ov_y[l] - 1 + k, ov_h[l] + 2 - k))
            return;
        for (j = 0; j < b_h[l]; ++j, ++k) {
            if (k && k <= ov_h[l]) {
                memset(rowv, T(PT_BALL), w + 2);
                rowv[0] = rowv[w + 1] = T(PT_EDGE);
            } else {
                memset(rowv, T(PT_EDGE), w + 2);
                rowv[0] = rowv[w + 1] = 0xFF;
            }
            row_put(l, j, row_skip);
        }
        drawn[l] = 1;
        return;
    case L_GOLFER:
        golfer();
        return;
    case L_BAR:
        row_x = GAUGE_X;
        row_w = GAUGE_W;
        if (!box(l, BAR_TOP, BAR_ROWS))
            return;
        for (h = -BAR_LOW; h <= (int8_t)BAR_MAX; ++h)
            bar_as_it_is(h);
        if (bar_cur != 0x80)
            bar_mark((int8_t)bar_cur);
        drawn[l] = 1;
        return;
    }
    if (!box(l, ov_y[l], ov_h[l]))
        return;
    for (j = 0; j < b_h[l]; ++j)
        row_put(l, j, row_skip);
    drawn[l] = 1;
}

/* the gauge stands at the picture's left edge, where little else comes:
 * it is lifted for a change under it only when that change is there */
static uint8_t under_bar(void)
{
    uint8_t l;
    for (l = dirty; l < L_BAR; ++l) {
        if (drawn[l] && b_x[l] < BAR_EDGE)
            return 1;
        if (ov_on[l] && (l == L_GOLFER ? golf_x < BAR_EDGE : ov_x[l] < BAR_EDGE + 2))
            return 1;
    }
    return 0;
}

/* What changed since the last pass, drawn: the layers from the lowest one
 * that changed come off, the top one first, and go back on. Nothing is
 * drawn into a picture that is still arriving (it would be painted over,
 * and the bytes kept under it would be the last picture's), nor on a text
 * screen. */
void ov_flush(void)
{
    uint8_t l, lo;
    uint8_t top = L_BAR;
    if (dos_steady)
        --dos_steady;
#ifdef TEST_SCENES
    if (ov_pose != 0xFF && ov_pose != golf_pose && ov_on[L_GOLFER]) {
        golf_pose = ov_pose;
        touch(L_GOLFER);
    }
#endif
    lo = dirty;
    if (!view_on || !view_whole || ov_hide || (lo >= L_BAR && !bar_dirty))
        return;
    if (bar_dirty || under_bar())
        top = L_N;
    if (lo > L_BAR)
        lo = L_BAR;                     /* the gauge alone */
    for (l = top; l-- > lo;) {
        if (!drawn[l])
            continue;
        if (l == L_GOLFER && lo == L_GOLFER && ov_on[l] && was_x == golf_x && was_y == ov_y[l] &&
            was_h == ov_h[l] && was_cut == golf_cut) {
            golf_kept = 1;              /* where he was: the new pose is made from what is kept */
            continue;
        }
        box_rows(l, 0, b_h[l], 1);
        drawn[l] = 0;
    }
    for (l = lo; l < top; ++l)
        if (ov_on[l])
            draw(l);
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
    if (view_on && view_whole) {
        for (l = L_N; l--;)
            if (drawn[l])
                box_rows(l, 0, b_h[l], 1);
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
        box_rows(L_BAR, 0, b_h[L_BAR], 1);
        drawn[L_BAR] = 0;
    }
    ov_on[L_BAR] = 0;
    bar_dirty = 0;
    bar_fill = 0;
    bar_cur = 0x80;
}

/* The gauge filled level rows above the line (0-BAR_MAX); cursor: the
 * falling mark's place in rows above the line (negative under it; 0x80:
 * none). Once it is on the picture only the rows that change are put.
 * While it moves the passes are to be alike (msdos.h's dos_steady). */
void pm_bar(uint8_t level, uint8_t cursor)
{
    int8_t c = (int8_t)cursor;
    uint8_t was;
    dos_steady = 3;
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
        gauge_put(BAR_ZERO - bar_fill, bar_solid[bar_fill + BAR_LOW]);
    }
    while (bar_fill > level) {
        gauge_put(BAR_ZERO - bar_fill, bar_empty[bar_fill + BAR_LOW]);
        --bar_fill;
    }
    if (cursor == bar_cur && was == level)
        return;                         /* (as it stands: a row put twice a pass would flicker) */
    if (bar_cur != 0x80 && bar_cur != cursor)   /* the old mark's row as it was */
        bar_as_it_is((int8_t)bar_cur);
    bar_cur = cursor;
    if (cursor != 0x80)
        bar_mark(c);
}

#endif
