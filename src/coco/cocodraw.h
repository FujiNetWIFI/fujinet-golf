/* cocodraw.h -- the CoCo's drawing, inside: what the assembly gives the C
 * (src/coco2/draw2.asm, src/coco3/draw3.asm: the same calls on both
 * machines) and what scr.c, view.c and video.c share. */
#ifndef COCODRAW_H
#define COCODRAW_H

#include <stdint.h>
#include "view.h"

#ifdef COCO3
#define TX_ROWS     25          /* rows of words on the screen (the text screens use 24) */
#define PXB         2           /* pixels a byte */
#define WIDE        2           /* pixels to one of the Atari's */
#define PX_ALL(c)   ((uint8_t)((c) * 17))       /* a byte of colour c */
#define HUD_FIRST   22          /* the first row of words under the picture */
#define GOLF_BYTES  16          /* the golfer's box, bytes a row */
#define GAUGE_BYTES 8
#define SCENE_MAX   3072        /* a scene's rows, kept (2.1K the biggest of a round of 18 here) */
typedef uint16_t cell_t;        /* a glyph row's nibble on the screen: four pixels */
#else
#define TX_ROWS     24
#define PXB         4
#define WIDE        1
#define PX_ALL(c)   ((uint8_t)((c) * 0x55))
#define HUD_FIRST   18
#define GOLF_BYTES  5
#define GAUGE_BYTES 2
#define SCENE_MAX   2048        /* (1.3K here) */
typedef uint8_t cell_t;
#endif
#define TOP_LINE    8           /* the picture's first line of the screen */

/* drawN.asm: a line's bytes; words */
void sc_fill(uint8_t y, uint8_t n, uint8_t b);  /* screen lines y.., each all b */
void tx_run(uint8_t row, uint8_t col, const uint8_t *chars, uint8_t n, const cell_t *tab);
uint8_t tx_same(const uint8_t *cp, const char *s, uint8_t n);   /* how many of n are alike */

/* ...the picture (its variables are view.c's) */
void vw_feed(const uint8_t *p, uint8_t n);

/* ...what moves: a box is w bytes from byte col, h rows from the picture's row */
void bx_save(uint8_t *buf, uint8_t col, uint8_t row, uint8_t w, uint8_t h);
void bx_rest(const uint8_t *buf, uint8_t col, uint8_t row, uint8_t w, uint8_t h);
void px_rect(uint16_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t c);
void gf_draw(const uint8_t *art, uint16_t x, uint8_t row, uint8_t h, const uint8_t *under);
extern const uint8_t gauge_tab[], golfer_art[];     /* gen/coco/tabN.asm */

/* scr.c: a row of words in any two colours (the words round the picture) */
void tx_hue(uint8_t row, uint8_t ink, uint8_t ground);  /* the row blank, in these */
void tx_put(uint8_t row, uint8_t col, const char *s, uint8_t n);
void scr_flush(void);           /* a row cleared and written again: what changed of it, drawn */

/* view.c */
extern uint8_t vw_words;        /* the screen is words, not the picture */
void view_lost(void);           /* a screen of words takes the picture's place */
void ov_flush(void);            /* what moved since the last pass: drawn */

/* video.c */
void video_light(uint8_t on);   /* a CoCo 3: the palette, or all black while a screen is drawn */
void video_border(uint8_t c);   /* ...the border, a slot's colour */

#endif
