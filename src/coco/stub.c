/*
 * stub.c -- what is not written yet: the words and the picture do nothing.
 * Each goes as its module comes (scr, view).
 */
#include "cocoplat.h"
#include "game.h"
#include "scr.h"

uint8_t view_sv, view_whole, view_hdr[SCENE_HDR];

void video_question(void) {}
void scr_init(void) {}
void scr_begin(void) {}
void scr_row(uint8_t row, uint8_t pal) {}
void scr_text(uint8_t row, uint8_t col, const char *s) {}
void scr_inverse(uint8_t row, uint8_t col, uint8_t n) {}
void scr_clear_row(uint8_t row) {}
void scr_scroll(uint8_t row, uint8_t n, uint8_t up) {}
void scr_show(void) {}

void view_init(void) {}
static uint16_t got;                    /* (a rig's: the scene's bytes so far) */
void view_begin(uint8_t sv) { view_sv = sv; view_whole = 0; got = 0; }
void view_feed(const uint8_t *p, uint8_t n) { got += n; }
void view_show(void) {}
void view_blank(void) {}
void hud_text(uint8_t row, uint8_t col, const char *s) {}
void hud_clear(uint8_t row) {}
void pm_wipe(void) {}
void pm_ball(uint16_t x, uint8_t y, uint8_t size, uint8_t sy) {}
void pm_aim(uint16_t xq, uint8_t row) {}
void pm_pin(uint16_t x, uint8_t y, uint8_t h) {}
void pm_golfer(uint8_t pose, uint16_t bx, uint8_t by) {}
void pm_bar(uint8_t level, uint8_t cursor) {}
void pm_bar_off(void) {}
