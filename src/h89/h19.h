/*
 * h19.h -- the H19 terminal's screen (h19.c): 80 columns by 25 rows of
 * characters, written to as cells and sent down the terminal's line only
 * where they differ from what it shows.
 *
 * A cell is the code as it is sent with the terminal in graphics mode
 * (20h-5Dh are themselves, upper case and all; 5Eh-7Eh are the graphics),
 * and H19_REV when it is in reverse video. server/internal/h19 has the
 * same screen, and the same rules for sending it: what a picture costs the
 * line is counted there, and held to here.
 */
#ifndef H19_INCLUDED
#define H19_INCLUDED

#include <stdint.h>

#define H19_COLS  80
#define H19_ROWS  25
#define H19_MSG   23            /* the last row a line feed must never be sent from */
#define H19_LAST  24            /* the 25th line */
#define H19_REV   0x80
#define H19_BLANK ' '
#define H19_SOLID (' ' | H19_REV)
#define H19_CARET 0x7F          /* the text's ^, which graphics mode has not */

/* the graphics */
#define G_CHECK  'i'            /* one dot in two: grey */
#define G_BAR    '`'            /* a line down the middle */
#define G_DASH   'a'            /* a line across the middle */
#define G_OVER   'z'            /* a line along the top */
#define G_UNDER  '{'            /* ...the bottom */
#define G_LEFT   '|'            /* ...the left edge */
#define G_RIGHT  '}'            /* ...the right edge */
#define G_CROSS  'w'
#define G_SLASH  'x'
#define G_BACK   'y'
#define G_DOT    '^'            /* a disc */
#define G_EAST   'h'            /* an arrow right */
#define G_SOUTH  'k'            /* an arrow down */
#define G_UPPER  'p'            /* the upper half */
#define G_HALF   'q'            /* the right half */
#define G_TRI_L  'r'            /* the corner at the upper left */
#define G_TRI_R  '_'            /* the corner at the upper right */

extern uint8_t h19_map[128];            /* h19_letter of each character, as a table */
extern uint8_t *h19_row[H19_ROWS];          /* the cells wanted, a row */
extern uint8_t h19_fast;                    /* the line was taken from 9600 to 19200 baud */

void h19_init(void);                        /* the terminal's modes (and its speed), a blank screen */
void h19_exit(void);                        /* ...as they were */
void h19_put(uint8_t row, uint8_t col, uint8_t cell);
uint8_t h19_letter(uint8_t cell);              /* a letter as the terminal can show it */
void h19_text(uint8_t row, uint8_t col, const char *text, uint8_t rev);
void h19_fill(uint8_t row, uint8_t col, uint8_t count, uint8_t cell);
void h19_touch(uint8_t row);                /* a row written through h19_row */
void h19_wipe(void);                        /* every cell wanted blank */
void h19_clear(void);                       /* the terminal's screen wiped (ESC E): a new screen */
void h19_top(void);                         /* the next flush begins at the top row */
uint8_t h19_flush(void);                    /* send what the line takes till the jiffy ends (three, with much to send); 1: nothing is left */
void h19_drain(void);                       /* ...all of it, waited for */
void h19_repaint(void);                     /* what the terminal shows is not known: all of it again */
void h19_scroll(uint8_t row, uint8_t count, uint8_t upward);    /* rows row..row+n-1 move one, by the terminal */
void h19_bell(void);

#endif
