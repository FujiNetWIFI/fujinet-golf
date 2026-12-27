/*
 * input.c -- the 7800's joystick (the left port) and console switches, and
 * what they are to the game (input.h's keys):
 *
 *   stick               aim, the club / choose
 *   button 1 (left)     the button (swing, take, play); a 2600 stick's too
 *   button 2, tapped    M: the hole from above
 *   button 2 + left     '<': the view turned that way, and right '>'
 *   PAUSE               S: the scorecard
 *   RESET               ESC: back, leave
 *
 * Button 2 counts as a tap when it is let go with nothing else pressed
 * meanwhile.
 *
 * What is drawn takes frames: the drawing calls input_poll too (scr.c,
 * view.c), which looks once a frame, and what was pressed since the last
 * input_take is kept for the next one.
 *
 * Two-button mode (CTLSWB bit 2 out, SWCHB 0): the left button is INPT1 bit
 * 7, the right INPT0 bit 7, set while pressed; a 2600 stick's one button
 * shows on INPT4 (bit 7 clear). SWCHA's high nibble is the stick (right,
 * left, down, up; 0 pressed), SWCHB the switches (bit 0 RESET, 3 PAUSE; 0
 * pressed). Only RIOT stores: never the TIA (INPTCTRL).
 */
#include <stdint.h>
#include "input.h"
#include "plat.h"

#define SWCHA  (*(volatile uint8_t *)0x0280)
#define CTLSWA (*(volatile uint8_t *)0x0281)
#define SWCHB  (*(volatile uint8_t *)0x0282)
#define CTLSWB (*(volatile uint8_t *)0x0283)
#define INPT0  (*(volatile uint8_t *)0x08)
#define INPT1  (*(volatile uint8_t *)0x09)
#define INPT4  (*(volatile uint8_t *)0x0C)

uint8_t inp_dir, inp_btn, ev_btn, ev_key;
uint8_t inp_hook, inp_hook_dir, inp_hook_btn, inp_hook_key;

#define J_RESET  0x01
#define J_TWO    0x02
#define J_PAUSE  0x08

/* SWCHA's high nibble inverted (up, down, left, right) is IN_*'s order */
static uint8_t was_keys, was_dir, dir_latch, looked, btn_prev, btn_latch, key_latch;
static uint8_t two_used;                /* button 2 held: something else came meanwhile */

static uint8_t keys(void)
{
    uint8_t now = ~SWCHB & (J_RESET | J_PAUSE);
    if (INPT0 & 0x80)
        now |= J_TWO;
    return now;
}

void input_init(void)
{
    CTLSWA = 0;                         /* the sticks: inputs */
    CTLSWB = 0x04;                      /* two-button mode */
    SWCHB = 0;
    was_keys = keys();
}

void input_poll(void)
{
    uint8_t now, dir, btn, down, turned;

    if (looked == vbi_count)
        return;
    looked = vbi_count;
    now = keys();
    dir = (uint8_t)~SWCHA >> 4;
    btn = (INPT1 & 0x80) || !(INPT4 & 0x80);
    down = now & ~was_keys;
    turned = dir & ~was_dir;
    was_dir = dir;
    if (now & J_TWO) {
        if (turned & IN_LEFT)
            key_latch = '<';
        else if (turned & IN_RIGHT)
            key_latch = '>';
        if (dir || btn)
            two_used = 1;
        dir = btn = 0;
    } else if (was_keys & J_TWO) {      /* let go */
        if (!two_used)
            key_latch = 'M';
        two_used = 0;
    }
    if (down & J_PAUSE)
        key_latch = 'S';
    if (down & J_RESET)
        key_latch = KEY_ESC;
    was_keys = now;

    if (inp_hook) {
        dir = inp_hook_dir;
        btn = inp_hook_btn;
        if (inp_hook_key) {
            key_latch = inp_hook_key;
            inp_hook_key = 0;
        }
    }
    /* (not into inp_dir: the drawing polls in the middle of a pass, and a
     * stick let go there would read as pushed again at the next take) */
    dir_latch |= dir;
    inp_btn = btn;
    if (btn && !btn_prev)
        btn_latch = 1;
    btn_prev = btn;
}

void input_take(void)
{
    inp_dir = dir_latch;
    dir_latch = 0;
    ev_btn = btn_latch;
    btn_latch = 0;
    ev_key = key_latch;
    key_latch = KEY_NONE;
}
