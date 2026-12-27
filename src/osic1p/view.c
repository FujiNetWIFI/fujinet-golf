/*
 * view.c -- the picture and what moves over it, on the Challenger 1P
 * (view.h).
 *
 * The picture is the server's SCENE in its card family (docs/PROTOCOL.md):
 * a header, the patterns, then runs of cells, each a class or a pattern of
 * one class on another. A cell is a character of the screen, two pixels by
 * two on the 24x24 screen and a column of eight on the 48x12. vfeed.s
 * decodes the runs straight to the screen, and into pic_g and pic_h, the
 * picture as it came: a text screen (the scorecard) is drawn over it.
 *
 * What moves is characters in the picture's cells: the pin, the golfer, the
 * aim mark, the ball, in that order, then the swing gauge in the two
 * columns at the left. Nothing is kept of what they cover: show() works a
 * cell out from the picture and where they all are, so moving a thing is
 * showing the cells it leaves and those it comes to. A thing takes the hue
 * of the cell it is in, bright on a dim one and dim on a bright one; with
 * no 630 the golfer is black on a white cell. The server's internal/osi
 * draws the same, and tools/osirig/refcheck.py holds the two together.
 */
#include <string.h>
#include "game.h"
#include "osi.h"

#define HUD_LINES (OSI_ROWS - PIC_ROWS)     /* the row over the picture, those under */
#define NO_MARK 0x80

uint8_t view_sv, view_whole;
uint8_t view_hdr[SCENE_HDR];

uint8_t pic_g[PIC_ROWS * OSI_COLS];
#pragma bss-name (push, "LOWBSS")       /* (below the program: golf.cfg) */
uint8_t pic_h[PIC_ROWS * OSI_COLS];
#pragma bss-name (pop)
static char words[HUD_LINES][OSI_COLS];

/* the scene coming in (vfeed.s): how much of its header, its patterns (a
 * cell's pixels, the top left the high bit), the run being read, the cell
 * it has come to, and which tables: the look's and the kind of scene's */
static uint8_t got, pat_rows, idle;
uint8_t vf_pats, vf_pat[VIEW_P3];
uint8_t vf_run[3], vf_got, vf_row, vf_col, vf_set, vf_n;
const uint8_t *vf_ptr;
void view_runs(void);
void view_blit(void);

/* gen/osic1p (server/cmd/osigen) */
extern const uint8_t ot_most[], ot_man[], ot_neg[];
extern const int8_t ot_eighth[];

/* where each thing is; its cells */
static uint8_t pin_on, pin_col, pin_top, pin_low;
static uint8_t man_pose = 0xFF;             /* (0xFF: he isn't there) */
static int8_t man_row, man_col;
static uint8_t aim_on, aim_row, aim_col;
static uint8_t ball_chr, ball_row, ball_col;    /* (character 0: none) */
static uint8_t bar_on;

static const uint8_t bits[8] = { 1, 2, 4, 8, 16, 32, 64, 128 };
#define MOST(chr) (ot_most[(chr) >> 3] & bits[(chr) & 7])

/* ---- a cell ---- */

static uint8_t now_chr, now_hue;            /* the cell being worked out */

/* a thing's character over it, in its own hue */
static void __fastcall__ over(uint8_t chr)
{
    if (osi_color && MOST(now_chr))
        now_hue ^= HUE_INVERT;
    now_chr = chr;
}

/* the picture's cell at row, col as it is now: on the screen */
static void show(uint8_t row, uint8_t col)
{
    static uint16_t spot;
    static uint8_t idx, chr;
    uint8_t *cell;
    if (row >= PIC_ROWS || col >= OSI_COLS || scr_up || (bar_on && col < 2))
        return;
    spot = (uint16_t)row * OSI_COLS + col;
    now_chr = pic_g[spot];
    now_hue = pic_h[spot];
    if (pin_on) {
        if (col == pin_col) {
            if (row >= pin_top && row <= pin_low)
                over(0x8B);
        } else if (row == pin_top && col == pin_col + 1) {
            now_chr = 0x9B;
            now_hue = osi_color ? HUE_RED : HUE_PLAIN;
        }
    }
    if (man_pose != 0xFF) {
        idx = row - man_row;
        chr = col - man_col;
        if (idx < MAN_ROWS && chr < MAN_COLS) {
            idx = idx * MAN_COLS + chr + man_pose * (MAN_ROWS * MAN_COLS);
            chr = ot_man[idx];
            if (chr) {
                if (!osi_color && now_chr == G_FULL)
                    chr = ot_neg[idx];
                over(chr);
            }
        }
    }
    if (aim_on && row == aim_row && col == aim_col)
        over(0x14);
    if (ball_chr && row == ball_row && col == ball_col) {
        now_chr = ball_chr;
        now_hue = HUE_PLAIN;
    }
    cell = OSI_VRAM + VFIRST + PIC_ROW * VSTRIDE + (uint16_t)row * VSTRIDE + col;
    *cell = now_chr;
    if (osi_color)
        cell[HUES] = now_hue;
}

static void show_man(void)
{
    static uint8_t row, col;
    for (row = 0; row < MAN_ROWS; ++row)
        for (col = 0; col < MAN_COLS; ++col)
            show(man_row + row, man_col + col);
}

static void show_pin(void)
{
    static uint8_t row;
    for (row = pin_top; row <= pin_low; ++row)
        show(row, pin_col);
    show(pin_top, pin_col + 1);
}

/* ---- the scene ---- */

void view_init(void)
{
    memset(pic_g, ' ', sizeof(pic_g));
    memset(words, ' ', sizeof(words));
}

void view_begin(uint8_t scene)
{
    pm_wipe();
    view_sv = scene;
    view_whole = 0;
    idle = 0;
    got = 0;
    vf_pats = 0xFF;                     /* (not read yet) */
    pat_rows = 0;
    vf_got = vf_row = vf_col = 0;
}

void view_feed(const uint8_t *data, uint8_t count)
{
    static uint8_t idx;
    kb_tick();                          /* (a picture's frames are long work) */
    if (idle)
        return;
    while (count && got < SCENE_HDR) {
        view_hdr[got] = *data++;
        --count;
        ++got;
    }
    if (got < SCENE_HDR)
        return;
    if (vf_pats == 0xFF) {
        if (!count)
            return;
        vf_pats = *data++;
        --count;
        if (vf_pats > VIEW_P3)
            vf_pats = VIEW_P3;
        vf_set = view_hdr[SN_KIND] <= SK_MAP ? view_hdr[SN_KIND] : SK_VIEW;
        if (!osi_color)
            vf_set += 3;
        idx = 0;
    }
    while (count && idx < vf_pats) {    /* a pattern's rows: their pixels in the top bits */
#if CELL_W == 1
        vf_pat[idx] = vf_pat[idx] << 1 | (*data >> 7);
#else
        vf_pat[idx] = (vf_pat[idx] & 3) << 2 | (*data >> 6);
#endif
        ++data;
        --count;
        if (++pat_rows == CELL_H) {
            pat_rows = 0;
            ++idx;
        }
    }
    vf_ptr = data;
    vf_n = count;
    view_runs();
}

/* the picture is stale (a new hole): nothing shows till the next comes */
void view_blank(void)
{
    pm_wipe();
    view_whole = 0;
    idle = 1;                           /* (what is left of an old scene isn't wanted) */
    memset(pic_g, ' ', sizeof(pic_g));
    memset(pic_h, HUE_PLAIN, sizeof(pic_h));
    if (!scr_up)
        view_blit();
}

/* ---- the words round it ---- */

static uint8_t *line_at(uint8_t row)
{
    if (row)
        row += PIC_ROWS;
    return OSI_VRAM + VFIRST + (uint16_t)row * VSTRIDE;
}

static void show_line(uint8_t row)
{
    uint8_t *cell = line_at(row);
    memcpy(cell, words[row], OSI_COLS);
    if (osi_color)
        memset(cell + HUES, row ? HUE_PLAIN : HUE_CYAN | HUE_INVERT, OSI_COLS);
}

void hud_text(uint8_t row, uint8_t col, const char *text)
{
    char *kept;
    uint8_t *cell;
    if (row >= HUD_LINES)
        return;
    kb_scan();                          /* (a tap while the words are made counts) */
    kept = words[row];
    cell = line_at(row);
    for (; *text && col < OSI_COLS; ++text, ++col) {
        kept[col] = *text;
        if (!scr_up)
            cell[col] = *text;
    }
}

void hud_clear(uint8_t row)
{
    if (row >= HUD_LINES)
        return;
    memset(words[row], ' ', OSI_COLS);
    if (!scr_up)
        show_line(row);
}

/* the picture and its words, where a text screen was */
void view_show(void)
{
    static uint8_t row;
    if (scr_up) {
        scr_up = 0;
        osi_clear();
        for (row = 0; row < HUD_LINES; ++row)
            show_line(row);
    }
    view_blit();
    bar_on = 0;                         /* (a gauge isn't up when a text screen comes) */
    if (pin_on)
        show_pin();
    if (man_pose != 0xFF)
        show_man();
    if (aim_on)
        show(aim_row, aim_col);
    if (ball_chr)
        show(ball_row, ball_col);
}

/* ---- what moves ---- */

/* nothing stands on the picture (a new scene is coming) */
void pm_wipe(void)
{
    pm_bar_off();
    pm_golfer(0xFF, 0, 0);
    pm_pin(0, 0, 0);
    pm_aim(0, 0xFF);
    pm_ball(0, 0, 0, 0);
}

/* The ball at x (pixels), y; size 0 hides it. Near (size 2 or more) it is a
 * disc, far the part of its cell it is in. It has no shadow here. */
void pm_ball(uint16_t xpos, uint8_t ypos, uint8_t size, uint8_t shadow)
{
    static uint8_t chr, row, col, was_row, was_col, was_chr;
    (void)shadow;
    chr = 0;
    if (size && xpos < VIEW_W && ypos < VIEW_H) {
#if CELL_W == 1
        static const uint8_t part[2] = { 0xAC, 0xAB };
        col = (uint8_t)xpos;
        row = ypos >> 3;
        chr = size >= 2 ? 0xAB : part[(ypos & 4) != 0];
#else
        static const uint8_t part[4] = { 0xA8, 0xA6, 0xA7, 0xA5 };
        col = (uint8_t)xpos >> 1;
        row = ypos >> 1;
        chr = size >= 2 ? 0xE8 : part[(ypos & 1) << 1 | (uint8_t)xpos & 1];
#endif
    }
    if (chr == ball_chr && (!chr || (row == ball_row && col == ball_col)))
        return;
    was_chr = ball_chr;
    was_row = ball_row;
    was_col = ball_col;
    ball_chr = chr;
    ball_row = row;
    ball_col = col;
    if (was_chr && (!chr || was_row != row || was_col != col))
        show(was_row, was_col);
    if (chr)
        show(row, col);
}

/* the aim mark at xq (quarter pixels), an arrow down over row; row 0xFF
 * hides it */
void pm_aim(uint16_t quarters, uint8_t row)
{
    static uint8_t shown, col, was_on, was_row, was_col;
    shown = row < VIEW_H;
#if CELL_W == 1
    col = (uint8_t)(quarters >> 2);
    row >>= 3;
#else
    col = (uint8_t)(quarters >> 3);
    row >>= 1;
#endif
    if (row)
        --row;
    if (shown == aim_on && (!shown || (row == aim_row && col == aim_col)))
        return;
    was_on = aim_on;
    was_row = aim_row;
    was_col = aim_col;
    aim_on = shown;
    aim_row = row;
    aim_col = col;
    if (was_on)
        show(was_row, was_col);
    if (shown)
        show(row, col);
}

/* the pin: its foot at x, y; tall pixels high (0: none) */
void pm_pin(uint16_t xpos, uint8_t ypos, uint8_t tall)
{
    if (pin_on) {
        pin_on = 0;
        show_pin();
    }
    if (!tall || xpos >= VIEW_W || ypos >= VIEW_H)
        return;
    pin_col = (uint8_t)xpos / CELL_W;
    pin_low = ypos / CELL_H;
    pin_top = tall > ypos ? 0 : (uint8_t)(ypos + 1 - tall) / CELL_H;
    if (pin_top == pin_low && pin_top)
        --pin_top;
    pin_on = 1;
    show_pin();
}

/* The golfer: pose 0xFF hides him. He stands left of the ball at x, y: the
 * ball is the cell after his box, on its last row. */
void pm_golfer(uint8_t pose, uint16_t ballx, uint8_t bally)
{
    static int8_t row, col;
    if (pose > 4 || ballx >= VIEW_W || bally >= VIEW_H)
        pose = 0xFF;
    row = (int8_t)(bally / CELL_H) - (MAN_ROWS - 1);
    col = (int8_t)((uint8_t)ballx / CELL_W) - MAN_COLS;
    if (pose == man_pose && (pose == 0xFF || (row == man_row && col == man_col)))
        return;
    if (man_pose != 0xFF && (pose == 0xFF || row != man_row || col != man_col)) {
        man_pose = 0xFF;
        show_man();
    }
    man_pose = pose;
    if (pose == 0xFF)
        return;
    man_row = row;
    man_col = col;
    show_man();
}

/* ---- the swing gauge ----
 * Two columns at the picture's left: the bar, and the ticks (the line, half
 * its height, 100%) with the falling mark. The ROM fills a character by
 * eighths, so the bar and the mark move in eighths of a row (ot_eighth). */

static uint8_t bar_fill;                /* eighths over the line */
static int8_t bar_mark;                 /* ...of the mark, NO_BAR none */
#define NO_BAR 127
static const uint8_t from_low[9] = { ' ', 0x80, 0x90, 0x96, 0x9A, 0x9E, 0x9F, 0xA0, 0xA1 };

/* the gauge's row, -GAUGE_LOW to GAUGE_TALL (over the line, up), on the screen */
static uint8_t *bar_cell(int8_t row)
{
    return OSI_VRAM + VFIRST + (uint16_t)(PIC_ROW + GAUGE_BASE - 1 - row) * VSTRIDE;
}

static void bar_row(int8_t row)
{
    static int8_t full;
    uint8_t *cell = bar_cell(row);
    full = 0;
    if (row >= 0) {
        full = (int8_t)bar_fill - row * 8;
        if (full < 0)
            full = 0;
        else if (full > 8)
            full = 8;
    }
    cell[0] = !osi_color && !full ? G_CHECK : from_low[full];
    if (osi_color)
        cell[HUES] = row < 0 ? HUE_YELLOW : row >= GAUGE_TALL ? HUE_RED : HUE_GREEN;
}

/* the ticks' column in a row: the mark, a tick or nothing */
static void bar_tick(int8_t row)
{
    uint8_t *cell = bar_cell(row);
    if (bar_mark != NO_BAR && bar_mark >> 3 == row)
        cell[1] = 0x80 + (bar_mark & 7);
    else
        cell[1] = !row || row == GAUGE_TALL / 2 || row == GAUGE_TALL ? 0x80 : ' ';
    if (osi_color)
        cell[1 + HUES] = HUE_PLAIN;
}

/* The gauge filled level rows above the line (0-BAR_MAX, the game's units);
 * cursor: the falling mark's place in rows above the line (negative under
 * it; 0x80: none). Once it is up only the cells that change are put. */
void pm_bar(uint8_t level, uint8_t cursor)
{
    static uint8_t fill;
    static int8_t mark, row, last;
    if (level > BAR_MAX)
        level = BAR_MAX;
    fill = (uint8_t)ot_eighth[BAR_LOW + level];
    mark = NO_BAR;
    if (cursor != NO_MARK) {
        cursor += BAR_LOW;
        mark = ot_eighth[cursor > BAR_LOW + BAR_MAX ? 0 : cursor];
    }
    if (!bar_on) {
        bar_on = 1;
        bar_fill = fill;
        bar_mark = mark;
        if (scr_up)
            return;
        for (row = -GAUGE_LOW; row <= GAUGE_TALL; ++row) {
            bar_row(row);
            bar_tick(row);
        }
        return;
    }
    if (fill != bar_fill) {
        row = (int8_t)((fill < bar_fill ? fill : bar_fill) >> 3);
        last = (int8_t)((fill < bar_fill ? bar_fill : fill) >> 3);
        bar_fill = fill;
        for (; row <= last && row <= GAUGE_TALL; ++row)
            bar_row(row);
    }
    if (mark != bar_mark) {
        last = bar_mark;
        bar_mark = mark;
        if (last != NO_BAR && last >> 3 != mark >> 3)
            bar_tick(last >> 3);
        if (mark != NO_BAR)
            bar_tick(mark >> 3);
    }
}

void pm_bar_off(void)
{
    static uint8_t row;
    if (!bar_on)
        return;
    bar_on = 0;
    for (row = 0; row < PIC_ROWS; ++row) {
        show(row, 0);
        show(row, 1);
    }
}
