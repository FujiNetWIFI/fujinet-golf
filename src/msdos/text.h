/* text.h -- the text cells each program draws (src/msdos/cga, jr, vga:
 * text.c and scra.asm), under the shared text screens of src/msdos/scr.c:
 * 25 rows of 40 cells of 8x8 pixels in the Namco font, on the same 320x200
 * screen as the picture. Row 0 and rows 22-24 are also the picture's words
 * (view.c's hud_text). */
#ifndef TEXT_H
#define TEXT_H

#include <stdint.h>
#include "scr.h"

#define TXT_ROWS 25
#define TXT_COLS 40
#define HUD_ROW  22                 /* the words under the picture: rows 22-24 (lines 176-199) */
#define TP_HUD   0xF0               /* txt_pal: a row of the picture's words */

/* a row's look: PAL_TEXT .. PAL_DIM (scr.h), PAL_SEAT + seat (eight), and
 * the picture's words: the rows under it, the row above it */
#define LOOK_HUD  (PAL_SEAT + 8)
#define LOOK_HEAD (LOOK_HUD + 1)
#define N_LOOKS   (LOOK_HEAD + 1)

extern uint8_t txt_pal[TXT_ROWS];   /* each row's look: PAL_*, PAL_SEAT + seat, TP_HUD */
extern uint8_t scr_ch[TXT_ROWS][TXT_COLS];  /* what each cell holds */
extern const uint8_t font8[];       /* the Namco font: 8 bytes a glyph, 20h-7Fh (gen/msdos/font.c) */

/* Each program's (its text.c). A look is an ink and a ground, in the
 * program's own colour numbers (CGA 0-3, the PCjr's and Tandy's 0-15, the
 * VGA's DAC entries): one table a program. The picture's words' two are
 * the server's (gen/msdos's pc_things: view_init puts them in). */
extern uint8_t txt_look[N_LOOKS][2];
void txt_cells(uint8_t row, uint8_t col, uint8_t n, uint8_t inv);  /* scr_ch[row][col..]'s n cells drawn */
void txt_blank(uint8_t row);        /* the row all its ground */
void txt_begin(void);               /* a text screen comes: its colours */
void txt_show(void);                /* it is drawn: shown */

/* scr.c */
uint8_t scr_look(uint8_t row);      /* the row's index in txt_look */
void scr_flush(void);               /* what was written since the last, drawn (frame_wait) */
void scr_redraw(uint8_t row);       /* a row drawn again, all of it (at the next flush) */
void scr_hud(uint8_t row, uint8_t col, const char *s);  /* the picture's words: text row `row` */
void scr_hud_blank(uint8_t row);    /* the row blank in the words' look, at once */

/* same.asm: how many of n characters at s the cells at cp hold already */
uint8_t txt_same(const uint8_t *cp, const uint8_t *s, uint16_t n);
#pragma aux txt_same "*_" parm [ax] [dx] [cx] value [al] modify [ax bx cx si di es]

#endif
