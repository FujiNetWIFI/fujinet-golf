/*
 * view.c -- the picture and what moves over it, on the Atari.
 *
 * The picture is the server's SCENE (docs/PROTOCOL.md): a header, a table
 * of bands (which four classes the playfield's inks hold from a row down),
 * then rows of runs of ink numbers. It is decoded as its bytes come, so
 * the hole draws itself top to bottom; the bands become the display
 * list's interrupts and the colour tables dsp.s loads.
 *
 * Over the picture: players 0 and 1 side by side are the golfer, player 2
 * the swing bar, player 3 the pin. Their missiles are the ball's shadow
 * (1), the aim mark (2) and the ball (3), each in its player's colour.
 */
#include <string.h>
#include "atari.h"
#include "game.h"
#include "view.h"
#include "plat.h"

extern uint8_t dl_view[], bd_bk[], bd_p0[], bd_p1[], bd_p2[], zone_col[2];
extern uint8_t hud_bk, hud_c1, hud_c2, dsp_mode, dsp_dma;
void __fastcall__ dsp_stub(uint8_t band);       /* (dsp.s: a band's interrupt, its inks) */
void __fastcall__ dsp_swing(uint8_t band);
void __fastcall__ dsp_under(uint8_t band);
void __fastcall__ dsp_lit(uint8_t band);
void __fastcall__ dsp_last(uint8_t band);
void dsp_vwait(void);
extern uint8_t pm_x[8], pm_col[4], pm_size[4], pm_sizem;
extern uint8_t vw_row;
void vw_home(void);
void vw_clear(void);
void __fastcall__ vw_run(uint8_t ink, uint16_t n);
void __fastcall__ vw_rep(uint8_t n);
uint8_t hue(uint8_t c);
extern const uint8_t golfer_art[];

#define VIEW_DMA 0x3E           /* normal width, players and missiles, a line each */
#define MAX_BANDS 40
#define MISS ((uint8_t *)(PMG_ADDR + 0x300))
#define PLY(n) ((uint8_t *)(PMG_ADDR + 0x400 + (n) * 0x100))

/* a class's colour (an NTSC hue and brightness; hue() turns it for PAL) */
static const uint8_t class_col[N_CLASSES] = {
    0x98,       /* sky */
    0xC6,       /* rough */
    0xCA,       /* fairway */
    0xDC,       /* green */
    0xFC,       /* sand */
    0x84,       /* water */
    0xB4,       /* leaf */
    0xB2,       /* dark */
    0x24,       /* trunk */
    0x00,       /* cup */
};

uint8_t view_sv, view_whole;
uint8_t view_hdr[SCENE_HDR];

enum { V_IDLE, V_HDR, V_NB, V_BANDS, V_ROWS, V_LEN };
static uint8_t vs, got, nb, ink;
#pragma bss-name (push, "HIGH")
static uint8_t bands[MAX_BANDS * 5];
#pragma bss-name (pop)
static uint8_t band_n;

static uint8_t col(uint8_t c)
{
    return c < N_CLASSES ? hue(class_col[c]) : 0;
}

/* The picture draws itself as it comes. Rows not here yet would show their
 * band's background ink: so a band's inks stay black (its interrupt stores
 * 0s) until the rows reach it, and only the band being drawn shows a few
 * plain rows. */
#define DSP_BANDS 46
static uint8_t band_row[DSP_BANDS];
static uint8_t band_k, lit;

static void reveal(void)
{
    while (lit < band_k && band_row[lit] <= vw_row) {
        dsp_lit(lit);
        ++lit;
    }
}

/* the bar's colour from a row down: the overswing, the swing, under the line */
#define ROW_SWING (BAR_ZERO - BAR_G - 1)    /* (a row early: dsp.s writes it a line late) */
#define ROW_UNDER BAR_ZERO
#define COL_OVER  0x36
#define COL_SWING 0xBA
#define COL_UNDER 0x86

/* The display list and the bands' interrupts (dsp.s: a stub each, in the
 * order the display list meets them). The bar's two changes of colour are
 * bands of our own, each moved onto a band of the server's if one is a row
 * away (interrupts on lines in a row would run into each other). */
static void setup(void)
{
    static uint8_t ev[P_LINES];         /* a row's band: the server's (its number + 1), or 0x80 ours */
    uint8_t i, r, p = 0, k = 0, cur = 0;
    uint8_t zone[2];
    const uint8_t *b = bands;
    if (dsp_mode) {                     /* the picture's interrupts are running these: the */
        dsp_dma = 0;                    /* display off, and a blank passed, before one is rewritten */
        dsp_vwait();
    }
    memset(ev, 0, sizeof(ev));
    ev[0] = 1;
    for (i = 1, b += 5; i < band_n; ++i, b += 5)
        if (b[0] && b[0] < P_LINES)
            ev[b[0]] = i + 1;
    zone[0] = ROW_SWING;
    zone[1] = ROW_UNDER;
    for (i = 0; i < 2; ++i) {
        r = zone[i];
        if (ev[r - 1])
            --r;
        else if (!ev[r] && ev[r + 1])
            ++r;
        zone[i] = r;
        if (!ev[r])
            ev[r] = 0x80;
    }
    for (r = 0; r < P_LINES; ++r) {
        if (!ev[r])
            continue;
        if (ev[r] != 0x80)
            cur = ev[r] - 1;
        b = bands + cur * 5;
        /* the band is dark until the picture's rows reach it (reveal) */
        band_row[k] = r;
        bd_bk[k] = col(b[1]);
        bd_p0[k] = col(b[2]);
        bd_p1[k] = col(b[3]);
        bd_p2[k] = col(b[4]);
        dsp_stub(k);
        if (r == zone[0])
            dsp_swing(k);
        else if (r == zone[1])
            dsp_under(k);
        ev[r] = 0;
        if (r)
            ev[r - 1] = 0x80;           /* the interrupt is on the line before */
        ++k;
    }
    bd_bk[k] = hud_bk;                  /* after the picture: the words' colours */
    bd_p0[k] = 0;
    bd_p1[k] = hud_c1;
    bd_p2[k] = hud_c2;
    dsp_stub(k);
    dsp_last(k);
    pm_col[2] = hue(COL_OVER);          /* the bar's colour at the top; its zones' from their bands */
    zone_col[0] = hue(COL_SWING);
    zone_col[1] = hue(COL_UNDER);
    band_k = k;
    lit = 0;
    reveal();
    dl_view[p++] = 0x70;
    dl_view[p++] = 0x70;
    dl_view[p++] = 0x60;
    dl_view[p++] = 0xC2;                /* the top row of words; its DLI: band 0 */
    dl_view[p++] = (uint8_t)HUD_ADDR;
    dl_view[p++] = HUD_ADDR >> 8;
    for (r = 0; r < P_LINES; ++r) {
        if (r == 0) {
            dl_view[p++] = 0x4E | ev[r];
            dl_view[p++] = (uint8_t)PICT_ADDR;
            dl_view[p++] = PICT_ADDR >> 8;
        } else if (r == 102) {          /* the 4K boundary */
            dl_view[p++] = 0x4E | ev[r];
            dl_view[p++] = (uint8_t)PICT2_ADDR;
            dl_view[p++] = PICT2_ADDR >> 8;
        } else {
            dl_view[p++] = 0x0E | ev[r];
        }
    }
    dl_view[p++] = 0x80;                /* a blank line; its DLI: the words under */
    dl_view[p++] = 0x42;
    dl_view[p++] = (uint8_t)(HUD_ADDR + 40);
    dl_view[p++] = (HUD_ADDR + 40) >> 8;
    dl_view[p++] = 0x02;
    dl_view[p++] = 0x02;
    dl_view[p++] = 0x41;
    dl_view[p++] = (uint8_t)(uint16_t)dl_view;
    dl_view[p] = (uint16_t)dl_view >> 8;
    if (dsp_mode)
        dsp_dma = VIEW_DMA;
}

void view_init(void)
{
    hud_bk = hue(0x00);
    hud_c1 = 0x0E;
    hud_c2 = hue(0x92);
    band_n = 1;
    memset(bands, 0, 5);
    vw_clear();
    setup();
    pm_col[0] = pm_col[1] = 0x02;       /* the golfer, the shadow */
    /* (2: the bar and the aim mark: setup's, and the bar's zones') */
    pm_col[3] = 0x0E;                   /* the pin, the ball */
    pm_size[0] = pm_size[1] = pm_size[2] = pm_size[3] = 0;
}

/* a new scene begins: the screen goes dark until its bands are known */
void view_begin(uint8_t sv)
{
    view_sv = sv;
    view_whole = 0;
    vs = V_HDR;
    got = 0;
    if (dsp_mode)
        dsp_dma = 0;
    pm_wipe();
    vw_clear();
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
                vs = V_NB;
            }
            break;
        case V_NB:
            nb = c;
            band_n = c > MAX_BANDS ? MAX_BANDS : c;
            got = 0;
            vs = c ? V_BANDS : V_ROWS;
            break;
        case V_BANDS:
            if (got < MAX_BANDS * 5)
                bands[got] = c;
            ++got;
            if (got == (uint8_t)(nb * 5)) {
                setup();
                vs = V_ROWS;
            }
            break;
        case V_ROWS:
            if ((c & 0xF0) == ROW_REPEAT) {
                vw_rep((c & 15) + 1);
            } else if (c & 15) {
                vw_run(c >> 4, c & 15);
            } else {
                ink = c >> 4;
                vs = V_LEN;
                break;
            }
            goto rowend;
        case V_LEN:
            vw_run(ink, (uint16_t)c + 16);
            vs = V_ROWS;
        rowend:
            if (lit < band_k)
                reveal();
            if (vw_row >= P_LINES) {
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
    view_whole = 0;
    vs = V_IDLE;
    pm_wipe();
    vw_clear();
}

void view_show(void)
{
    dsp_dma = 0;
    frame_wait();
    dsp_mode = 1;
    dsp_dma = VIEW_DMA;
}

/* ---- the words over and under the picture ---- */
void hud_text(uint8_t row, uint8_t col_, const char *s)
{
    uint8_t *d = (uint8_t *)HUD_ADDR + row * 40 + col_;
    uint8_t *e = (uint8_t *)HUD_ADDR + (row + 1) * 40;
    uint8_t c;
    while ((c = (uint8_t)*s++) != 0 && d < e) {
        if (c >= 'a' && c <= 'z')
            c -= 32;
        *d++ = c < 32 ? c + 64 : c < 96 ? c - 32 : c;
    }
}

void hud_clear(uint8_t row)
{
    memset((uint8_t *)HUD_ADDR + row * 40, 0, 40);
}

/* ---- players and missiles ---- */
static uint8_t ball_y, ball_n, shad_y, aim_y, pin_y, pin_h, golf_y, golf_h;

void pm_wipe(void)
{
    memset(MISS, 0, 0x500);
    ball_n = 0;
    shad_y = aim_y = 0;
    pin_h = golf_h = 0;
    pm_bar_off();
}

/* the ball at x (pixels), y; size 0 hides it; sy 0xFF: no shadow */
void pm_ball(uint16_t x, uint8_t y, uint8_t size, uint8_t sy)
{
    uint8_t i, *m;
    for (i = 0, m = MISS + P_TOP + ball_y; i < ball_n; ++i)
        *m++ &= 0x3F;
    if (shad_y)
        MISS[shad_y] &= 0xF3;
    ball_n = 0;
    shad_y = 0;
    pm_x[7] = pm_x[5] = 48 + (uint8_t)x;
    /* two pixels wide; four when it is near */
    pm_sizem = (pm_sizem & 0x33) | (size > 2 ? 0x44 : 0);
    if (sy != 0xFF && sy < P_LINES) {
        shad_y = P_TOP + sy;
        MISS[shad_y] |= 0x0C;
    }
    if (!size || y >= P_LINES)
        return;
    if (size > 1 && y)
        --y;                            /* its foot stays on y */
    if (size > 2 && y)
        --y;
    ball_y = y;
    ball_n = size;
    for (i = 0, m = MISS + P_TOP + y; i < size; ++i)
        *m++ |= 0xC0;
}

/* the aim mark at xq (quarter pixels), on row; row 0xFF hides it */
void pm_aim(uint16_t xq, uint8_t row)
{
    uint8_t i;
    if (aim_y)
        for (i = 0; i < 5; ++i)
            MISS[aim_y + i] &= 0xCF;
    aim_y = 0;
    if (row == 0xFF)
        return;
    if (row < 5)
        row = 5;
    aim_y = P_TOP + row - 5;
    for (i = 0; i < 5; ++i)
        MISS[aim_y + i] |= 0x30;
    pm_x[6] = 48 + (uint8_t)(xq >> 2);
}

/* the pin: its foot at x, y; h rows tall (0: none) */
void pm_pin(uint16_t x, uint8_t y, uint8_t h)
{
    uint8_t i, flag, *p = PLY(3) + P_TOP;
    if (pin_h)
        memset(p + pin_y, 0, pin_h);
    pin_h = 0;
    if (!h || y >= P_LINES)
        return;
    if (h > y + 1)
        h = y + 1;
    pin_y = y + 1 - h;
    pin_h = h;
    flag = h / 3;
    if (flag < 2)
        flag = 2;
    if (flag > 10)
        flag = 10;
    for (i = 0; i < h; ++i)
        p[pin_y + i] = i < flag ? (h > 24 ? 0xFE : 0xF0) : 0x80;
    pm_x[3] = 48 + (uint8_t)x;
}

/* the golfer: pose 0xFF hides him. He stands left of the ball at bx, by. */
void pm_golfer(uint8_t pose, uint16_t bx, uint8_t by)
{
    uint8_t i, *a = PLY(0) + P_TOP, *b = PLY(1) + P_TOP;
    const uint8_t *art;
    uint8_t y = by + 3 >= GOLFER_H ? by + 3 - GOLFER_H : 0;
    /* (a pose drawn over the last where he stands: no blank moment between) */
    if (golf_h && (pose == 0xFF || y != golf_y)) {
        memset(a + golf_y, 0, golf_h);
        memset(b + golf_y, 0, golf_h);
    }
    golf_h = 0;
    if (pose == 0xFF)
        return;
    golf_h = GOLFER_H;
    golf_y = y;
    art = golfer_art + (uint16_t)pose * (GOLFER_H * 2);
    for (i = 0; i < GOLFER_H; ++i) {
        a[golf_y + i] = *art++;
        b[golf_y + i] = *art++;
    }
    pm_x[0] = 48 + (uint8_t)bx - 15;
    pm_x[1] = pm_x[0] + 8;
}

/* ---- the swing gauge (player 2) ---- */
static uint8_t bar_on, bar_fill, bar_cur;

/* the gauge's rows at 10%, 20% ... 90%: 90 times the square root */
static const uint8_t ticks[9] = { 28, 40, 49, 57, 64, 70, 75, 80, 85 };

/* what the gauge shows h rows above the line (below it: h negative) with
 * nothing in it: its two rails, a line at each tick, a thick one at 50%
 * and at 100%, and the line itself */
static uint8_t bar_row(int8_t h)
{
    uint8_t i;
    if (h == 0 || h == BAR_G || h == BAR_G + 1 || h == 64 || h == 63)
        return 0xFF;
    if (h > BAR_G || h < 0)             /* the zones over and under: a hatch of their colour */
        return (h & 1) ? 0xD5 : 0xAB;
    if (h > 0)
        for (i = 0; i < 9; ++i)
            if (ticks[i] == h)
                return 0xBD;
    return 0x81;
}

void pm_bar_off(void)
{
    memset(PLY(2) + P_TOP, 0, P_LINES);
    bar_on = 0;
}

/* The gauge filled level rows above the line (0-BAR_MAX); cursor: the
 * falling mark's place in rows above the line (negative under it; 0x80:
 * none). */
void pm_bar(uint8_t level, uint8_t cursor)
{
    uint8_t *p = PLY(2) + P_TOP + BAR_ZERO;
    int8_t h, c = (int8_t)cursor;
    if (!bar_on) {
        for (h = -BAR_LOW; h <= BAR_MAX; ++h)
            p[-h] = bar_row(h);
        bar_on = 1;
        bar_fill = 0;
        bar_cur = 0x80;
        pm_x[2] = 50;
    }
    if (level > BAR_MAX)
        level = BAR_MAX;
    /* the fill is solid; a tick in it shows as a gap */
    while (bar_fill < level) {
        ++bar_fill;
        p[-(int8_t)bar_fill] = bar_row(bar_fill) == 0x81 ? 0xFF : 0x81;
    }
    while (bar_fill > level) {
        p[-(int8_t)bar_fill] = bar_row(bar_fill);
        --bar_fill;
    }
    if (bar_cur != 0x80) {              /* the old mark's row as it was */
        h = (int8_t)bar_cur;
        p[-h] = h > 0 && (uint8_t)h <= bar_fill ? (bar_row(h) == 0x81 ? 0xFF : 0x81) : bar_row(h);
    }
    bar_cur = 0x80;
    if (cursor != 0x80 && c >= -BAR_LOW && c <= BAR_MAX) {
        bar_cur = cursor;
        p[-c] = c > 0 && (uint8_t)c <= bar_fill ? 0x81 : 0xFF;  /* a gap in the fill, a line under it */
    }
}
