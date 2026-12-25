/*
 * scr.c -- the Master System's text screens (scr.h) and the display's
 * set-up: 32 columns by 24 rows, the letters 384 of the chip's tiles in six
 * forms (text.asm), each row a form in one of two palettes (the server's
 * internal/sms/words.go has which). The font stays from one screen of words
 * to the next; the picture's tiles, art and words go back in when it shows
 * again (smsview.c's view_show).
 */
#include <string.h>
#include "sms.h"
#include "scr.h"
#include "plat.h"

#define BAR_FORM 5                      /* black on white */

/* what each cell says, for scr_inverse: after the picture's names in the
 * cartridge's RAM (view.asm) */
#define SAID ((uint8_t *)0x8880)

static uint8_t row_kind[SCR_ROWS];      /* its form, bit 7 its palette */
static uint8_t font_in;

static const uint8_t regs[11] = {
    0x06, R1_OFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0, 0, 0, 0xFF
};

void scr_init(void)
{
    uint8_t reg;
    for (reg = 0; reg < 11; ++reg)
        vdp_reg(reg, regs[reg]);
    va_addr = 0;
    va_len = 0x4000;
    va_val = 0;
    va_fill();
    va_addr = VR_SAT;
    va_len = 1;
    va_val = 0xD0;                      /* (no sprites) */
    va_fill();
    vw_init();
    hud_init();
    view_dry = 1;
    font_in = 0;
}

void scr_begin(void)
{
    vdp_reg(1, R1_OFF);
    if (!view_dry) {
        if (flip_req) {                 /* (asked for, not up: it is still to be shown) */
            flip_req = 0;
            view_done = 1;
        }
        sat_req = 0;
        vw_settle();
        sp_none();
        view_dry = 1;
        font_in = 0;
    }
    if (!font_in) {
        tx_font();
        font_in = 1;
        va_addr = 0;
        va_len = 32;
        va_src = st_text_pal;
        va_cram();
    }
    va_addr = VR_NAMES;
    va_len = SCR_ROWS * 64;
    va_val = 0;
    va_fill();
    memset(row_kind, 0, sizeof(row_kind));
    memset(SAID, 0, SCR_ROWS * SCR_COLS);
}

/* On between two frames: never from the middle of one down. */
void scr_show(void)
{
    uint8_t now = vbi_count;
    while (now == vbi_count)
        ;
    vdp_reg(1, R1_ON);
}

void scr_row(uint8_t row, uint8_t pal)
{
    if (row < SCR_ROWS)
        row_kind[row] = st_text_rows[pal];
}

/* count cells from where on, as what is kept says, of a kind */
static void cells(uint16_t where, uint8_t count, uint8_t kind)
{
    static uint8_t names[SCR_COLS * 2];
    const uint8_t *said = SAID + where;
    uint8_t *put = names, left = count;
    uint8_t low = kind << 6, high = (kind & 7) >> 2 | (kind & 0x80 ? 8 : 0);
    if (!count)
        return;
    do {
        *put++ = low | *said++;
        *put++ = high;
    } while (--left);
    va_addr = VR_NAMES + (where << 1);
    va_src = names;
    va_len = (uint16_t)count << 1;
    va_write();
}

void scr_text(uint8_t row, uint8_t col, const char *text)
{
    uint16_t where;
    uint8_t *said, count = 0;
    if (row >= SCR_ROWS)
        return;
    where = ((uint16_t)row << 5) + col;
    said = SAID + where;
    while (*text && col < SCR_COLS) {
        *said++ = st_codes[*text++ & 127];
        ++col;
        ++count;
    }
    cells(where, count, row_kind[row]);
}

void scr_inverse(uint8_t row, uint8_t col, uint8_t many)
{
    if (row >= SCR_ROWS || col >= SCR_COLS)
        return;
    if (many > SCR_COLS - col)
        many = SCR_COLS - col;
    cells(((uint16_t)row << 5) + col, many, (row_kind[row] & 7) == BAR_FORM ? 0 : BAR_FORM);
}

void scr_clear_row(uint8_t row)
{
    uint16_t where = (uint16_t)row << 5;
    if (row >= SCR_ROWS)
        return;
    memset(SAID + where, 0, SCR_COLS);
    cells(where, SCR_COLS, row_kind[row]);
}

/* (no screen of the game's scrolls) */
void scr_scroll(uint8_t row, uint8_t many, uint8_t upward)
{
    (void)row;
    (void)many;
    (void)upward;
}
