/*
 * a78test.c -- a TEST=1 build's own hook for the rig (tools/a78sim): while
 * test.c waits, the rig sets test_go and finds it 0 again when it is done.
 *
 *   1  a scene begins: the first test_len bytes of it, in script[], are
 *      decoded, in pieces of any size
 *   5  ...test_len more: test_took frames in all
 *   2  what is on the picture becomes test_at
 *   3  the words round the picture (server/cmd/a78gen's, for a whole
 *      screen's check)
 *   4  a screen of words over the picture, and the picture back
 */
#ifdef TEST_SCENES
#include <string.h>
#include "a78.h"
#include "game.h"
#include "scr.h"
#include "plat.h"
#include "input.h"

volatile uint8_t test_go;
uint8_t test_took;
uint16_t test_len;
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
    uint8_t spare;
} test_at;

static void settle(void)
{
    frame_wait();
    while (flip_req)
        ;
    frame_wait();
}

static void scene(uint8_t first)
{
    const uint8_t *from = script;
    uint16_t left = test_len;
    uint8_t count, start;
    if (first) {
        test_took = 0;
        view_show();
        view_begin(1);
    }
    start = vbi_count;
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
    test_took += (uint8_t)(vbi_count - start);
    settle();
}

static void things(void)
{
    st[O_SUBJECT] = test_at.seat;
    pm_golfer(test_at.pose, test_at.man_x, test_at.man_y);
    pm_aim(test_at.aim_x, test_at.aim_row);
    pm_pin(test_at.pin_x, test_at.pin_y, test_at.pin_h);
    pm_ball(test_at.ball_x, test_at.ball_y, test_at.size, test_at.shade);
    if (test_at.level == 0xFF)
        pm_bar_off();
    else
        pm_bar(test_at.level, test_at.mark);
    settle();
}

static void words(void)
{
    static const char *const text[] = {
        " HOLE 1  PAR 4  372 YDS    WIND 8 \x1C\x1F", " YOUR SHOT 1", " 372 YARDS  TEE",
        " CLUB DRIVER  230 YARDS", " THE GREEN FALLS \x1F\x1F 2.5",
        " SOMEONE: IN THE WATER, 121 YARDS", TXT_AIM,
    };
    uint8_t row;
    for (row = 0; row <= HUD_ROWS; ++row) {
        hud_clear(row);
        hud_text(row, 0, text[row]);
    }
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
    for (row = 0; row < 30; ++row)
        frame_wait();
    view_show();
}

uint8_t test_tour(void)
{
    if (!test_go)
        return 0;
    switch (test_go) {
    case 1:
    case 5:
        scene(test_go == 1);
        break;
    case 2:
        things();
        break;
    case 3:
        words();
        break;
    case 4:
        screens();
        break;
    }
    test_go = 0;
    return 0;
}
#endif
