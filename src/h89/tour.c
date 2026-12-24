/*
 * tour.c -- the test disk's tour (a build with TEST set to 1), for a person at a
 * real H89: each of the fixture's pictures in turn, with the bytes the
 * terminal was sent for it and the time it took, then the swing gauge up
 * and down. A rig pokes test_scene and never sees it; a person presses T
 * at the first screen (src/test.c asks test_tour each pass while it waits).
 *
 * What it says is what tools/h89sim/refcheck.py counts in the emulator
 * (the same pictures, the same bytes), so a real terminal's times can be
 * set beside the rig's: the bytes should be the same, the seconds are the
 * machine's own.
 */
#include "game.h"
#include "plat.h"
#include "input.h"
#include "view.h"
#include "scr.h"
#include "h19.h"
#include "h89.h"

#ifdef TEST_SCENES
extern uint8_t h89_show, h89_shown;     /* (view.c: a fixture scene shown alone) */
#define TOUR_SCENES 4                   /* the fixture's: a tee, a fairway, a green, a map */

static char said[64];

/* the next key */
static void key_wait(void)
{
    do
        tick();
    while (!ev_btn && ev_key == KEY_NONE);
}

/* "WHAT: n BYTES IN s.ss SECONDS" on the row under the picture (no time
 * for what was not timed: jiffies 0) */
static void say(const char *what, uint16_t sent, uint16_t jiffies)
{
    char *end = add(said, what);
    uint16_t hundredths = jiffies * 5 / 3;
    end = numstr(end, sent);
    end = add(end, " BYTES");
    if (jiffies) {
        end = add(end, " IN ");
        end = numstr(end, hundredths / 100);
        *end++ = '.';
        *end++ = '0' + (uint8_t)(hundredths % 100 / 10);
        *end++ = '0' + (uint8_t)(hundredths % 10);
        end = add(end, " SECONDS");
    }
    add(end, ".  SPACE: ON");
    hud_clear(H19_MSG);
    hud_text(H19_MSG, 1, said);
}

uint8_t test_tour(void)
{
    static uint8_t asked;
    uint8_t num, level;
    uint16_t from, sent, took;

    if (!asked) {
        asked = 1;
        h19_text(8, 10, "FUJINET GOLF: THE TEST DISK", 0);
        h19_text(10, 10, h19_fast ? "THE LINE: 19200 BAUD, SET BY THE GAME"
                 : con_rate() == 12 ? "THE LINE: 9600 BAUD (THE TERMINAL DID NOT ANSWER AT 19200)"
                 : "THE LINE: AS IT WAS FOUND", 0);
        h19_text(12, 10, "T: EACH PICTURE, ITS BYTES AND ITS TIME", 0);
        h19_text(13, 10, "ANY OTHER KEY: THE GAME", 0);
    }
    if (ev_key != 'T')
        return 0;
    for (num = 1; num <= TOUR_SCENES; ++num) {
        from = frame_count;
        sent = tx_count;
        h89_show = num;
        do
            tick();
        while (h89_shown != num || !h89_idle);
        took = frame_count - from;
        say(num == 1 ? "A TEE: " : num == 2 ? "THE FAIRWAY: " : num == 3 ? "A GREEN: " : "THE MAP: ",
            tx_count - sent, took);
        key_wait();
    }
    /* the gauge: up to the top in a second and a tenth, as a swing takes
     * it, then its mark down past the line */
    hud_clear(H19_MSG);
    from = frame_count;
    sent = tx_count;
    do {
        tick();
        took = frame_count - from;
        level = took * 3 / 2 > BAR_MAX ? BAR_MAX : (uint8_t)(took * 3 / 2);
        pm_bar(level, 0x80);
    } while (level < BAR_MAX);
    from = frame_count;
    do {
        tick();
        took = frame_count - from;
        pm_bar(BAR_MAX, (uint8_t)(int8_t)(BAR_MAX - (int16_t)(took * 3 / 2)));
    } while (took * 3 / 2 < BAR_MAX + BAR_LOW);
    do
        tick();
    while (!h89_idle);
    say("THE GAUGE, UP AND DOWN: ", tx_count - sent, 0);
    key_wait();
    pm_bar_off();
    return 1;
}
#else
typedef uint8_t tour_unused;            /* (the game's build has no tour) */
#endif
