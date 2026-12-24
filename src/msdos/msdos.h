/*
 * msdos.h -- what src/msdos's files share. The PC's client is three
 * programs from this one tree (tools/msdos/build.mk):
 *
 *   GOLF.EXE     src/msdos/cga   CGA's mode 4: four colours (and an EGA)
 *   GOLFJR.EXE   src/msdos/jr    the PCjr's and the Tandy 1000's mode 9:
 *                                sixteen colours (-DDOS_JR)
 *   GOLFVGA.EXE  src/msdos/vga   VGA's and MCGA's mode 13h (-DDOS_VGA)
 *
 * GSEL.COM (tools/dos/gsel.asm) types the right one's name; one typed on
 * the wrong machine hands over the same way (plat_chain).
 */
#ifndef MSDOS_H
#define MSDOS_H

#include <stdint.h>

#define CGA_PROG "GOLF"         /* the program any PC runs */
#ifdef DOS_VGA
#define THIS_PROG "GOLFVGA"
#elif defined(DOS_JR)
#define THIS_PROG "GOLFJR"
#else
#define THIS_PROG CGA_PROG
#endif

/* plat.c: the machine */
enum { PAL_CGA, PAL_EGA, PAL_PCJR, PAL_TANDY };     /* who sets the palette */
extern uint8_t plat_pcjr;       /* F000:FFFE is FDh */
extern uint8_t plat_pal;        /* PAL_*: a CGA by INT 10h AH=0Bh; the others'
                                 * palette registers by AH=10h */
uint8_t plat_net_probe(void);   /* something answers INT F5h: FUJINET.SYS,
                                 * or the FujiNet card's ROM */
/* (tools/dossim) our PSP, the paragraph our block of memory ends at, the
 * screen's segment (the PCjr's 16 colours: it must not be in our block),
 * the largest block left after us */
extern uint16_t plat_mem[4];
void plat_restore(void);
void plat_chain(const char *prog);  /* the program typed at DOS's prompt: we end */
/* the same, with a line said first (the PCjr's screen won't fit) */
void plat_to_cga(const char *why);

/* video.c (each program's): the screen */
void video_init(void);          /* the mode, the palette (plat_init); hands
                                 * over if the machine isn't this program's */
void video_frame(void);         /* a jiffy passed (frame_wait) */
void video_picture(void);       /* the picture comes back on the screen
                                 * (view_show): its colours */

/* The timer ticks SND_SUB times a jiffy (plat.c, timer.asm; build.mk says
 * how many: 4 with the speaker, whose noise is a new divisor each tick, 1
 * with the SN76496); each tick the speaker's voice is put on PIT channel 2
 * (spk.c's o_* variables; jr/sn.c keeps them silent). */
#ifndef SND_SUB
#define SND_SUB 1
#endif

/* spk.c (GOLF, GOLFVGA: the speaker), jr/sn.c (GOLFJR: the SN76496) */
void snd_tick(void);            /* the jiffies since: the sounds' steps */
void snd_off(void);

/* input.c */
void input_restore(void);

/* nstrans.c, fbnet.c, fbport.c: the link.
 *
 * Two ways to the FujiNet. FUJINET.SYS's serial port, found and driven by
 * its interrupt (fbport.c): a request is written and its reply gathered on
 * the passes that follow, and fb_busy says one is on its way. Or, where no
 * UART answers (the FujiNet card's ROM on an ISA or PCjr sidecar bus),
 * fujinet-lib's calls through INT F5h, each one waited on: nt_blocking.
 *
 * dos_steady: the game sets it while the swing gauge moves (a swing is
 * timed by the passes being alike). While it is set the joystick's axes
 * are not timed (input.c: buttons and keys only), and on the blocking path
 * nothing is asked of the link (fbnet.c). view.c's pm_bar sets it (a
 * count of passes, which ov_flush runs down). */
void nst_close_quiet(void);     /* the socket closed, before quitting */
void fb_off(void);              /* the serial port given back to FUJINET.SYS */
uint8_t fb_busy(void);          /* a reply is on its way (our own wire) */
uint8_t nt_blocking(void);      /* the link's calls are fujinet-lib's: each waits */
extern uint8_t dos_steady;

/* net.c (VIEW_AGAIN, view.h): the scene sent again, whole (view.c: one too
 * long to have been kept, when the picture comes back) */
void net_again(void);

/* lobby.c */
void lobby_return(void);
void type_in(const char *k);

#endif
