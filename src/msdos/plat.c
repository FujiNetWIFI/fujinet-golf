/*
 * plat.c -- an IBM PC, XT, PCjr or Tandy 1000 (or compatible): start-up,
 * the 60 Hz clock and quitting. FujiBarrage's src/msdos/plat.c (from
 * FujiBlast's and M.U.L.E.'s).
 *
 * The clock is the PIT's channel 0 sped up from 18.2 to 60 Hz. Its
 * interrupt (timer.asm) counts frame_count (the game's jiffies, which time
 * the swing gauge) and vbi_count (the script's clock), steps the speaker,
 * and passes every 3.3rd tick on to the BIOS, so the time of day and the
 * floppy motor still work. A VGA's screen refreshes at 70 Hz, a CGA's at
 * 60: the game's frames are the PIT's either way (plat_hz).
 *
 * The screen is one bitmap (src/msdos/cga, jr, vga): the picture is drawn
 * as it comes, the words once a pass (scr.c's scr_flush, from frame_wait
 * here). The game's loop is one pass a jiffy; when it is behind,
 * frame_wait returns at once and the next pass comes sooner, a few at
 * most, and a long stall (an appkey, a slow network call) is let go, not
 * raced after.
 *
 * Three programs, one a kind of screen (msdos.h): one typed on a machine
 * that is another's hands over by typing that one's name at DOS's prompt
 * and ending (plat_chain). ESC at the title goes back to the FujiNet lobby
 * (lobby.c), the way the FujiNet's other DOS games do.
 */
#ifdef __MSDOS__

#include <string.h>
#include <stdlib.h>
#include <dos.h>
#include <i86.h>
#include <conio.h>
#include "game.h"
#include "plat.h"
#include "scr.h"
#include "input.h"
#include "sound.h"
#include "nstrans.h"
#include "msdos.h"
#include "text.h"
#include "vw.h"

#define CATCH_UP 30             /* jiffies behind: past this (a stall), let them go */
#define MAX_SKIP 4              /* passes in a row that don't wait, at most */
#define PIT_60HZ 19886u         /* 1193182 / 60 */
#define PIT_TICK (PIT_60HZ / SND_SUB)

uint16_t frame_count;
volatile uint8_t vbi_count;     /* the script's clock (timer.asm counts it) */
uint8_t plat_pcjr, plat_pal;
uint16_t plat_mem[4];
uint16_t plat_late;             /* passes that didn't wait (tools/dossim) */
uint8_t plat_mark[2];           /* 3C C3 once we run: tools/dossim finds DGROUP by it */
const char plat_prog[8] = THIS_PROG;    /* which of the three this is (tools/dossim) */
uint8_t dos_steady;             /* msdos.h */
#ifdef STATS                    /* the speed rig's (stats.c, tools/dosrig/86box.sh) */
void stats_init(void);
void stats_out(void);
#endif
static uint16_t seed = 0x1234;
static uint8_t old_mode;

void (__interrupt __far *old_int8)(void);     /* (timer.asm chains to it) */
static void (__interrupt __far *old_int1b)(void);
static void (__interrupt __far *old_int23)(void);
static void (__interrupt __far *old_int24)(void);
static void (__interrupt __far *old_intf5)(void);
/* timer.asm's: the interrupt (SND_SUB ticks a jiffy, the speaker each) */
void __far timer_isr(void);
void timer_setup(void);
uint16_t bios_acc, pit_tick = PIT_TICK;
uint8_t sub_n, snd_sub = SND_SUB;
static uint8_t no_fn, hooked, restored;

static void __interrupt __far no_break(void)
{
}

/* DOS's critical error (INT 24h): retry, rather than DOS's "Abort, Retry,
 * Ignore?" over the game. */
static void __interrupt __far crit_err(union INTPACK r)
{
    r.h.al = 1;
}

/* Without a FujiNet nothing answers INT F5h, and its vector may point
 * anywhere (on the PCjr it is left over from BASIC): every call gets an
 * error instead, so the game says so rather than crashing (and the test
 * scenes, which need no network, still run). What answers is FUJINET.SYS,
 * whose header is at the start of INT F5's segment: a block device with a
 * FAT BPB (attribute 2002h, 6020h or 6002h by release), its own entry
 * points, 1-26 units; loaded high, the segment can be past A000h. Or the
 * FujiNet card's ROM (an ISA or a PCjr sidecar card), which keeps "FUJIROM"
 * at 000Bh there (fujinet-config's system_isa_rom_present). */
static uint8_t have_fujinet(void)
{
    void __far *v = _dos_getvect(0xF5);
    uint16_t seg = FP_SEG(v);
    uint16_t attr;
    uint8_t units;
    if (!v || seg < 0x60)
        return 0;
    if (!_fmemcmp(MK_FP(seg, 0x0B), "FUJIROM", 7))
        return 1;
    attr = *(uint16_t __far *)MK_FP(seg, 4);
    units = *(uint8_t __far *)MK_FP(seg, 10);
    return (attr & 0xA000) == 0x2000
        && *(uint16_t __far *)MK_FP(seg, 6) && *(uint16_t __far *)MK_FP(seg, 8)
        && units && units <= 26;
}

static void __interrupt __far no_fujinet(union INTPACK r)
{
    r.w.ax = 'E';
    r.w.dx = 0;
}

uint8_t plat_net_probe(void)
{
    return !no_fn;
}

static void pit(uint16_t divisor)
{
    _disable();
#ifdef STATS                    /* (mode 2: its count is a clock, stats.c) */
    outp(0x43, divisor ? 0x34 : 0x36);
#else
    outp(0x43, 0x36);           /* channel 0, lo/hi, mode 3 */
#endif
    outp(0x40, divisor & 0xFF);
    outp(0x40, divisor >> 8);
    _enable();
}

/* EGA or VGA: INT 10h AH=12h BL=10h returns BL changed. */
static uint8_t ega_or_vga(void)
{
    union REGS r;
    r.h.ah = 0x12;
    r.h.bl = 0x10;
    int86(0x10, &r, &r);
    return r.h.bl != 0x10;
}

/* A Tandy 1000: F000:C000 holds 21h and FFFF:000E FFh. */
static uint8_t tandy(void)
{
    return *(uint8_t __far *)MK_FP(0xF000, 0xC000) == 0x21
        && *(uint8_t __far *)MK_FP(0xFFFF, 0x000E) == 0xFF;
}

/* The stack's low-water mark: what is unused now is filled with a pattern
 * (tools/dossim's `stack` finds how much stays untouched). */
extern unsigned _STACKLOW;

static void stack_fill(void)
{
    uint8_t here;
    uint8_t *p = (uint8_t *)_STACKLOW;
    while (p < &here - 64)
        *p++ = 0xA5;
}

void plat_init(void)
{
    union REGS r;

    stack_fill();
    r.h.ah = 0x0F;
    int86(0x10, &r, &r);
    old_mode = r.h.al;
    plat_pcjr = *(uint8_t __far *)MK_FP(0xF000, 0xFFFE) == 0xFD;
    plat_pal = plat_pcjr ? PAL_PCJR : ega_or_vga() ? PAL_EGA : tandy() ? PAL_TANDY : PAL_CGA;

    seed ^= *(uint16_t __far *)MK_FP(0x40, 0x6C);   /* the BIOS tick count */
    plat_mem[0] = _psp;         /* our block: from the PSP to its end (its MCB's size) */
    plat_mem[1] = _psp + *(uint16_t __far *)MK_FP(_psp - 1, 3);
    video_init();               /* (hands over here if the machine is another program's) */

    old_int8 = _dos_getvect(0x08);
    old_int1b = _dos_getvect(0x1B);
    old_int23 = _dos_getvect(0x23);
    old_int24 = _dos_getvect(0x24);
    if (!have_fujinet()) {
        no_fn = 1;
        old_intf5 = _dos_getvect(0xF5);
        _dos_setvect(0xF5, no_fujinet);
    }
    _dos_setvect(0x1B, no_break);
    _dos_setvect(0x23, no_break);
    _dos_setvect(0x24, crit_err);
    hooked = 1;
    snd_init();
    _disable();
#ifdef STATS
    stats_init();
#endif
    timer_setup();
    _dos_setvect(0x08, (void (__interrupt __far *)())timer_isr);
    _enable();
    pit(PIT_TICK);
    input_init();
    {
        union REGS q;
        q.h.ah = 0x48;          /* (fails: says how much is left) */
        q.w.bx = 0xFFFF;
        intdos(&q, &q);
        plat_mem[3] = q.w.bx;
    }
    scr_init();
    plat_mark[0] = 0x3C;        /* (any build: tools/dossim) */
    plat_mark[1] = 0xC3;
}

/* Everything back as DOS had it. */
void plat_restore(void)
{
    union REGS r;
    if (restored)
        return;
    restored = 1;
    if (hooked) {
        hooked = 0;
        snd_off();
        fb_off();
        input_restore();
        pit(0);
        _dos_setvect(0x08, old_int8);
        _dos_setvect(0x1B, old_int1b);
        _dos_setvect(0x23, old_int23);
        _dos_setvect(0x24, old_int24);
        if (no_fn)
            _dos_setvect(0xF5, old_intf5);
    }
    r.h.ah = 0;
    r.h.al = old_mode;
    int86(0x10, &r, &r);
}

void plat_quit(void)
{
    nst_close_quiet();
    plat_restore();
    lobby_return();
    exit(0);
}

/* Another program, typed at DOS's prompt as we end (the BIOS's keyboard
 * buffer: lobby.c's type_in), as GSEL.COM starts the game. */
void plat_chain(const char *prog)
{
    static char line[12];
    if (hooked)
        nst_close();
    plat_restore();
    strcpy(line, prog);
    strcat(line, "\r");
    type_in(line);
    exit(0);
}

/* Say why this program can't go on here, in the text mode we came from,
 * and leave the machine to the CGA program. */
void plat_to_cga(const char *why)
{
    unsigned n;
    plat_restore();
    _dos_write(1, (void *)why, strlen(why), &n);    /* (no stdio: it is 4K) */
    _dos_write(1, "\r\n", 2, &n);
    plat_chain(CGA_PROG);
}

/* The title's own line and key (menus.c's PLAT_TITLE): ESC, the lobby. */
void plat_title(void)
{
    centre(22, "ESC: THE LOBBY");
}

uint8_t plat_title_key(uint8_t key)
{
    if (key == KEY_ESC)
        plat_quit();
    return 0;
}

void frame_wait(void)
{
    static uint16_t seen;
    static uint8_t skipped;     /* passes since the last that waited */
    uint16_t d;
    d = *(volatile uint16_t *)&frame_count - seen;
    if (d > CATCH_UP) {         /* a stall (a disk read, an appkey): let it go */
        seen = frame_count - 1;
        d = 1;
    }
#if defined(STATS) && !defined(TEST_SCENES)
    stats_out();
#endif
    seed += frame_count;
    scr_flush();                /* the words written this pass, on the screen */
    ov_flush();                 /* ...and what moved over the picture */
    snd_tick();
    if (d >= 2 && skipped < MAX_SKIP) {
        ++skipped;
        ++seen;                 /* behind: the next pass at once */
        ++plat_late;
    } else {
        skipped = 0;
        while (*(volatile uint16_t *)&frame_count == seen)
            ;                   /* (the timer interrupt counts it) */
        ++seen;
    }
    video_frame();
}

uint8_t plat_rand(void)
{
    seed ^= seed << 7;
    seed ^= seed >> 9;
    seed ^= seed << 8;
    return (uint8_t)seed;
}

uint8_t plat_hz(void)
{
    return 60;
}

#endif
