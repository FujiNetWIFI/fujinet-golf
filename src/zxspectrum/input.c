/*
 * input.c -- the ZX Spectrum's keyboard and a Kempston joystick (input.h).
 *
 *   directions   Q A O P (up, down, left, right), the cursor keys (CAPS
 *                SHIFT + 5-8), or the joystick
 *   the button   SPACE, or the joystick's
 *   ENTER        KEY_RETURN    BREAK (CAPS SHIFT + SPACE), or EDIT: KEY_ESC
 *   DELETE       CAPS SHIFT + 0: KEY_BACK
 *
 * Letters and digits are themselves too: Z and X turn the view (play.c), as
 * ',' and '.' do elsewhere. keys.asm reads them all every frame.
 */
#include <stdint.h>
#include <arch/z80.h>
#include "input.h"
#include "plat.h"

#define KEMPSTON_PORT 0x001F
#define SAMPLES 2000

uint8_t inp_dir, inp_btn, ev_btn, ev_key;
uint8_t inp_hook, inp_hook_dir, inp_hook_btn, inp_hook_key;

static uint8_t latch_btn, latch_key, seen_btn, seen_key;
extern uint8_t kb_dir, kb_btn, kb_kempston, kb_bseq, kb_kseq, kb_kval;

void input_init(void)
{
    uint16_t sample;
    uint8_t stick = 1;
    for (sample = 0; sample < SAMPLES; ++sample)
        if (z80_inp(KEMPSTON_PORT) & 0xE0) {
            stick = 0;                  /* a floating bus: no joystick */
            break;
        }
    kb_kempston = stick;                /* (the interrupt reads it from now) */
    seen_btn = kb_bseq;
    seen_key = kb_kseq;
}

void input_poll(void)
{
    if (inp_hook) {
        if (inp_hook_btn && !inp_btn)
            latch_btn = 1;
        inp_dir = inp_hook_dir;
        inp_btn = inp_hook_btn;
        if (inp_hook_key) {
            latch_key = inp_hook_key;
            inp_hook_key = 0;
        }
        return;
    }
    if (kb_bseq != seen_btn) {
        seen_btn = kb_bseq;
        latch_btn = 1;
    }
    if (kb_kseq != seen_key) {
        seen_key = kb_kseq;
        latch_key = kb_kval;
    }
    inp_dir = kb_dir;
    inp_btn = kb_btn;
}

void input_take(void)
{
    ev_btn = latch_btn;
    ev_key = latch_key;
    latch_btn = latch_key = 0;
}
