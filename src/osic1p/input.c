/*
 * input.c -- the C1P's keyboard and joystick 1 (src/osic1p/kb.s reads the
 * matrix once a jiffy; FujiBarrage's src/osic1p/input.c). Q and A are up
 * and down (the club, the lists), O and P left and right (the aim), as on
 * the ZX Spectrum; joystick 1 moves too. SPACE or the joystick's fire is
 * the button. RETURN, ESC, RUB OUT and the letters and digits are keys.
 *
 * The 600 board wires joystick 1 across the keys 4 to 7 (row 7), so the two
 * can't be told apart: they are the joystick, except while a screen has
 * digits typed (input_digits).
 */
#include <stdint.h>
#include <string.h>
#include "input.h"
#include "plat.h"
#include "osi.h"

#define JOY_KEYS 0x1F           /* row 7's columns the joystick shares */

uint8_t inp_dir, inp_btn, ev_btn, ev_key;
uint8_t inp_hook, inp_hook_dir, inp_hook_btn, inp_hook_key;
uint8_t input_digits;
uint8_t kbd_fire_at;            /* the jiffy the button went down (plat.h) */

static uint8_t btn_prev, btn_latch, key_latch;

/* the matrix (row * 8 + column) as ASCII, 0 none (MAME's osi600 rows) */
static const char kmap[64] = {
    0,   0,   0,   0,   0,   27,  0,   0,       /* SHIFT LOCK, SHIFTs, ESC, CTRL, REPEAT */
    0,   'P', ';', '/', 0,   'Z', 'A', 'Q',     /* (SPACE: the button) */
    0,   ',', 'M', 'N', 'B', 'V', 'C', 'X',
    0,   'K', 'J', 'H', 'G', 'F', 'D', 'S',
    0,   'I', 'U', 'Y', 'T', 'R', 'E', 'W',
    0,   0,   0,   13,  0,   'O', 'L', '.',     /* RETURN, LINE FEED */
    0,   0,   8,   '-', ':', '0', '9', '8',     /* RUB OUT */
    0,   '7', '6', '5', '4', '3', '2', '1',     /* (and joystick 1) */
};

void input_init(void)
{
    kb_scan();
    memset(kb_hits, 0, 8);              /* (what was down at the start isn't a press) */
}

void input_poll(void)
{
    static uint8_t dir, btn, row, bit, keys, stick, one, five;
    const char *map;

    /* (down now, or a tap shorter than a pass) */
    dir = 0;
    one = kb_rows[1] | kb_hits[1];
    five = kb_rows[5] | kb_hits[5];
    stick = (kb_rows[7] | kb_hits[7]) & JOY_KEYS;
    if (input_digits)
        stick = 0;
    else
        kb_hits[7] &= ~(JOY_KEYS & ~1);
    if (one & 0x80 || stick & 0x10)     /* Q, stick up */
        dir = IN_UP;
    else if (one & 0x40 || stick & 0x08)        /* A, stick down */
        dir = IN_DOWN;
    if (five & 0x20 || stick & 0x02)    /* O, stick left */
        dir |= IN_LEFT;
    else if (one & 0x02 || stick & 0x04)        /* P, stick right */
        dir |= IN_RIGHT;
    btn = (kb_rows[1] & 0x10) || (stick & 0x01);
    if (!key_latch) {
        map = kmap;
        for (row = 0; row < 8; ++row, map += 8) {
            if (!(keys = kb_hits[row]))
                continue;
            for (bit = 0; keys; ++bit, keys >>= 1)
                if ((keys & 1) && map[bit]) {
                    key_latch = map[bit];
                    break;
                }
            if (key_latch)
                break;
        }
    }
    if ((kb_hits[1] & 0x10) || (!input_digits && (kb_hits[7] & 0x01))) {
        btn_latch = 1;                  /* (a tap shorter than a pass) */
        kbd_fire_at = (uint8_t)frame_count;
    }
    memset(kb_hits, 0, 8);
    if (inp_hook) {
        dir = inp_hook_dir;
        btn = inp_hook_btn;
        if (inp_hook_key) {
            key_latch = inp_hook_key;
            inp_hook_key = 0;
        }
        if (btn && !btn_prev) {
            btn_latch = 1;
            kbd_fire_at = (uint8_t)frame_count;
        }
    }
    btn_prev = btn;
    inp_dir = dir;
    inp_btn = btn;
}

void input_take(void)
{
    ev_btn = btn_latch;
    btn_latch = 0;
    ev_key = key_latch;
    key_latch = KEY_NONE;
}
