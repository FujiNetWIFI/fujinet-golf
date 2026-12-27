/*
 * main.c -- FujiNet Golf: a round of golf for up to eight on FujiNet.
 *
 * The appkeys (the lobby's, or our own from last time) say who we are and
 * which room; without them, the title, the name and the list of rooms. In
 * a room the server's STATE says which screen to show: the waiting room,
 * the hole, the scorecard. Leaving a room goes back to the rooms.
 */
#include <string.h>
#include "game.h"
#include "scr.h"
#include "input.h"
#include "plat.h"
#include "sound.h"

#if SCR_COLS < 32
#define TXT_UNKNOWN "UNKNOWN MACHINE"
#else
#define TXT_UNKNOWN "IT DOES NOT KNOW THIS MACHINE"
#endif
#define JOIN_WAIT 900           /* frames for the first STATE before giving up */

enum { S_NONE, S_WAIT, S_PLAY, S_CARD };

uint8_t my_seat = NONE;
uint8_t watching;

static uint8_t screen_for(void)
{
    switch (st[O_PHASE]) {
    case PH_PLAY:
        return S_PLAY;
    case PH_CARD:
    case PH_OVER:
        return S_CARD;
    }
    return S_WAIT;
}

/* Play in srv_table. 1: come back to it (the link dropped); 0: we left, or
 * it would not have us. */
static uint8_t play_room(void)
{
    uint8_t r, shown = S_NONE, want, phase = 0xFF;
    uint16_t t = 0;

    message("JOINING", srv_table, 1);
    if (!net_open()) {
        message("NO ANSWER FROM", srv_host, 0);
        return 0;
    }
    net_hello();
    for (;;) {
        tick();
        r = net_poll();
        if (r == NET_ERROR) {
            net_close();
            message("THE SERVER SAID NO", net_err == ERR_VERSION ? "UPDATE FUJINET GOLF" :
                    net_err == ERR_CAPS ? TXT_UNKNOWN : "NO SUCH ROOM", 0);
            return 0;
        }
        if (r == NET_LOST) {
            message("CONNECTION LOST", "TRYING AGAIN", 120);
            return 1;
        }
        if (ev_key == KEY_ESC && !(shown == S_PLAY && play_esc())) {
            net_leave();
            net_close();
            return 0;
        }
        if (!net_heard) {
            if (++t > JOIN_WAIT) {
                net_close();
                message("NO ANSWER FROM", srv_host, 0);
                return 0;
            }
            continue;
        }
        if (r == NET_STATE) {
            my_seat = st[O_SEAT];
            cat_check();
        }
        if (!cat_ok)
            continue;                   /* the words first */
        want = screen_for();
        if (want != shown || (want == S_CARD && st[O_PHASE] != phase)) {
            shown = want;
            phase = st[O_PHASE];
            switch (want) {
            case S_WAIT:
                wait_enter();
                break;
            case S_PLAY:
                play_enter();
                break;
            default:
                card_enter();
            }
        } else if (r == NET_STATE) {
            if (shown == S_WAIT)
                wait_state();
            else if (shown == S_PLAY)
                play_state();
            else
                card_state();
        }
        if (net_said) {
            net_said = 0;
            if (shown == S_WAIT)
                wait_text();
            else if (shown == S_PLAY)
                play_text();
            else
                card_text();
        }
        if (r == NET_SCRIPT && shown == S_PLAY)
            play_script();
        switch (shown) {
        case S_WAIT:
            wait_frame();
            break;
        case S_PLAY:
            play_frame();
            break;
        default:
            card_frame();
        }
    }
}

void test_check(void);

int main(void)
{
    uint8_t asked = 0;
    plat_init();
    view_init();
    test_check();
    appkey_load();
    if (!my_name[0] || !srv_table[0]) {
        title();
        if (!my_name[0]) {
            name_entry();
            appkey_save_name();
        }
    }
    for (;;) {
        while (!srv_table[0]) {
            asked = 0;
            if (room_list()) {
                net_close();
                appkey_save_room();
            } else {                    /* no rooms, or ESC: the title */
                net_close();
                title();
            }
        }
        if (!asked) {                   /* (once: a link that dropped comes back as it was) */
            if (!ask_play()) {
                appkey_clear_room();
                continue;
            }
            asked = 1;
        }
        if (!play_room())               /* left, or not let in */
            appkey_clear_room();
    }
}
