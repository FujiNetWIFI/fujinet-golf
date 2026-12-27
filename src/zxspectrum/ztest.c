/*
 * ztest.c -- a TEST=1 build's own hook for the rig (tools/zxgo): while
 * test.c waits, the rig sets ztest_go and finds it 0 again when it is done.
 *
 *   1  the scene of ztest_len bytes in the card's RAM page ZTEST_PAGE is
 *      decoded, in pieces of any size: ztest_took frames
 *   2  what is on the picture becomes ztest_at (the layout of zxview.c's
 *      zt_said); ztest_way 1: said in the other order
 *   3  a screen of words over the picture, and the picture back
 */
#ifdef TEST_SCENES
#include <string.h>
#include <arch/z80.h>
#include "game.h"
#include "scr.h"
#include "view.h"
#include "plat.h"
#include "zx.h"

#define ZTEST_PAGE 0xD0
#define ZX_PORT_PAGE_A 0x283B           /* the page in the window's slot 1 */

volatile uint8_t ztest_go;
uint8_t ztest_way, ztest_took;
uint16_t ztest_len;
struct {
    uint16_t pin_x;
    uint8_t pin_y, pin_h;
    uint16_t aim_x;
    uint8_t aim_row;
    uint8_t pose, seat;
    uint16_t man_x;
    uint8_t man_y;
    uint16_t ball_x;
    uint8_t ball_y, size, shade;
    uint8_t level, mark;
} ztest_at;

static void scene(void)
{
    const uint8_t *from = (const uint8_t *)0x1000;
    uint16_t left = ztest_len;
    uint8_t count, start;
    z80_outp(ZX_PORT_PAGE_A, ZTEST_PAGE);
    view_show();
    start = vbi_count;
    view_begin(1);
    while (left) {
        count = plat_rand();
        if (!count)
            count = 1;
        if (count > left)
            count = (uint8_t)left;
        view_feed(from, count);
        from += count;
        left -= count;
    }
    ztest_took = vbi_count - start;
}

static void gauge(void)
{
    if (ztest_at.level == 0xFF)
        pm_bar_off();
    else
        pm_bar(ztest_at.level, ztest_at.mark);
}

static void things(void)
{
    st[O_SUBJECT] = ztest_at.seat;
    if (ztest_way) {
        gauge();
        pm_ball(ztest_at.ball_x, ztest_at.ball_y, ztest_at.size, ztest_at.shade);
    }
    pm_golfer(ztest_at.pose, ztest_at.man_x, ztest_at.man_y);
    pm_aim(ztest_at.aim_x, ztest_at.aim_row);
    pm_pin(ztest_at.pin_x, ztest_at.pin_y, ztest_at.pin_h);
    if (!ztest_way) {
        pm_ball(ztest_at.ball_x, ztest_at.ball_y, ztest_at.size, ztest_at.shade);
        gauge();
    }
    zt_flush();
}

static void screens(void)
{
    uint8_t row;
    scr_begin();
    for (row = 0; row < SCR_ROWS; ++row) {
        scr_row(row, row % (PAL_SEAT + SEATS));
        scr_text(row, row & 7, "A SCREEN OF WORDS 0123456789");
    }
    scr_show();
    view_show();
}

uint8_t test_tour(void)
{
    if (!ztest_go)
        return 0;                       /* (nothing cleared that the rig sets just now) */
    switch (ztest_go) {
    case 1:
        scene();
        break;
    case 2:
        things();
        break;
    case 3:
        screens();
        break;
    }
    ztest_go = 0;
    return 0;
}

/* The appkeys are not in a test build: it is out of room with them, and the
 * rig never reads one (tools/zx/build.mk). */
char my_name[NAME_LEN + 1];
char srv_host[61];
uint16_t srv_port;
char srv_table[ROOM_LEN + 1];

void appkey_load(void) {}
void appkey_save_name(void) {}
void appkey_save_room(void) {}
void appkey_clear_room(void) {}
#endif
