/*
 * h19.c -- the H19's screen (h19.h): the cells the game wants, the cells
 * the terminal shows, and the sending of the difference down the
 * terminal's line. The line is the port's measure: 9600 baud is a byte a
 * millisecond, sixteen a frame. So nothing goes twice, and what goes goes
 * the cheapest way the terminal has.
 *
 * The rules are server/internal/h19/term.go's, line for line: that file
 * counts what a picture costs, and the rig holds this one to its count.
 * Rows go top to bottom; in a row only the cells that differ are sent. The
 * cursor gets to a cell the cheapest of these ways: it is there; up to
 * three cells to the right, by sending the cells between again; up to
 * three to the left, by backspaces; the row below (never from row 23,
 * where a line feed would scroll), by a line feed, with a carriage return
 * for column 0, or two cells either way as above; else by ESC Y. Graphics
 * mode stays on (upper case prints as itself in it), so the one thing ever
 * switched is reverse video (ESC p, ESC q): only when a cell needs the
 * other, and left as it is between rows. From a cell that differs to the
 * row's end, when the cells to go blank are three or more than the cells
 * that are already right, ESC K wipes the lot and what was right goes
 * again.
 *
 * The bytes go into the console's ring (h89io.asm), which the 8250's own
 * interrupt, the clock's and every wait empty into it. A flush stops when
 * the ring is full and goes on from that cell at the next: nothing waits.
 * The sending of a row is h19row.asm: what goes, and how, is the same.
 *
 * The line's speed. The H89's own switches say 9600 baud or 19200; at 9600
 * we ask the terminal for 19200 (ESC r M) and follow it, then ask where its
 * cursor is (ESC n): a terminal that answers is one we can talk to, and the
 * line is twice as fast. One that does not gets the old speed back. On the
 * way out the terminal is told 9600 again.
 */
#include <string.h>
#include "h19.h"
#include "h89.h"
#include "plat.h"

#define ESC   0x1B
#define DIV_9600  12            /* the 8250's divisor (1.8432 MHz) */
#define DIV_19200 6

static uint8_t want[H19_ROWS][H19_COLS];
static uint8_t have[H19_ROWS][H19_COLS];
uint8_t *h19_row[H19_ROWS];             /* (zsdcc: such a table is not a constant: filled in h19_init) */
uint8_t *h19_shown[H19_ROWS];           /* each row of what the terminal shows (h19row.asm) */
static uint8_t dirty[H19_ROWS];         /* the row may differ */
static uint8_t dirty_rows;              /* ...and how many rows may */
uint8_t h19_crow, h19_ccol, h19_crev;   /* the terminal's cursor; H19_REV when its video is reversed */
uint8_t h19_srow, h19_scol, h19_slast, h19_stale, h19_kept; /* the row being sent, and how far (h19row.asm) */
static uint8_t used[H19_ROWS];          /* something was wanted in the row since the last wipe */
uint8_t h19_until;                      /* the jiffy a flush ends at */
uint8_t h19_map[128];                   /* h19_letter of each character */
static uint8_t sending;                 /* ...and that one is */
uint8_t h19_fast;

/* ---- the terminal's modes ---- */

static void send_all(const char *text)
{
    while (*text)
        con_put((uint8_t)*text++);
}

/* the ring emptied and the last bit gone */
static void drain(void)
{
    while (!con_idle())
        con_pump();
}

static void pause(uint8_t ticks)        /* 2 ms each */
{
    uint16_t from = ticks_now();
    while ((uint16_t)(ticks_now() - from) < ticks)
        con_pump();
}

/* ESC z (the power-up modes: no hold screen, no insert, block cursor...)
 * sent and done. A real H19 resetting drops what comes meanwhile (the
 * ESC x5 after it was lost on a real H89, and the cursor showed): nothing
 * follows it for a quarter of a second. */
static void settle(void)
{
    send_all("\033z");
    drain();
    pause(125);
}

/* Normal video, the cursor off, no key click, no line feed or carriage
 * return of the terminal's own, no wrap at a row's end (a cell written in
 * column 80 stays there), the keypad shifted (its arrows are ESC A-D), the
 * 25th line on and blank, graphics mode, the cursor home. */
static const char modes[] =
    "\033q\033x5\033x2\033y8\033y9\033w\033t\033x1\033E\033Y8 \033l\033F\033H";

/* 9600 baud to 19200, if the terminal will */
static void faster(void)
{
    uint8_t got = 0;
    uint16_t from;
    int key;

    if (con_rate() != DIV_9600)
        return;
    send_all("\033rM");
    drain();
    pause(10);
    con_set_rate(DIV_19200);
    while (kbd_get() >= 0)
        ;
    send_all("\033n");                  /* it answers ESC Y row column */
    from = ticks_now();
    while ((uint16_t)(ticks_now() - from) < 100) {
        con_pump();
        key = kbd_get();
        if (key < 0)
            continue;
        if (got == 0)
            got = key == ESC;
        else if (got == 1)
            got = key == 'Y' ? 2 : 0;
        else if (++got == 4) {
            h19_fast = 1;
            return;
        }
    }
    /* no answer: the speed it had, and whatever it made of that is undone
     * (CAN ends an escape sequence begun by noise) */
    con_set_rate(DIV_9600);
    con_put(0x18);
    settle();
}

void h19_init(void)
{
    uint8_t row;
    for (row = 0; row < H19_ROWS; ++row) {
        h19_row[row] = want[row];
        h19_shown[row] = have[row];
    }
    settle();
#ifndef H19_NO_FAST
    faster();
#endif
    send_all(modes);
    for (row = 0; row < 128; ++row)
        h19_map[row] = h19_letter(row);
    memset(want, H19_BLANK, sizeof(want));
    memset(have, H19_BLANK, sizeof(have));
    memset(dirty, 0, sizeof(dirty));
    dirty_rows = 0;
    h19_crow = h19_ccol = h19_crev = 0;
    h19_srow = sending = 0;
}

void h19_exit(void)
{
    drain();
    send_all("\033G\033q\033y1");       /* graphics off, normal video, the 25th line off */
    if (h19_fast) {
        send_all("\033rL");             /* 9600 again, and we after it */
        drain();
        pause(10);
        con_set_rate(DIV_9600);
        h19_fast = 0;
    }
    settle();
}

/* ---- the cells wanted ---- */

void h19_touch(uint8_t row)
{
    if (!dirty[row]) {
        dirty[row] = 1;
        ++dirty_rows;
    }
    used[row] = 1;
    h89_idle = 0;                       /* (a rig waits on it: never true with a row to send) */
    if (sending && row == h19_srow)
        sending = 0;                      /* (its counts are stale: the row begins again) */
}

void h19_put(uint8_t row, uint8_t col, uint8_t cell)
{
    uint8_t *spot;
    if (row >= H19_ROWS || col >= H19_COLS)
        return;
    spot = h19_row[row] + col;
    if (*spot != cell) {
        *spot = cell;
        h19_touch(row);
    }
}

/* A letter as the terminal can show it with graphics mode on: 5Eh-7Eh are
 * the graphics there, so lower case is upper, an underline is the graphics'
 * own, and a caret is the one character sent out of graphics mode (7Fh:
 * cell()). The game's four arrows (the Atari's codes) are the text's own
 * ^ V < >: the graphics have one to the right and one down, and no others. */
uint8_t h19_letter(uint8_t chr)
{
    if (chr >= 'a' && chr <= 'z')
        return chr - 32;
    switch (chr) {
    case 0x1C:
    case '^': return H19_CARET;
    case 0x1D: return 'V';
    case 0x1E: return '<';
    case 0x1F: return '>';
    case '_': return G_UNDER;
    case '`': return '\'';
    case '{': return '(';
    case '|': return '!';
    case '}': return ')';
    case '~': return '-';
    }
    return chr;
}

/* (a table for the letters, the loop in assembler (h19row.asm's
 * h19_letters) and the row marked once, if a cell of it changed: a cell at
 * a time through h19_put, a screen of words redrawn was a tenth of a
 * second, and keys that came in it were late) */
const uint8_t *ht_src;                  /* h19_letters': the letters, */
uint8_t *ht_dst, ht_rev, ht_room;       /* their place, their video, the cells there are */
uint8_t h19_letters(void);

void h19_text(uint8_t row, uint8_t col, const char *text, uint8_t rev)
{
    if (row >= H19_ROWS || col >= H19_COLS)
        return;
    ht_src = (const uint8_t *)text;
    ht_dst = h19_row[row] + col;
    ht_rev = rev;
    ht_room = H19_COLS - col;
    if (h19_letters())
        h19_touch(row);
}

void h19_fill(uint8_t row, uint8_t col, uint8_t count, uint8_t cell)
{
    for (; count && col < H19_COLS; --count, ++col)
        h19_put(row, col, cell);
}

void h19_wipe(void)
{
    uint8_t row;
    memset(want, H19_BLANK, sizeof(want));
    for (row = 0; row < H19_ROWS; ++row)
        h19_touch(row);
    memset(used, 0, sizeof(used));
}

void h19_top(void)
{
    if (!sending)
        h19_srow = 0;
}

/* ESC E: rows 0-23 of the terminal blank, its cursor home. On the 25th
 * line it would wipe only that line: the cursor leaves it first. */
void h19_clear(void)
{
    uint8_t row;
    if (h19_crow == H19_LAST) {
        con_put(ESC);
        con_put('H');
    }
    con_put(ESC);
    con_put('E');
    memset(have, H19_BLANK, H19_LAST * H19_COLS);
    h19_crow = h19_ccol = 0;
    /* (a row nothing was wanted in since the last wipe is blank, and is so
     * on the terminal now: it is not read through to find that out) */
    dirty_rows = 1;
    for (row = 0; row < H19_LAST; ++row) {
        dirty[row] = used[row];
        dirty_rows += used[row];
    }
    dirty[H19_LAST] = 1;
    sending = 0;
    h19_srow = 0;
}

/* what the terminal shows is not known (the line garbled it, or the user
 * says so): its modes again, and every cell */
void h19_repaint(void)
{
    send_all(modes);
    memset(have, H19_BLANK, sizeof(have));
    h19_crow = h19_ccol = h19_crev = 0;
    h19_clear();
}

void h19_bell(void)
{
    con_put(7);
}

/* ---- the sending ---- */

/* a row's cells that differ, into the ring: h19row.asm (in C a cell cost
 * three milliseconds, and the line went hungry) */
uint8_t h19_row_begin(void);            /* 0: nothing differs in row h19_srow */
uint8_t h19_row_send(void);             /* 0: the ring is full, more next time */

/* Much of the screen waits (a picture put back, a screen of words): the
 * pass may send for three jiffies, not one. What a pass does besides is
 * most of a jiffy with the interrupts' share, and at 19200 baud it is the
 * Z80 that the line waits for. (Four jiffies is as long as a pass may be
 * and a script still keep time: play.c.) */
#define MUCH_ROWS 6

uint8_t h19_flush(void)
{
    uint8_t left;
    h19_until = (uint8_t)frame_count + (dirty_rows >= MUCH_ROWS ? 3 : 1);
    for (;;) {
        if (!sending) {
            if (!dirty_rows)            /* (known without a look at every row: this is every pass) */
                return 1;
            if ((int8_t)(h19_until - (uint8_t)frame_count) <= 0)
                return 0;               /* (rows read and found right take time too) */
            for (left = H19_ROWS; left && !dirty[h19_srow]; --left)
                if (++h19_srow == H19_ROWS)
                    h19_srow = 0;
            if (!left)
                return 1;
            dirty[h19_srow] = 0;
            --dirty_rows;
            if (!h19_row_begin()) {
                if (++h19_srow == H19_ROWS)
                    h19_srow = 0;
                continue;
            }
            sending = 1;
        }
        if (!h19_row_send())
            return 0;
        sending = 0;
        if (++h19_srow == H19_ROWS)
            h19_srow = 0;
    }
}

void h19_drain(void)
{
    while (!h19_flush())
        con_pump();
    drain();
}

/* Rows row..row+n-1 move one row by the terminal's own hand: up (ESC M
 * takes the first out and the rows under it come up; ESC L then opens the
 * region's last, and the rows under the region go back down), or down
 * (the last out, the first opened). The row opened is blank. What is
 * wanted is the caller's to move. */
void h19_scroll(uint8_t row, uint8_t count, uint8_t upward)
{
    uint8_t gone, fresh, line;
    if (count < 2 || row + count > H19_LAST)
        return;
    gone = upward ? row : row + count - 1;
    fresh = upward ? row + count - 1 : row;
    con_put(ESC);
    con_put('Y');
    con_put(' ' + gone);
    con_put(' ');
    con_put(ESC);
    con_put('M');
    con_put(ESC);
    con_put('Y');
    con_put(' ' + fresh);
    con_put(' ');
    con_put(ESC);
    con_put('L');
    h19_crow = fresh;
    h19_ccol = 0;
    if (upward) {
        for (line = row; line + 1 < row + count; ++line)
            memcpy(h19_shown[line], h19_shown[line + 1], H19_COLS);
    } else {
        for (line = row + count - 1; line > row; --line)
            memcpy(h19_shown[line], h19_shown[line - 1], H19_COLS);
    }
    memset(h19_shown[fresh], H19_BLANK, H19_COLS);
    for (line = row; line < row + count; ++line)
        h19_touch(line);
}
