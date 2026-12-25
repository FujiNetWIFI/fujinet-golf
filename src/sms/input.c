/*
 * input.c -- the Master System's control pad 1 (port DCh), its Pause button
 * (the Z80's NMI: z88dk's crt0 flips pause_flag) and the first console's
 * Reset (port DDh), as the game's keys (input.h):
 *
 *   pad               aim, the club / choose
 *   1                 the button (swing, take, play)
 *   2, tapped         M: the hole from above
 *   2 held + left     '<': the view turned that way, and right '>'
 *   Pause             S: the scorecard
 *   2 held + Pause    ESC: back, leave
 *   Reset             ESC
 *
 * 2 counts as a tap when it is let go with nothing else pressed meanwhile.
 */
#include <stdint.h>
#include "input.h"

__sfr __at 0xDC PAD_A;          /* 0 = down: up down left right 1 2 */
__sfr __at 0xDD PAD_B;          /* bit 4: Reset, 0 = down */

#define J_LEFT  0x04
#define J_RIGHT 0x08
#define J_1     0x10
#define J_2     0x20
#define J_RESET 0x10

extern volatile uint8_t pause_flag;     /* crt0 */

uint8_t inp_dir, inp_btn, ev_btn, ev_key;
uint8_t inp_hook, inp_hook_dir, inp_hook_btn, inp_hook_key;
static uint8_t prev_j, prev_r, pause_seen, btn_prev, btn_latch, key_latch;
static uint8_t two_used;        /* 2 held: something else came meanwhile */

void input_init(void)
{
    prev_j = ~PAD_A;
    prev_r = ~PAD_B & J_RESET;
    pause_seen = pause_flag;
}

void input_poll(void)
{
    uint8_t now = ~PAD_A, reset = ~PAD_B & J_RESET, pause = pause_flag;
    uint8_t dir, btn, down;

    down = now & ~prev_j;               /* pressed */
    dir = now & 15;                     /* (the port's order is IN_'s) */
    btn = (now & J_1) != 0;
    if (now & J_2) {
        if (down & J_LEFT)
            key_latch = '<';
        if (down & J_RIGHT)
            key_latch = '>';
        if (now & 0x1F)
            two_used = 1;
        dir = 0;
        btn = 0;
    } else if (prev_j & J_2) {          /* let go */
        if (!two_used)
            key_latch = 'M';
        two_used = 0;
    }
    prev_j = now;
    if (pause != pause_seen) {
        pause_seen = pause;
        key_latch = 'S';
        if (now & J_2) {
            key_latch = KEY_ESC;
            two_used = 1;
        }
    }
    if (reset && !prev_r)
        key_latch = KEY_ESC;
    prev_r = reset;

    if (inp_hook) {
        dir = inp_hook_dir;
        btn = inp_hook_btn;
        if (inp_hook_key) {
            key_latch = inp_hook_key;
            inp_hook_key = 0;
        }
    }
    inp_dir = dir;
    inp_btn = btn;
    if (btn && !btn_prev)
        btn_latch = 1;
    btn_prev = btn;
}

void input_take(void)
{
    ev_btn = btn_latch;
    btn_latch = 0;
    ev_key = key_latch;
    key_latch = KEY_NONE;
}
