/* cocoplat.h -- what the CoCo's modules share: the CoCo 1/2 and, with COCO3,
 * the CoCo 3. (Not "coco.h": CMOC's own <coco.h> would win.) */
#ifndef COCOPLAT_H
#define COCOPLAT_H

#include <stdint.h>

/* the direct page the assembly keeps its variables in ($0E00-$0EFF); the
 * link's ring is the page after (src/coco/fixed.asm) */
#define DP_PAGE   0x0E

/* bank.c */
const char *bank_init(void);        /* all RAM, the high core (and art) loaded; 0 or a message */
void boot_text(const char *s);      /* a message on the text screen, before the graphics */

/* plat.c */
void plat_irq_init(void);           /* the IRQ: the field sync */
extern uint8_t kb_rows[8], kb_prev[8];  /* the keyboard matrix, by column (1 = down) */
extern uint8_t kb_q[8], kb_head, kb_tail;
extern uint8_t coco_swap;           /* the CoCo 3's monitor: 1 composite (src/coco/fixed.asm) */
extern uint16_t coco_asked;         /* COCO_ASKED: the question was answered */
#define COCO_ASKED 0xC33C
#ifndef COCO3
extern uint8_t on_three;            /* the CoCo 1/2's program finds itself on a CoCo 3, at 1.79 MHz */
#endif

/* the machine's display (src/coco2/video.c, src/coco3/video.c) */
void video_init(void);
void video_swap(void);              /* CLEAR on a CoCo 3: RGB <-> composite */
uint8_t video_asks(void);           /* 1: this is a CoCo 3 (either program) */
void video_question(void);          /* at start-up on a CoCo 3: which monitor? */

/* the sound (src/coco/sound.c) */
void snd_tick(void);                /* once a pass: what the sound does between frames */
void snd_gate(uint8_t on);          /* the DAC and the mux for sound (0: for the joystick) */
void snd_idle(uint8_t seen);        /* wait for the end of jiffy seen, sounding meanwhile */
void snd_mute_toggle(void);
uint8_t snd_busy(void);             /* a cue is still sounding */

#ifdef COCO3
#define MMU6 (*(volatile uint8_t *)0xFFA6)
#define MMU7 (*(volatile uint8_t *)0xFFA7)
#define ROM_BLOCK 0x3E              /* slot 6's own block: the Disk ROM's copy (DriveWire) */
#define ART_BLOCK 0x37              /* slot 7: the tables, the letters, the sound's */
/* after a bus call: the bit-banger FujiDOS leaves slot 7 at $3F (512K) */
#define ART_BACK() (MMU7 = ART_BLOCK)
#else
#define ART_BACK()
#endif

#endif
