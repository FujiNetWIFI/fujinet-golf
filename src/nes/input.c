/*
 * input.c -- the NES's controller 1 ($4016) and what its buttons are to
 * the game (input.h's keys):
 *
 *   pad               aim, the club / choose
 *   A                 the button (swing, take, play)
 *   B, tapped         M: the hole from above
 *   B held + left     '<': the view turned that way, and right '>'
 *   SELECT            S: the scorecard
 *   START             ESC: back, leave
 *
 * B counts as a tap when it is let go with nothing else pressed meanwhile.
 */
#include <stdint.h>
#include "input.h"

#define JOY1 (*(volatile uint8_t *)0x4016)

#define J_A      0x80
#define J_B      0x40
#define J_SELECT 0x20
#define J_START  0x10
#define J_UP     0x08
#define J_DOWN   0x04
#define J_LEFT   0x02
#define J_RIGHT  0x01

uint8_t inp_dir, inp_btn, ev_btn, ev_key;
uint8_t inp_hook, inp_hook_dir, inp_hook_btn, inp_hook_key;
static uint8_t prev_j, btn_prev, btn_latch, key_latch;
static uint8_t b_used;          /* B held: something else came meanwhile */

static uint8_t pad_once(void)
{
    uint8_t i, a = 0;
    JOY1 = 1;
    JOY1 = 0;
    for (i = 0; i < 8; ++i)
        a = (uint8_t)(a << 1) | (JOY1 & 1);
    return a;
}

/* (until two reads agree: a loose plug, a Famicom's second bit) */
static uint8_t pad_read(void)
{
    uint8_t a, b = pad_once();
    do {
        a = b;
        b = pad_once();
    } while (a != b);
    return a;
}

void input_init(void)
{
    prev_j = pad_read();
}

void input_poll(void)
{
    uint8_t j = pad_read(), dir = 0, btn, up, down;

    up = prev_j & ~j;                   /* let go */
    down = j & ~prev_j;                 /* pressed */
    prev_j = j;
    btn = (j & J_A) != 0;
    if (j & J_B) {
        if (down & J_LEFT)
            key_latch = '<';
        if (down & J_RIGHT)
            key_latch = '>';
        if (j & ~J_B)
            b_used = 1;
        btn = 0;
    } else {
        if (j & J_UP)
            dir |= IN_UP;
        if (j & J_DOWN)
            dir |= IN_DOWN;
        if (j & J_LEFT)
            dir |= IN_LEFT;
        if (j & J_RIGHT)
            dir |= IN_RIGHT;
    }
    if (up & J_B) {
        if (!b_used)
            key_latch = 'M';
        b_used = 0;
    }
    if (down & J_SELECT)
        key_latch = 'S';
    if (down & J_START)
        key_latch = KEY_ESC;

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
