/*
 * norooms.c -- a TEST build's waiting room and scorecard: none. The
 * fixture's scenes need the room theirs takes (tools/coco/build.mk), and
 * the offline scenes never come to either.
 */
#include "game.h"

void wait_enter(void) {}
void wait_state(void) {}
void wait_frame(void) {}
void card_enter(void) {}
void card_state(void) {}
void card_frame(void) {}
void card_draw(void) {}
void wait_text(void) {}
void card_text(void) {}
