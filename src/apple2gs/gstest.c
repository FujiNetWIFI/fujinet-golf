/*
 * gstest.c -- the IIgs's part of a test build (src/test.c): while it waits
 * for a scene, the rig may ask for one thing at a time here, and hold the
 * screen's memory to the server's model after each (server/cmd/gscheck
 * writes what to ask and checks what came). Nothing of it is in the game.
 *
 * gt[0]: 1 the fixture's scene gt[1], fed gt[2] bytes at a time; 2 what
 * moves, where gt[1..] says; 3 the text screen, its letters and rows made
 * from gt[1]; 4 a change of a few of its cells, and of the words; 5 the
 * picture back; 6 the title. It is 0 again when that is on the screen.
 */
#ifdef TEST_SCENES
#include <string.h>
#include "game.h"
#include "plat.h"
#include "scr.h"
#include "a2.h"
#include "gs.h"

uint8_t gt[24];
uint8_t gt_up;                  /* $5A: the program is here and waits */
extern const unsigned char *const *const fx_all;        /* test.c: the fixture's scenes */
extern const unsigned int *const fx_long;

static uint8_t mill;
static uint8_t next(void)
{
    mill = mill * 5 + 77;
    return mill >> 2 ^ mill;
}

void net_again(void)            /* (no link in a test build: src/net.c's TEST_NO_NET) */
{
}

static char line[SCR_COLS + 1];
static void letters(uint8_t n)
{
    uint8_t i, c;
    for (i = 0; i < n; ++i) {
        c = next() & 127;
        line[i] = c < 0x1C ? ' ' : c;
    }
    line[n] = 0;
}

#define W(at) (gt[at] | (uint16_t)gt[(at) + 1] << 8)

uint8_t test_tour(void)
{
    uint8_t i, n;
    uint16_t left;
    const uint8_t *p;
    switch (gt[0]) {
    case 0:
        gt_up = 0x5A;
        return 0;
    case 1:
        p = fx_all[gt[1]];
        left = fx_long[gt[1]];
        view_show();
        view_begin(gt[1]);
        while (left) {
            n = left > gt[2] ? gt[2] : (uint8_t)left;
            view_feed(p, n);
            p += n;
            left -= n;
        }
        break;
    case 2:
        pm_pin(W(1), gt[3], gt[4]);
        pm_ball(W(5), gt[7], gt[8], gt[9]);
        pm_aim(W(10), gt[12]);
        pm_golfer(gt[13], W(14), gt[16]);
        if (gt[17])
            pm_bar(gt[18], gt[19]);
        else
            pm_bar_off();
        ov_flush();
        break;
    case 3:
        mill = gt[1];
        scr_begin();
        for (i = 0; i < SCR_ROWS; ++i) {
            scr_row(i, next() % (PAL_SEAT + 8));
            letters(next() % (SCR_COLS + 1));
            scr_text(i, next() & 7, line);
        }
        scr_show();
        break;
    case 4:
        mill = gt[1];
        for (i = 0; i < 6; ++i) {
            letters(next() & 15);
            scr_text(next() % SCR_ROWS, next() % SCR_COLS, line);
            scr_row(next() % SCR_ROWS, next() % (PAL_SEAT + 8));
            scr_inverse(next() % SCR_ROWS, next() % SCR_COLS, next() & 3);
            letters(next() & 31);
            hud_text(i & 3, next() % SCR_COLS, line);
        }
        scr_clear_row(next() % SCR_ROWS);
        scr_scroll(next() % 12, next() % 12, next() & 1);
        scr_flush();
        break;
    case 5:
        view_show();
        ov_flush();
        break;
    case 6:
        title();
        break;
    }
    gt[0] = 0;
    return 0;
}
#endif
