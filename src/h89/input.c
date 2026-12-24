/*
 * input.c -- the H19's keyboard (bytes from h89io.asm's ring), from
 * FujiBarrage's and M.U.L.E.'s clients.
 *
 * The keypad is shifted (h19.c: ESC t): 8 2 4 6 are the arrows (ESC A B D
 * C). SPACE is the button (the swing), RETURN, ESC, BACKSPACE / DELETE and
 * the letters are keys; f1 turns the bell off and on, f5 or ERASE draws
 * the screen again.
 *
 * A terminal sends keys, not keys held, and the H19 repeats only with its
 * REPEAT key. So an arrow counts as held for a few frames (H89_HOLD): a
 * menu sees one press, and the aim mark moves a step for each. One that
 * comes while the last still counts as held (REPEAT, however fast that
 * keyboard repeats; or keys tapped during a pass that redraws a screen) is
 * a press of its own, and waits its turn: the hold is cut short, a frame
 * goes by with nothing held, then it is held. Two wait at most, so a key
 * repeating faster than the screen keeps up does not run on long after it
 * is let go. Without that a list moved once and stopped.
 *
 * A lone ESC is the ESC key; one followed within two frames by a letter is
 * a key's sequence.
 */
#include "input.h"
#include "plat.h"
#include "sound.h"
#include "h19.h"
#include "h89.h"

uint8_t inp_dir, inp_btn, ev_btn, ev_key;
uint8_t inp_hook, inp_hook_dir, inp_hook_btn, inp_hook_key;

static uint8_t btn_prev, btn_latch, key_latch;
static uint8_t held_dir, held_t, held_gap, next_dir, next_n, btn_t, esc_on;
static uint16_t esc_at;

#ifndef H89_HOLD
#define H89_HOLD 3              /* frames an arrow counts as held */
#endif

void input_init(void)
{
}

#define ARROWS_AHEAD 2          /* arrows that wait their turn, at most */

static void arrow(uint8_t dir)
{
    if (!held_t && !held_gap) {
        held_dir = dir;
        held_t = H89_HOLD;
        return;
    }
    if (dir != next_dir) {              /* (another way: those waiting are forgotten) */
        next_dir = dir;
        next_n = 0;
    }
    if (next_n < ARROWS_AHEAD)
        ++next_n;
}

static void button(void)
{
    btn_latch = 1;
    btn_t = 6;
}

static void key(uint8_t chr)
{
    if (key_latch == KEY_NONE)
        key_latch = chr;
}

/* The letter after an ESC. */
static void sequence(uint8_t chr)
{
    switch (chr) {
    case 'A': arrow(IN_UP); break;
    case 'B': arrow(IN_DOWN); break;
    case 'C': arrow(IN_RIGHT); break;
    case 'D': arrow(IN_LEFT); break;
    case 'S': snd_toggle_mute(); break;                 /* f1 */
    case 'W':                                           /* f5 */
    case 'J':                                           /* ERASE */
    case 'E': h19_repaint(); break;                     /* SHIFT ERASE */
    default: break;                                     /* BLUE, RED, GRAY... */
    }
}

static void typed(uint8_t chr)
{
    if (chr == ' ') {
        button();
        return;
    }
    if (chr >= 'a' && chr <= 'z')
        chr -= 32;
    if (chr == 127)
        chr = KEY_BACK;
    if (chr == KEY_RETURN || chr == KEY_BACK || chr == 9 || (chr > 32 && chr < 96))
        key(chr);
}

void input_poll(void)
{
    uint8_t dir = 0, btn = 0;
    int got;

    /* (one key a frame is all the game takes: the rest wait in the ring) */
    while (key_latch == KEY_NONE && (got = kbd_get()) >= 0) {
        if (esc_on) {
            esc_on = 0;
            if (got != 27) {
                sequence((uint8_t)got);
                continue;
            }
            key(KEY_ESC);               /* ESC, ESC */
        }
#ifdef H89_RIG_KEYS
        if (got == '`') {                 /* (the rig can't type an ESC) */
            key(KEY_ESC);
            continue;
        }
#endif
        if (got == 27) {
            esc_on = 1;
            esc_at = frame_count;
            continue;
        }
        typed((uint8_t)got);
    }
    if (esc_on && (uint16_t)(frame_count - esc_at) >= 2) {
        esc_on = 0;
        key(KEY_ESC);
    }
    if (held_gap) {
        held_gap = 0;                   /* (let go for this frame; then the next arrow's turn) */
        if (next_n) {
            --next_n;
            held_dir = next_dir;
            held_t = H89_HOLD;
        }
    } else if (held_t) {
        --held_t;
        dir = held_dir;
        if (next_n) {
            held_t = 0;
            held_gap = 1;
        }
    }
    if (btn_t) {
        --btn_t;
        btn = 1;
    }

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
    if (btn && !btn_prev) {
        btn_latch = 1;
        if (inp_hook)                   /* (a rig's press: it came in now) */
            kbd_fire_at = (uint8_t)frame_count;
    }
    btn_prev = btn;
}

void input_take(void)
{
    ev_btn = btn_latch;
    btn_latch = 0;
    ev_key = key_latch;
    key_latch = KEY_NONE;
}
