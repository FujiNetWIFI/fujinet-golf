/* scr.h -- text screens (menus, rooms, the waiting room, results): 24 rows
 * of 40 characters (32 on the TMS9918A machines, the CoCo 1/2, the ZX
 * Spectrum, the NES and the Master System, 24 on the C1P), each row its own colours. */
#ifndef SCR_H
#define SCR_H

#include <stdint.h>

#define SCR_ROWS 24
#if defined(TMS9918) || defined(__SPECTRUM__) || defined(__NES__) || defined(__SMS__) || (defined(_COCO_BASIC_) && !defined(COCO3))
#define SCR_COLS 32
#elif defined(__OSIC1P__)
#define SCR_COLS 24
#else
#define SCR_COLS 40
#endif
#ifdef __OSIC1P__               /* (its 48x12 screen shows the 24 rows folded: rows 12 on at the right) */
#define LINE_BUF 64
#if OSI_LAYOUT == 48
#define SCR_WIDE 48
#else
#define SCR_WIDE 24
#endif
void scr_line(uint8_t row, uint8_t pal, const char *text);  /* a whole line of the screen, SCR_WIDE letters */
#else
#define LINE_BUF 41             /* a text line's buffer */
#endif

/* palettes for a row */
enum { PAL_TEXT, PAL_TITLE, PAL_HEAD, PAL_HILITE, PAL_DIM, PAL_SEAT };

void scr_init(void);                            /* the display, at start-up */
void scr_begin(void);                           /* clear, all rows PAL_TEXT; off */
void scr_row(uint8_t row, uint8_t pal);         /* PAL_SEAT + seat: in its colour */
void scr_text(uint8_t row, uint8_t col, const char *s);
void scr_inverse(uint8_t row, uint8_t col, uint8_t n);  /* highlight n cells */
void scr_clear_row(uint8_t row);
void scr_scroll(uint8_t row, uint8_t n, uint8_t up);    /* rows row..row+n-1 move a row */
void scr_show(void);                            /* on, from the next frame */

#endif
