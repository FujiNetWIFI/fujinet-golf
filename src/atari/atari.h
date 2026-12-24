/*
 * atari.h -- where the Atari client keeps the chips and the graphics
 * (golf.cfg; hw.inc is the assembly's copy).
 */
#ifndef ATARI_H
#define ATARI_H

#include <stdint.h>

#ifdef __ATARI5200__
#define GTIA_BASE   0xC000
#define POKEY_BASE  0xE800
#define PMG_ADDR    0x0800
#define PICT_ADDR   0x1010
#define PICT2_ADDR  0x2000      /* the picture's line 102: a 4K boundary */
#define TEXT_ADDR   0x2550
#define HUD_ADDR    0x2910
#define CHB_ROM_PG  0xF8        /* the BIOS's font */
#define RTCLOK_ADDR 0x02        /* the crt0's clock, its low byte */
#else
#define GTIA_BASE   0xD000
#define POKEY_BASE  0xD200
#define PMG_ADDR    0x9800
#define PICT_ADDR   0xA010
#define PICT2_ADDR  0xB000      /* the picture's line 102: a 4K boundary */
#define TEXT_ADDR   0xB550
#define HUD_ADDR    0xB910
#define CHB_ROM_PG  0xE0        /* the OS font */
#define RTCLOK_ADDR 0x14
#endif
#define P_LINES     136
#define P_COLS      160
#define P_TOP       39          /* the picture's first scanline, a player's line index */

#ifdef __ATARI5200__
#define GTIA_PAL    0x0E        /* (NTSC only) */
#else
#define GTIA_PAL    (*(volatile uint8_t *)(GTIA_BASE + 0x14))
#endif
#define GTIA_GRACTL (*(volatile uint8_t *)(GTIA_BASE + 0x1D))
#define POKEY_RANDOM (*(volatile uint8_t *)(POKEY_BASE + 0x0A))

#endif
