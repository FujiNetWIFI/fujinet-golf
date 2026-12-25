/*
 * smstest.c -- a TEST=1 build's own hook for the rig (tools/smssim): while
 * test.c waits, the rig sets test_go and finds it 0 again when it is done.
 *
 *   1  the scene of test_len bytes in test_buf is decoded, in pieces of any
 *      size: test_took frames
 *   2  what is on the picture becomes test_at
 *   3  the words under the picture (server/cmd/smsgen's, for a whole
 *      screen's check)
 *   5  the picture is stale (view_blank)
 *   4  a screen of words over the picture, and the picture back
 */
#ifdef TEST_SCENES
#include <string.h>
#include "sms.h"
#include "sound.h"
#include "game.h"
#include "scr.h"
#include "plat.h"

#define test_buf ((uint8_t *)0x8C00)    /* (the cartridge's RAM, past scr.c's) */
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

static void scene(void)
{
    const uint8_t *from = test_buf;
    uint16_t left = test_len;
    uint8_t count, start;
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
    pm_wipe();
    frame_wait();
    while (flip_req)
        ;
    frame_wait();
    test_took = vbi_count - start;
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
}

static void words(void)
{
    static const char *const text[] = {
        " HOLE 1 PAR 4 372 YD  WIND 8\x1C\x1F ", " YOUR SHOT 1", " 372 YARDS  TEE",
        " CLUB DRIVER  230 YARDS", " THE GREEN FALLS \x1F\x1F 2.5",
        " SOMEONE: IN THE WATER, 121 YARDS", " \x1E\x1F AIM  \x1C\x1D CLUB  1:HIT  2:MAP",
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
        scr_text(row, row & 7, "A SCREEN OF WORDS 012345");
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
        scene();
        break;
    case 2:
        things();
        break;
    case 3:
        words();
        break;
    case 5:
        view_blank();
        break;
    case 4:
        screens();
        break;
    case 6:                     /* a cue: the id, how hard */
        snd_cue((uint8_t)test_len, (uint8_t)(test_len >> 8));
        break;
    }
    test_go = 0;
    return 0;
}
#endif
