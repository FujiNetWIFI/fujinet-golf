/*
 * view.c -- the picture and what moves over it, on the H19 (view.h).
 *
 * The picture is the server's SCENE in its card family (docs/PROTOCOL.md):
 * a header, the patterns (a cell's four quarters, two bytes each), then
 * runs of cells, each a class or a pattern of one class on another. A cell
 * is one character of the terminal: 64 by 22 of them, with the words about
 * the shot in a panel of twelve columns at their left and the swing gauge
 * between the two; a row of words over it all, and two under.
 *
 * A class is a character (gen/h89/h19tab.h, from the server's
 * internal/h19, which draws the same screens and counts their bytes): the
 * sky and the rough black, the fairway white, the green grey. The
 * terminal's ROM has a cell's four quarters only as white on black, so a
 * pattern is a quarter-block character where its classes are those two,
 * and otherwise the cell is whichever class has more of it. The horizon is
 * a line along the top of the first row of ground, where that row is
 * black.
 *
 * A row is shown when all of it has come, never before: the sending
 * (h19.c) weighs a whole row to choose how to send it.
 *
 * The terminal has one screen, and a screen of words (the scorecard asked
 * for in the middle of a hole) is drawn over the picture. So the picture's
 * characters are kept (pic), and the words round it, and both are wanted
 * again when the picture is (view_show); while words are showing, a scene
 * that arrives is taken into pic and not shown.
 *
 * What moves has no memory of its own either: the pin, the golfer, the aim
 * mark and the ball are characters in the picture's cells, in that order,
 * each over what is there (in reverse video on a white cell, so it is
 * black). When one of them changes, the cells they were in are the
 * picture's again and all four are put back: at most a few dozen cells,
 * of which only those that differ are sent.
 */
#define H19_TABLES
#include <string.h>
#include "game.h"
#include "scr.h"
#include "plat.h"
#include "h19.h"
#include "h89.h"
#ifdef TEST_SCENES
#include "fixture.h"                    /* (the rig's scenes, shown alone: view_frame) */
#endif

uint8_t view_sv, view_whole;
uint8_t view_hdr[SCENE_HDR];

#define PIC_COLS  (VIEW_W / 2)
#define PIC_ROWS  (VIEW_H / 2)
#define PIC_COL   16                    /* the picture's first column */
#define PIC_ROW   1
#define PANEL_W   12                    /* the panel's letters */
#define CELLS     (PIC_COLS * PIC_ROWS)
#define NO_ROW    0xFF

extern uint8_t scr_up;                  /* (scr.c) a text screen is on */
static uint8_t pic[PIC_ROWS][PIC_COLS]; /* the picture's characters as they came */
static char head[H19_COLS];             /* the row over the picture */
static char panel[PIC_ROWS][PANEL_W];   /* the words beside it */
static char under[2][H19_COLS];         /* the rows under it */

/* the scene coming in: how much of its header and of its patterns, and
 * the kind of scene it is; then (h19feed.asm reads the runs) its patterns'
 * count and each one's quarters, the run being read, the cell it has come
 * to and where that is kept, the horizon's row, and for this kind of scene
 * each class's character and each set of quarters' */
static uint8_t got, pats_got, kind;
uint8_t vf_pats, vf_pat[14], vf_run[2], vf_got;
uint8_t vf_row, vf_col, vf_edge;
uint8_t *vf_cell;
uint8_t vf_fill[16], vf_quad[16];
const uint8_t *vf_ptr;                  /* the bytes handed to view_runs */
uint8_t vf_n;
void view_runs(void);                   /* h19feed.asm */
#if H19_EDGE != 'z' || N_CLASSES != 10 || VIEW_W != 128 || VIEW_H != 44
#error "h19feed.asm has these as its own constants"
#endif

static void things_off(void);
static void bar_show(void);

/* ---- the scene ---- */

void view_init(void)
{
    memset(pic, H19_BLANK, sizeof(pic));
    memset(head, ' ', sizeof(head));
    memset(panel, ' ', sizeof(panel));
    memset(under, ' ', sizeof(under));
    memcpy(vf_quad, h19_quad, sizeof(vf_quad));
    scr_up = 1;
    vf_edge = NO_ROW;
    vf_cell = pic[0];
}

void view_begin(uint8_t scene)
{
    things_off();
    view_sv = scene;
    view_whole = 0;
    got = 0;
    vf_pats = 0xFF;                     /* (not read yet) */
    pats_got = vf_got = 0;
    vf_row = vf_col = 0;
    vf_cell = pic[0];
    kind = SK_VIEW;
    vf_edge = NO_ROW;
}

/* a row of the picture, all of it here: on the screen */
void show_row(uint8_t row) __z88dk_fastcall
{
    memcpy(h19_row[PIC_ROW + row] + PIC_COL, pic[row], PIC_COLS);
    h19_touch(PIC_ROW + row);
}

void view_feed(const uint8_t *data, uint8_t count)
{
    uint8_t octet, pat;
    for (; count && got < SCENE_HDR; --count) {
        view_hdr[got++] = *data++;
        if (got == SCENE_HDR) {
            /* the kind of scene says which characters (a class the game
             * has not is the sky's); a view's horizon, the row its line is
             * in */
            kind = view_hdr[SN_KIND] <= SK_MAP ? view_hdr[SN_KIND] : SK_VIEW;
            memset(vf_fill, h19_class[kind][C_SKY], sizeof(vf_fill));
            memcpy(vf_fill, h19_class[kind], N_CLASSES);
            if (kind == SK_VIEW && view_hdr[SN_HORIZON] != NO_HORIZON)
                vf_edge = view_hdr[SN_HORIZON] >> 1;
        }
    }
    if (view_whole)
        return;
    for (; count; --count, ++data) {
        octet = *data;
        if (vf_pats == 0xFF) {
            vf_pats = octet > 14 ? 14 : octet;
            continue;
        }
        if (pats_got >= vf_pats * 2)
            break;
        /* a pattern's row: its two pixels in the byte's top bits */
        pat = pats_got >> 1;
        if (pats_got & 1)
            vf_pat[pat] |= (octet >> 7 & 1) << 2 | (octet >> 6 & 1) << 3;
        else
            vf_pat[pat] = (octet >> 7 & 1) | (octet >> 6 & 1) << 1;
        ++pats_got;
    }
    vf_ptr = data;                      /* the runs (h19feed.asm) */
    vf_n = count;
    view_runs();
}

/* the picture is stale (a new hole): nothing shows till the next comes */
void view_blank(void)
{
    uint8_t line;
    things_off();
    view_whole = 0;
    got = SCENE_HDR;                    /* (no scene is coming) */
    vf_row = PIC_ROWS;
    memset(pic, H19_BLANK, sizeof(pic));
    if (!scr_up)
        for (line = 0; line < PIC_ROWS; ++line)
            show_row(line);
}

/* ---- the words round the picture ---- */

/* a row's place: where its letters are kept and how many there are */
static char *words(uint8_t row, uint8_t *wide)
{
    *wide = H19_COLS;
    if (row == 0)
        return head;
    if (row >= H19_MSG)
        return under[row - H19_MSG];
    *wide = PANEL_W;
    return panel[row - PIC_ROW];
}

void hud_text(uint8_t row, uint8_t col, const char *text)
{
    uint8_t wide, from;
    char *kept;
    if (row >= H19_ROWS)
        return;
    kept = words(row, &wide);
    if (col >= wide)
        return;
    from = col;
    for (; *text && col < wide; ++text, ++col)
        kept[col] = (char)h19_map[(uint8_t)*text & 0x7F];
    if (!scr_up && memcmp(h19_row[row] + from, kept + from, col - from)) {
        memcpy(h19_row[row] + from, kept + from, col - from);
        h19_touch(row);
    }
}

void hud_clear(uint8_t row)
{
    uint8_t wide;
    char *kept;
    if (row >= H19_ROWS)
        return;
    kept = words(row, &wide);
    memset(kept, ' ', wide);
    if (!scr_up)
        h19_fill(row, 0, wide, H19_BLANK);
}

/* ---- what moves ---- */

#define OV_MAX   72                     /* cells the things can be in: a pole of 22 and its flag, the golfer's 30, two */
#define NO_MARK  0x80

static uint8_t pin_tall, pin_row, pin_odd;      /* the pin: its height in pixels (0: none), its foot's row of pixels */
static uint8_t pin_col;
static uint8_t man_pose = 0xFF;                 /* the golfer: his pose (0xFF: none), his box's first cell */
static int8_t man_row, man_col;
static uint8_t aim_on, aim_row, aim_col;
static uint8_t ball_chr, ball_row, ball_col;    /* the ball: its character (0: none) */
static uint8_t ov_row[OV_MAX], ov_col[OV_MAX], ov_n;    /* the cells they are drawn in */
static uint8_t ov_dirty;

/* a thing's character over the cell at row, col of the picture */
static void over(int8_t row, int8_t col, uint8_t chr)
{
    uint8_t *cell;
    if (row < 0 || row >= PIC_ROWS || col < 0 || col >= PIC_COLS || ov_n >= OV_MAX)
        return;
    cell = h19_row[PIC_ROW + row] + PIC_COL + col;
    if (*cell == H19_SOLID)
        chr ^= H19_REV;
    if (*cell != chr) {
        *cell = chr;
        h19_touch(PIC_ROW + row);
    }
    ov_row[ov_n] = (uint8_t)row;
    ov_col[ov_n] = (uint8_t)col;
    ++ov_n;
}

/* the cells the things were in are the picture's again, then each thing
 * is put where it is now: the pin, the golfer, the aim mark, the ball */
static void compose(void)
{
    uint8_t idx, pos, chr;
    int8_t row, top;
    const char *art;

    ov_dirty = 0;
    for (idx = 0; idx < ov_n; ++idx)
        h19_put(PIC_ROW + ov_row[idx], PIC_COL + ov_col[idx], pic[ov_row[idx]][ov_col[idx]]);
    ov_n = 0;
    if (pin_tall) {
        /* the pole a line down the half of the cell it is in, the flag a
         * corner beside its top, on the side the pole's line touches */
        top = (int8_t)((pin_row + 1 - pin_tall) >> 1);
        for (row = top; row <= (int8_t)(pin_row >> 1); ++row)
            over(row, (int8_t)pin_col, pin_odd ? G_RIGHT : G_LEFT);
        over(top, (int8_t)pin_col + (pin_odd ? 1 : -1), pin_odd ? G_TRI_L : G_TRI_R);
    }
    if (man_pose < GOLFER_POSES)
        for (idx = 0; idx < GOLFER_ROWS; ++idx) {
            art = h19_golfer[man_pose][idx];
            for (pos = 0; pos < GOLFER_W; ++pos) {
                chr = (uint8_t)art[pos];
                if (chr != ' ')
                    over(man_row + (int8_t)idx, man_col + (int8_t)pos, chr);
            }
        }
    if (aim_on)
        over((int8_t)aim_row, (int8_t)aim_col, G_SOUTH);
    if (ball_chr)
        over((int8_t)ball_row, (int8_t)ball_col, ball_chr);
}

/* nothing stands on the picture (a new scene is coming) */
static void things_off(void)
{
    pin_tall = 0;
    man_pose = 0xFF;
    aim_on = 0;
    ball_chr = 0;
    ov_dirty = 1;
}

void pm_wipe(void)
{
    things_off();
}

/* the ball at x (pixels), y; size 0 hides it. Near (size 2 or more) it is
 * a disc; far, the quarter of its cell it is in. It has no shadow here. */
void pm_ball(uint16_t xpos, uint8_t ypos, uint8_t size, uint8_t shadow)
{
    uint8_t chr = 0, row = (uint8_t)(ypos >> 1), col = (uint8_t)(xpos >> 1);
    (void)shadow;
    if (size && xpos < VIEW_W && ypos < VIEW_H)
        chr = size >= 2 ? G_DOT : h19_quad[1 << ((ypos & 1) * 2 + ((uint8_t)xpos & 1))];
    if (chr == ball_chr && (!chr || (row == ball_row && col == ball_col)))
        return;
    ball_chr = chr;
    ball_row = row;
    ball_col = col;
    ov_dirty = 1;
}

/* the aim mark at xq (quarter pixels), on row; row 0xFF hides it: an arrow
 * down at the cell over the row */
void pm_aim(uint16_t quarters, uint8_t row)
{
    uint8_t shown = row != 0xFF && row < VIEW_H, col = (uint8_t)(quarters >> 3);
    row = (row >> 1) ? (row >> 1) - 1 : 0;
    if (shown == aim_on && (!shown || (row == aim_row && col == aim_col)))
        return;
    aim_on = shown;
    aim_row = row;
    aim_col = col;
    ov_dirty = 1;
}

/* the pin: its foot at x, y; h rows of pixels tall (0: none) */
void pm_pin(uint16_t xpos, uint8_t ypos, uint8_t tall)
{
    if (ypos >= VIEW_H || xpos >= VIEW_W)
        tall = 0;
    if (tall > ypos + 1)
        tall = ypos + 1;
    if (tall == pin_tall && (!tall || (ypos == pin_row && (uint8_t)(xpos >> 1) == pin_col && ((uint8_t)xpos & 1) == pin_odd)))
        return;
    pin_tall = tall;
    pin_row = ypos;
    pin_col = (uint8_t)(xpos >> 1);
    pin_odd = (uint8_t)xpos & 1;
    ov_dirty = 1;
}

/* the golfer: pose 0xFF hides him. He stands left of the ball at bx, by:
 * the ball is the cell after his box, on its last row. */
void pm_golfer(uint8_t pose, uint16_t ballx, uint8_t bally)
{
    int8_t row = (int8_t)(bally >> 1) - (GOLFER_ROWS - 1), col = (int8_t)(ballx >> 1) - GOLFER_W;
    if (pose >= GOLFER_POSES || ballx >= VIEW_W || bally >= VIEW_H)
        pose = 0xFF;
    if (pose == man_pose && (pose == 0xFF || (row == man_row && col == man_col)))
        return;
    man_pose = pose;
    man_row = row;
    man_col = col;
    ov_dirty = 1;
}

/* ---- the swing gauge ----
 * Three columns of the panel next to the picture, the picture's rows tall:
 * the falling mark's, the bar's, the ticks'. A row is two steps, a step
 * GAUGE_UNIT of the game's units (view.h: 90 to 100%, 99 to the top, 30
 * under the line). The bar is grey from the line to 100%, hatched over
 * that (the overswing) and lined under the line; what is filled is white.
 * A tick every tenth of the power, which is the height squared; the line,
 * the half and the whole are arrows at the bar. The mark is a half block
 * beside the bar.
 *
 * The game has it up, empty, for as long as the aim is ours (PM_BAR_KEPT,
 * src/play.c): at 9600 baud a gauge first drawn as the swing began was a
 * fifth of a second in coming, with the power already rising. */
#define MARK_COL 13
#define BAR_COL  14
#define TICK_COL 15

static uint8_t bar_on, bar_fill;        /* shown; filled this many steps */
static int8_t bar_mark = (int8_t)NO_MARK;       /* the mark's step (NO_MARK: none) */

/* the row of the screen a step over the line is in; *upper: its upper half */
static uint8_t step_row(int8_t step, uint8_t *upper)
{
    uint8_t above = (uint8_t)(GAUGE_LINE + step);
    *upper = above & 1;
    return PIC_ROW + PIC_ROWS - 1 - (above >> 1);
}

/* the bar's character in a row of the screen */
static uint8_t bar_cell(uint8_t row)
{
    int8_t low = (int8_t)((PIC_ROW + PIC_ROWS - 1 - row) * 2) - GAUGE_LINE;
    if (low >= 0 && low + 1 < (int8_t)bar_fill)
        return H19_SOLID;
    if (low >= 0 && low < (int8_t)bar_fill)
        return G_UPPER | H19_REV;       /* the lower half */
    if (low < 0)
        return G_DASH;
    return low >= GAUGE_FULL ? G_CROSS : G_CHECK;
}

/* the mark at a step: the half of its row the step is (it falls a step
 * every other sixtieth: a whole row at a time would show half of that) */
static void mark_put(int8_t step)
{
    uint8_t row, upper;
    if (step == (int8_t)NO_MARK)
        return;
    row = step_row(step, &upper);
    h19_put(row, MARK_COL, upper ? G_UPPER : G_UPPER | H19_REV);
}

static void bar_show(void)
{
    uint8_t row, tenth, upper;
    for (row = PIC_ROW; row < PIC_ROW + PIC_ROWS; ++row) {
        h19_put(row, MARK_COL, H19_BLANK);
        h19_put(row, BAR_COL, bar_cell(row));
        h19_put(row, TICK_COL, H19_BLANK);
    }
    for (tenth = 0; tenth <= 10; ++tenth) {
        row = step_row((int8_t)h19_tick[tenth], &upper);
        h19_put(row, TICK_COL, tenth == 0 || tenth == 5 || tenth == 10 ? '<' : upper ? G_DASH : G_UNDER);
    }
    mark_put(bar_mark);
}

void pm_bar_off(void)
{
    uint8_t row;
    if (bar_on && !scr_up)
        for (row = PIC_ROW; row < PIC_ROW + PIC_ROWS; ++row)
            h19_fill(row, MARK_COL, 3, H19_BLANK);
    bar_on = 0;
    bar_fill = 0;
    bar_mark = (int8_t)NO_MARK;
}

/* The gauge filled level rows above the line (0-BAR_MAX, the game's
 * units); cursor: the falling mark's place in rows above the line
 * (negative under it; 0x80: none). Once it is up only the cells that
 * change are put. */
void pm_bar(uint8_t level, uint8_t cursor)
{
    int8_t mark = (int8_t)NO_MARK, rows = (int8_t)cursor;
    uint8_t fill, step, upper, was;
    if (level > BAR_MAX)
        level = BAR_MAX;
    fill = level / GAUGE_UNIT;
    if (cursor != NO_MARK && rows >= -BAR_LOW && rows <= (int8_t)BAR_MAX)
        mark = rows >= 0 ? rows / GAUGE_UNIT : -((GAUGE_UNIT - 1 - rows) / GAUGE_UNIT);
    if (!bar_on) {
        bar_on = 1;
        bar_fill = fill;
        bar_mark = mark;
        if (!scr_up)
            bar_show();
        return;
    }
    if (fill != bar_fill) {
        /* the rows between the old level and the new */
        was = bar_fill;
        bar_fill = fill;
        if (fill < was) {
            step = fill;
            fill = was;
            was = step;
        }
        if (!scr_up)
            for (step = was; step <= fill && step < GAUGE_TOP + 1; ++step)
                h19_put(step_row((int8_t)step, &upper), BAR_COL, bar_cell(step_row((int8_t)step, &upper)));
    }
    if (mark != bar_mark) {
        if (!scr_up) {
            if (bar_mark != (int8_t)NO_MARK)
                h19_put(step_row(bar_mark, &upper), MARK_COL, H19_BLANK);
            mark_put(mark);
        }
        bar_mark = mark;
    }
}

/* ---- the screen ---- */

/* a text screen takes the terminal (scr.c): nothing of ours is on it */
void view_off(void)
{
    scr_up = 1;
    ov_n = 0;
}

/* the picture and its words, where a screen of words was */
void view_show(void)
{
    uint8_t line, spot, wide;
    char *kept;
    if (!scr_up)
        return;
    scr_up = 0;
    h19_wipe();
    h19_clear();
    /* (the words a row at a time: a cell at a time was two thousand calls,
     * and an eighth of a second before the first byte went) */
    for (line = 0; line < H19_ROWS; ++line) {
        kept = words(line, &wide);
        for (spot = 0; spot < wide && kept[spot] == ' '; ++spot)
            ;
        if (spot < wide) {
            memcpy(h19_row[line], kept, wide);
            h19_touch(line);
        }
    }
    for (line = 0; line < vf_row && line < PIC_ROWS; ++line)
        show_row(line);
    ov_n = 0;
    ov_dirty = 1;
    if (bar_on)
        bar_show();
}

#ifdef TEST_SCENES
/* The rig's (tools/h89sim/refcheck.py): h89_show poked to a scene's number
 * shows that scene of the fixture alone, fed a frame's worth a pass as the
 * link feeds one, over whatever is there; h89_shown says when it is all in.
 * Its bytes to the terminal are then the server's count for it. */
uint8_t h89_show, h89_shown;
static uint16_t show_at;
#endif

/* once a pass, before the screen is sent (plat.c) */
void view_frame(void)
{
#ifdef TEST_SCENES
    uint16_t size;
    uint8_t part;
    if (h89_show != h89_shown && h89_show && h89_show <= FX_SCENES) {
        size = fx_lens[h89_show - 1];
        if (!show_at) {
            view_show();
            view_begin(h89_show);
        }
        part = size - show_at > 121 ? 121 : (uint8_t)(size - show_at);
        view_feed(fx_scenes[h89_show - 1] + show_at, part);
        show_at += part;
        if (show_at >= size) {
            show_at = 0;
            h89_shown = h89_show;
        }
        ov_dirty = 0;                   /* (the picture alone) */
        return;
    }
#endif
    if (ov_dirty && !scr_up)
        compose();
}
