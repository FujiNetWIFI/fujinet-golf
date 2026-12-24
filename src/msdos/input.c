/*
 * input.c -- the keyboard and joystick A on the PC, the PCjr and the Tandy
 * 1000. FujiBarrage's src/msdos/input.c (from FujiBlast's and M.U.L.E.'s).
 *
 * Keys: the arrows (or the keypad) are the stick: left and right the aim,
 * up and down the club and the lists; A and Z are up and down too (as on
 * the Apple II), and letters as well. SPACE is fire, ENTER done, ESC
 * leaves; S the scorecard, M the map, < and > turn the view; letters,
 * digits and BACKSPACE for the name. Joystick A's first button is fire,
 * its second M.
 *
 * Aiming needs to know which arrows are held, which the BIOS doesn't say:
 * the keyboard interrupt (INT 9) is hooked to keep a table of the keys that
 * are down, then passed on to the BIOS, which still queues the typed
 * characters (read with INT 16h). On a PC the scan code is at port 60h; on
 * the PCjr the BIOS's NMI handler gathers it from the keyboard's serial
 * line and calls INT 9 with it in AL.
 *
 * The arrow keys, SPACE and every key's repeats are kept from the BIOS: a
 * held key would fill its 15-key buffer, and then each repeat beeps with
 * interrupts off, long enough to lose serial bytes. The PCjr's BIOS makes
 * the repeats itself; they are turned off there while the game runs.
 *
 * The joystick: port 201h's one-shots, timed by a loop that stops once
 * both are past their mark. It is used if it answers at start, when it
 * should be centred. While no reply is on its way from the FujiNet
 * (fb_busy) the axes are timed with interrupts off; while one is, with
 * them on, so the UART loses nothing, and a reading the UART's interrupt
 * cut into (a byte came: fb_nrx) is dropped. While the swing gauge moves
 * (dos_steady, msdos.h) the axes are not timed at all: a pass must take
 * as long as the last, and the buttons are one port read.
 */
#ifdef __MSDOS__

#include <dos.h>
#include <i86.h>
#include <conio.h>
#include <bios.h>
#include "input.h"
#include "msdos.h"

uint8_t inp_dir, inp_btn, ev_btn, ev_key;
uint8_t inp_hook, inp_hook_dir, inp_hook_btn, inp_hook_key;

static uint8_t btn_prev, btn_latch, key_latch;

/* Scan codes (set 1). */
#define SC_SPACE 0x39
#define SC_UP    0x48
#define SC_LEFT  0x4B
#define SC_RIGHT 0x4D
#define SC_DOWN  0x50
#define SC_KP7   0x47           /* the keypad's diagonals */
#define SC_KP9   0x49
#define SC_KP1   0x4F
#define SC_KP3   0x51
#define SC_A     0x1E           /* up and down, as on the Apple II */
#define SC_Z     0x2C

volatile uint8_t kb_down[0x60];         /* 1: the key is held (tools/dossim peeks it) */
static volatile uint8_t space_hit;      /* SPACE went down since the last poll */

static void (__interrupt __far *old_int9)(void);

static void __interrupt __far kb_isr(union INTPACK r)
{
    uint8_t sc = plat_pcjr ? r.h.al : inp(0x60);
    uint8_t k = sc & 0x7F, keep = 0, b;
    if (sc == 0xE0) {
        keep = 1;               /* the grey keys' prefix: the BIOS would put */
                                /* it on the next key it was given */
    } else if (k < sizeof(kb_down)) {
        switch (k) {
        case SC_SPACE: case SC_UP: case SC_DOWN: case SC_LEFT: case SC_RIGHT:
        case SC_KP7: case SC_KP9: case SC_KP1: case SC_KP3:
            keep = 1;
        }
        if (sc & 0x80) {
            kb_down[k] = 0;
        } else {
            if (kb_down[k])
                keep = 1;       /* a repeat */
            kb_down[k] = 1;
            if (k == SC_SPACE)
                space_hit = 1;
        }
    }
    if (!keep)
        _chain_intr(old_int9);
    if (!plat_pcjr) {           /* what the BIOS would do (the PCjr's INT 9 */
        b = inp(0x61);          /* is a call from its NMI handler: no EOI) */
        outp(0x61, b | 0x80);
        outp(0x61, b);
        outp(0x20, 0x20);
    }
}

/* ---- joystick A ----------------------------------------------------------- */
static uint8_t joy_on;
static uint16_t joy_cx, joy_cy, joy_end;

extern volatile uint16_t fb_nrx;        /* uartisr.asm: bytes the UART took */
#pragma aux fb_nrx "_*"

/* Time both axes' one-shots (loop counts; 0xFFFF: still high at the end),
 * with interrupts off (cli) or on. */
static void joy_read(uint16_t *x, uint16_t *y, uint16_t end, uint8_t cli)
{
    uint16_t n = 0, ax = 0xFFFF, ay = 0xFFFF;
    uint8_t v;
    if (cli)
        _disable();
    outp(0x201, 0);
    do {
        v = inp(0x201);
        if (!(v & 1) && ax == 0xFFFF)
            ax = n;
        if (!(v & 2) && ay == 0xFFFF)
            ay = n;
    } while ((v & 3) && ++n < end);
    if (cli)
        _enable();
    *x = ax;
    *y = ay;
}

/* The PCjr BIOS's typematic: AL=4 off, AL=0 back to its defaults. */
static void typematic(uint8_t al)
{
    union REGS r;
    if (!plat_pcjr)
        return;
    r.h.ah = 0x03;
    r.h.al = al;
    int86(0x16, &r, &r);
}

void input_init(void)
{
    old_int9 = _dos_getvect(0x09);
    _dos_setvect(0x09, kb_isr);
    typematic(4);
    joy_read(&joy_cx, &joy_cy, 2000, 1);
    joy_on = joy_cx != 0xFFFF && joy_cy != 0xFFFF && joy_cx && joy_cy;
    /* past 1.5x the centre on both axes is all a read needs to know */
    joy_end = (joy_cx > joy_cy ? joy_cx : joy_cy);
    joy_end += joy_end / 2 + 1;
}

void input_restore(void)
{
    if (old_int9) {
        _dos_setvect(0x09, old_int9);
        typematic(0);
        old_int9 = 0;
    }
}

/* The typed keys the BIOS has queued: one is latched a frame, the ones
 * that aren't for the game are thrown away. */
static void typed(void)
{
    uint16_t k;
    uint8_t c;
    while (key_latch == KEY_NONE &&
           *(volatile uint16_t __far *)MK_FP(0x40, 0x1A) != *(volatile uint16_t __far *)MK_FP(0x40, 0x1C)) {
        /* (the BIOS's buffer, head and tail: not INT 16h every pass) */
        k = _bios_keybrd(_KEYBRD_READ);
        c = (uint8_t)k;
        if (c >= 'a' && c <= 'z')
            c -= 32;
        if (c == KEY_RETURN || c == KEY_ESC || c == KEY_BACK || (c > 32 && c < 96))
            key_latch = c;      /* (SPACE is the button: INT 9 saw it) */
    }
}

void input_poll(void)
{
    static uint16_t jx = 0x8000, jy = 0x8000;
    static uint8_t jmap;
    uint8_t dir = 0, btn, j;

    typed();
    if (kb_down[SC_UP] || kb_down[SC_KP7] || kb_down[SC_KP9] || kb_down[SC_A]) dir |= IN_UP;
    if (kb_down[SC_DOWN] || kb_down[SC_KP1] || kb_down[SC_KP3] || kb_down[SC_Z]) dir |= IN_DOWN;
    if (kb_down[SC_LEFT] || kb_down[SC_KP7] || kb_down[SC_KP1]) dir |= IN_LEFT;
    if (kb_down[SC_RIGHT] || kb_down[SC_KP9] || kb_down[SC_KP3]) dir |= IN_RIGHT;
    btn = kb_down[SC_SPACE];
    if (space_hit) {
        space_hit = 0;
        btn_latch = 1;          /* however short the press */
    }
    if (joy_on) {
        if (dos_steady) {
            /* the gauge moves: the stick as it was */
        } else if (!fb_busy()) {
            joy_read(&jx, &jy, joy_end, 1);
        } else {                                /* a reply coming: interrupts on */
            uint16_t got = fb_nrx, x, y;
            joy_read(&x, &y, joy_end, 0);
            if (got == fb_nrx) {                /* (none came while it timed) */
                jx = x;
                jy = y;
            }
        }
        if (jx < joy_cx / 2) dir |= IN_LEFT;
        else if (jx > joy_cx + joy_cx / 2) dir |= IN_RIGHT;
        if (jy < joy_cy / 2) dir |= IN_UP;
        else if (jy > joy_cy + joy_cy / 2) dir |= IN_DOWN;
        j = inp(0x201);
        btn |= !(j & 0x10);                     /* its first button: fire */
        if (!(j & 0x20) && !jmap && key_latch == KEY_NONE)
            key_latch = 'M';                    /* its second: the map */
        jmap = !(j & 0x20);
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

#endif
