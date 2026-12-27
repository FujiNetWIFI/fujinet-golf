/* view.h -- the picture the server sends, and what moves over it. */
#ifndef VIEW_INCLUDED
#define VIEW_INCLUDED

#include <stdint.h>

/* what HELLO says of this machine's picture */
#if defined(__ATARI__) || defined(__ATARI5200__)
#define VIEW_W      160
#define VIEW_H      136
#define VIEW_PAR    109         /* a pixel is two colour clocks by one line */
#define VIEW_FAMILY FAM_LINE
#define VIEW_P1     4           /* four inks a row */
/* The inks change no nearer than this many rows apart. Each change is a
 * display list interrupt of about a line and a half. On the 800 the serial
 * port's IRQ must get in between them: at two rows apart it could not, and
 * netstream's bytes were overrun wherever a picture had many bands (the
 * map). The 5200's link is the cartridge's mailbox: no IRQ to starve. */
#ifdef __ATARI5200__
#define VIEW_P2     2
#else
#define VIEW_P2     3
#endif
#define VIEW_P3     40
#define VIEW_FG     0
#define SCRIPT_BUF  512
#define GOLFER_H    40          /* the golfer's rows */
#endif

/* The TMS9918A (the Coleco Adam, the ColecoVision): Graphics II, two
 * colours in each eight pixels of a row; 17 of the 24 rows of cells. */
#ifdef TMS9918
#define VIEW_W      256
#define VIEW_H      136
#define VIEW_PAR    73
#define VIEW_FAMILY FAM_CELL
#define VIEW_P1     8
#define VIEW_P2     1
#define VIEW_P3     0
#define VIEW_FG     0
#define SCRIPT_BUF  512
#define GOLFER_H    32
#define HUD_ROWS    6           /* rows of words under the picture (the Atari has 3) */
#endif

/* The Apple II: the picture is the screen's top 160 lines, four rows of
 * words under it. Two programs (src/apple2): double hi-res (-DDHGR), 140
 * pixels of any of sixteen colours; hi-res, 280 dots, where a byte's seven
 * share a palette bit, so the server keeps the classes of its two halves
 * out of one byte (FAM_PAL; a screen of one colour has no halves). */
#if defined(__APPLE2__) && !defined(APPLE2GS)
#include "a2tab.h"              /* gen/apple2: server/cmd/a2gen */
#define VIEW_H      160
#ifdef DHGR
#define VIEW_W      140
#define VIEW_PAR    117
#define VIEW_FAMILY FAM_FREE
#define VIEW_P1     0
#define VIEW_P2     0
#define VIEW_FG     0
#else
#define VIEW_W      280
#define VIEW_PAR    58
#define VIEW_FAMILY FAM_PAL
#define VIEW_P1     7           /* a byte's dots */
#define VIEW_P2     1
extern uint8_t a2_flags;        /* (2: a screen of one colour) */
#define VIEW_FG     ((a2_flags & 2) ? A2_ALL : A2_HALF_A)
#define VIEW_FG2    ((a2_flags & 2) ? A2_ALL : A2_HALF_B)
#endif
#define VIEW_P3     0
#define SCRIPT_BUF  512
#define GOLFER_H    40
#endif
/* The Apple IIgs (src/apple2gs): Super Hi-Res, 320 pixels by 168 rows of any
 * class over four rows of words. The numbers are the server's
 * internal/apple2gs's. */
#ifdef APPLE2GS
#define VIEW_W      320
#define VIEW_H      168
#define VIEW_PAR    53          /* 320 x 200 on a 4:3 screen */
#define VIEW_FAMILY FAM_FREE
#define VIEW_P1     0
#define VIEW_P2     0
#define VIEW_P3     0
#define VIEW_FG     0
#define SCRIPT_BUF  1024
#define GOLFER_H    48
#define VIEW_AGAIN              /* a text screen is drawn over the picture: net.c's net_again */
void net_again(void);
#endif
/* The Color Computer (src/coco): two programs. The CoCo 3's picture is the
 * GIME's 320 pixels of sixteen colours, 21 of the screen's 25 rows of
 * words; the CoCo 1/2's is PMODE 3's 128 pixels of four colours, 17 of its
 * 24 rows. On both any pixel can be any class's fill (server/internal/coco). */
#ifdef _COCO_BASIC_
#ifdef COCO3
#define VIEW_W      320
#define VIEW_H      168
#define VIEW_PAR    55
#define GOLFER_H    48
#else
#define VIEW_W      128
#define VIEW_H      136
#define VIEW_PAR    109
#define GOLFER_H    40
#define HUD_ROWS    6           /* 32 letters a row: six rows of words under the picture */
#endif
#define VIEW_FAMILY FAM_FREE
#define VIEW_P1     0
#define VIEW_P2     0
#define VIEW_P3     0
#define VIEW_FG     0
#define SCRIPT_BUF  512
#endif
/* The Heathkit H89 (src/h89): the H19 terminal's characters, 64 by 22 of
 * them. The server's card family with cells of two pixels by two, whose
 * patterns are a cell's four quarters: the terminal has those only as
 * white on black, so HELLO names its white classes as the cards' ink and
 * its black ones as their paper (gen/h89/h19tab.h, from the server's
 * internal/h19, which has each class's character too). The words about a
 * shot are a panel of twelve letters beside the picture, a thing a row:
 * the HUD's rows are the screen's own (play.c's HUD_PANEL). */
#ifdef __H89__
#include "h19tab.h"             /* gen/h89: server/cmd/h19gen */
#define VIEW_W      128
#define VIEW_H      44
#define VIEW_PAR    27
#define VIEW_FAMILY FAM_CARD
#define VIEW_P1     2
#define VIEW_P2     2
#define VIEW_P3     14
#define VIEW_FG     H19_INK
#define VIEW_FG2    H19_PAPER
#define SCRIPT_BUF  512
#define GOLFER_H    10
#define PM_BAR_KEPT                     /* the gauge is up, empty, while the aim is ours */
#define HUD_PANEL
#define HUD_ROWS    24
void view_off(void);            /* a screen of words takes the terminal (scr.c) */
void view_frame(void);          /* once a pass: what moves, put where it is now (plat.c) */
#endif
/* The ZX Spectrum (src/zxspectrum): 17 of the screen's 24 rows of cells,
 * two colours a cell; the numbers are gen/zxspectrum/zxtab.h's, from the
 * server's internal/zx. The gauge's zones end where cells do. */
#ifdef __SPECTRUM__
#define VIEW_W      256
#define VIEW_H      136
#define VIEW_PAR    67
#define VIEW_FAMILY FAM_CELL
#define VIEW_P1     8
#define VIEW_P2     8
#define VIEW_P3     0
#define VIEW_FG     0
#define SCRIPT_BUF  512
#define GOLFER_H    32
#define HUD_ROWS    6
#define BAR_G       88
#define BAR_MAX     96
#define BAR_LOW     31
#define BAR_ZERO    104
#endif
/* The NES (src/nes): 18 of the screen's 30 rows of tiles, each pixel its
 * own; a block of two by two tiles has one of four palettes, whose colours
 * and which the server chooses, the dark in all of them. The numbers are
 * the server's internal/nes's; the gauge's zones end where sprites do. */
#ifdef __NES__
#define VIEW_W      256
#define VIEW_H      144
#define VIEW_PAR    73
#define VIEW_FAMILY FAM_TILE
#define VIEW_P1     16
#define VIEW_P2     16
#define VIEW_P3     4
#define VIEW_FG     (1 << C_DARK)
#define SCRIPT_BUF  512
#define GOLFER_H    40
#define HUD_ROWS    6
#define BAR_G       88
#define BAR_MAX     96
#define BAR_LOW     31
#define BAR_ZERO    112
#endif
/* The Sega Master System (src/sms): 17 of the screen's 24 rows of tiles,
 * each pixel its own; the server keeps a picture's different tiles to what
 * the chip has room for. The numbers are the server's internal/sms's. */
#ifdef __SMS__
#define VIEW_W      256
#define VIEW_H      136
#define VIEW_PAR    73
#define VIEW_FAMILY FAM_FREE
#define VIEW_P1     0
#define VIEW_P2     0
#define VIEW_P3     0
#define VIEW_FG     0
#define SCRIPT_BUF  512
#define GOLFER_H    40
#define HUD_ROWS    6
#define BAR_G       88
#define BAR_MAX     96
#define BAR_LOW     31
#define BAR_ZERO    104
#endif
/* The Atari 7800 (src/atari7800): MARIA's 160 by 144 of any class, 18 zones
 * of 8 lines, a row of 40 letters over it and six under it. The numbers
 * are the server's internal/a78's. */
#ifdef __ATARI7800__
#define VIEW_W      160
#define VIEW_H      144
#define VIEW_PAR    109
#define VIEW_FAMILY FAM_FREE
#define VIEW_P1     0
#define VIEW_P2     0
#define VIEW_P3     0
#define VIEW_FG     0
#define SCRIPT_BUF  512
#define GOLFER_H    40
#define HUD_ROWS    6
#define BAR_G       88
#define BAR_MAX     96
#define BAR_LOW     31
#define BAR_ZERO    112
#endif
/* The Challenger 1P (src/osic1p): the characters of its ROM, a cell of the
 * card family each: two pixels by two on the 24x24 screen, a column of
 * eight on the 48x12 (gen/osic1p, from the server's internal/osi). Four
 * rows of 24 letters under the picture, or two of 48: words of their own
 * (play.c's HUD_SHORT). */
#ifdef __OSIC1P__
#include "ositab.h"             /* gen/osic1p: server/cmd/osigen */
#define VIEW_FAMILY FAM_CARD
#define VIEW_P1     CELL_W
#define VIEW_P2     CELL_H
#define VIEW_P3     48
#define VIEW_FG     0
#define SCRIPT_BUF  512
#define GOLFER_H    8
#define HUD_SHORT
#if CELL_W == 1
#define HUD_ROWS    2
#define HUD_COLS    48
#else
#define HUD_ROWS    4
#define HUD_COLS    24
#endif
#endif
#ifndef HUD_ROWS
#define HUD_ROWS    3
#endif
#ifndef HUD_COLS
#define HUD_COLS    SCR_COLS
#endif

/* The IBM PC: three programs from src/msdos (CGA's four colours, the
 * PCjr's and the Tandy 1000's sixteen, VGA's and MCGA's mode 13h), each
 * 320 pixels by 168 rows of any class (a class's fill is the program's
 * own), under a row of words and over three. */
#ifdef __MSDOS__
#define VIEW_W      320
#define VIEW_H      168
#define VIEW_PAR    53          /* 320 x 200 on a 4:3 screen */
#define VIEW_FAMILY FAM_FREE
#define VIEW_P1     0
#define VIEW_P2     0
#define VIEW_P3     0
#define VIEW_FG     0
#define SCRIPT_BUF  1024
#define GOLFER_H    48
#define VIEW_AGAIN              /* a text screen is drawn over the picture: net.c's net_again */
#endif

/* The swing gauge, in rows of the picture. Its height is the square root of
 * the power: a tick every 10% is nearer the next the higher it is, so a soft
 * shot has as much of the gauge as a hard one. Above 100% is the overswing;
 * under the line, where the falling mark is caught late. */
#ifndef BAR_G
#define BAR_G     90            /* rows from the line to 100% */
#define BAR_MAX   99            /* ...to the top: (99/90) squared is 121% */
#define BAR_LOW   30            /* rows under the line */
#define BAR_ZERO  102           /* the line's row */
#endif

extern uint8_t view_sv;         /* the scene held, or coming */
extern uint8_t view_whole;      /* ...all of it */
extern uint8_t view_hdr[];      /* its header (proto.h's SN_*) */

void view_init(void);
void view_begin(uint8_t sv);                    /* a new scene's first bytes follow */
void view_feed(const uint8_t *p, uint8_t n);
void view_show(void);                           /* the picture on, with its words */
void view_blank(void);                          /* the picture is stale: clear it */

void hud_text(uint8_t row, uint8_t col, const char *s);  /* row 0 above, 1 to HUD_ROWS under */
void hud_clear(uint8_t row);

void pm_wipe(void);
void pm_ball(uint16_t x, uint8_t y, uint8_t size, uint8_t sy);
void pm_aim(uint16_t xq, uint8_t row);
void pm_pin(uint16_t x, uint8_t y, uint8_t h);
void pm_golfer(uint8_t pose, uint16_t bx, uint8_t by);
void pm_bar(uint8_t level, uint8_t cursor);
void pm_bar_off(void);

#endif
