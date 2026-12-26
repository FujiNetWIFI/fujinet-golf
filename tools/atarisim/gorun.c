/*
 * gorun.c -- a rig's script on FujiNet Go's own core in place of asim or
 * MAME: the Atari 800 desktop's (libatari800 with its NetSIO hub) or, built
 * with -DGO52, the 5200 desktop's (atari800's 5200 and its FujiNet
 * cartridge). Both count ANTIC's cycles. The machine runs on the core's own
 * thread at the TV's rate; this watches its frame counter.
 *
 *   gorun   PORT        MAP SCRIPT OUTDIR [DISK.atr]   an 800: its hub listens on
 *                                           PORT for fujinet-pc (which has the
 *                                           disk); with DISK, no FujiNet: a
 *                                           TEST=1 disk, booted from its own drive
 *   gorun52 HOST:PORT   MAP SCRIPT OUTDIR CART.a52   the cartridge dials
 *                                           fujinet-pc's BoIP there
 *
 * The script is asim's (wait, coldstart, joy0, trig0, key, keycode, nokey,
 * shot, poke, peek, until, untilne; @symbol[+n]) or a52sim.py's (wait, snap,
 * press, hold, key, peek, poke, until; bare symbols), whichever the machine's
 * rig has, and
 *   film NAME N    the next N frames: how many differ from the commonest,
 *                  and on which lines (a screen standing still should not);
 *                  the commonest and the first that differs are kept as
 *                  NAME-a and NAME-b
 * Pictures are OUTDIR/NAME.xrgb: width, height (a word each), the pixels.
 * Symbols are MAP's (the linker's). What it does not know it skips.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <ctype.h>

#ifdef GO52
#include "a52session.h"
#include "a52debug.h"
#define SES(f) a52session_##f
#define DBG(f) a52debug_##f
typedef a52session session;
typedef a52debug debugger;
#define FBW A52SESSION_FB_MAX_WIDTH
#define FBH A52SESSION_FB_MAX_HEIGHT
#define PORT(act) A52_TARGET_PORT(0, A52_ACT_##act)
#else
#include "a800session.h"
#include "a800debug.h"
#define SES(f) a800session_##f
#define DBG(f) a800debug_##f
typedef a800session session;
typedef a800debug debugger;
#define FBW A800SESSION_FB_MAX_WIDTH
#define FBH A800SESSION_FB_MAX_HEIGHT
#define PORT(act) A800_TARGET_PORT(0, A800_ACT_##act)
#endif

static session *ses;
static debugger *dbg;
static const char *out;
static struct { char name[48]; unsigned addr; } syms[4096];
static int nsyms;
static uint32_t pix[FBW * FBH];
static int wide, high;

static void nap(long ms)
{
    struct timespec ts = { ms / 1000, (ms % 1000) * 1000000L };
    nanosleep(&ts, NULL);
}

static void frames(long n)
{
    uint64_t end = SES(frame_count)(ses) + (uint64_t)n;
    while (SES(frame_count)(ses) < end)
        nap(2);
}

static unsigned peek(unsigned addr)
{
    uint8_t v = 0;
    DBG(read)(dbg, (uint16_t)addr, &v, 1);
    return v;
}

/* the linker map's exports: "name 00ADDR TYPE", two a line */
static void load_map(const char *path)
{
    FILE *f = fopen(path, "r");
    char line[300], *p, name[80], type[16];
    unsigned addr;
    int on = 0, used;
    if (!f) { perror(path); exit(2); }
    while (fgets(line, sizeof line, f)) {
        if (!strncmp(line, "Exports list by name", 20)) on = 1;
        else if (!strncmp(line, "Exports list by value", 21)) break;
        if (!on) continue;
        for (p = line; sscanf(p, " %79s %x %15s%n", name, &addr, type, &used) == 3 && nsyms < 4096; p += used) {
            snprintf(syms[nsyms].name, sizeof syms[0].name, "%s", name);
            syms[nsyms++].addr = addr;
        }
    }
    fclose(f);
}

/* a number, in hex (asim's addresses) or decimal, or a symbol: @name[+n], name */
static long value(const char *s, int hex)
{
    char name[80];
    const char *plus;
    long off = 0;
    int i;
    if (!*s) return 0;
    if (*s == '@') ++s;
    else if (isdigit((unsigned char)*s) || (hex && isxdigit((unsigned char)*s) && strlen(s) <= 4 && strspn(s, "0123456789abcdefABCDEF") == strlen(s)))
        return strtol(s, NULL, hex ? 16 : 0);
    if ((plus = strchr(s, '+')) != NULL) off = strtol(plus + 1, NULL, 0);
    snprintf(name, sizeof name, "%.*s", plus ? (int)(plus - s) : (int)strlen(s), s);
    for (i = 0; i < nsyms; ++i)
        if (!strcmp(syms[i].name + (syms[i].name[0] == '_'), name) || !strcmp(syms[i].name, name))
            return syms[i].addr + off;
    fprintf(stderr, "no symbol %s\n", name);
    return 0;
}

static int grab(void)
{
    uint64_t serial = 0;
    int par;
    return SES(copy_frame)(ses, pix, &wide, &high, &par, &serial);
}

static void save(const char *name)
{
    char path[600];
    FILE *f;
    uint32_t size[2];
    snprintf(path, sizeof path, "%s/%s.xrgb", out, name);
    if (!(f = fopen(path, "wb"))) { perror(path); exit(3); }
    size[0] = (uint32_t)wide;
    size[1] = (uint32_t)high;
    fwrite(size, 4, 2, f);
    fwrite(pix, 4, (size_t)(wide * high), f);
    fclose(f);
}

static void shot(const char *name)
{
    grab();
    save(name);
}

/* n frames, each held to the commonest of them, line by line */
static void film(const char *name, int n)
{
    static uint32_t *all;
    static int votes[1024];
    int i, j, y, best = 0, differ = 0, lines[FBH], nl = 0;
    uint64_t at;
    size_t size;
    if (n > 1024) n = 1024;
    grab();
    size = (size_t)(wide * high);
    all = realloc(all, (size_t)n * size * 4);
    for (i = 0; i < n; ++i) {
        at = SES(frame_count)(ses);
        while (SES(frame_count)(ses) == at)
            nap(1);
        grab();
        memcpy(all + (size_t)i * size, pix, size * 4);
    }
    for (i = 0; i < n; ++i) {
        votes[i] = 0;
        for (j = 0; j < n; ++j)
            votes[i] += !memcmp(all + (size_t)i * size, all + (size_t)j * size, size * 4);
        if (votes[i] > votes[best]) best = i;
    }
    memset(lines, 0, sizeof lines);
    for (i = 0; i < n; ++i) {
        if (!memcmp(all + (size_t)i * size, all + (size_t)best * size, size * 4)) continue;
        ++differ;
        for (y = 0; y < high; ++y)
            lines[y] += memcmp(all + (size_t)i * size + (size_t)(y * wide), all + (size_t)best * size + (size_t)(y * wide), (size_t)wide * 4) != 0;
    }
    printf("FILM %s: %d of %d frames differ from the commonest; lines:", name, differ, n);
    for (y = 0; y < high; ++y)
        if (lines[y]) { printf(" %d(%d)", y, lines[y]); ++nl; }
    printf("%s\n", nl ? "" : " none");
    fflush(stdout);
    if (differ) {                               /* the commonest and the first that differs: NAME-a, NAME-b */
        char both[300];
        for (i = 0; i < n && !memcmp(all + (size_t)i * size, all + (size_t)best * size, size * 4); ++i)
            ;
        memcpy(pix, all + (size_t)best * size, size * 4);
        snprintf(both, sizeof both, "%s-a", name);
        save(both);
        memcpy(pix, all + (size_t)i * size, size * 4);
        snprintf(both, sizeof both, "%s-b", name);
        save(both);
    }
}

static void stick(const char *dirs)
{
    SES(press)(ses, PORT(UP), strchr(dirs, 'u') != NULL);
    SES(press)(ses, PORT(DOWN), strchr(dirs, 'd') != NULL);
    SES(press)(ses, PORT(LEFT), strchr(dirs, 'l') != NULL);
    SES(press)(ses, PORT(RIGHT), strchr(dirs, 'r') != NULL);
}

static void key(const char *name, int code, int down)
{
#ifdef GO52
    static int held = -1;
    int k = -1;
    if (name) {
        if (isdigit((unsigned char)name[0])) k = A52_KEY_0 + atoi(name) % 10;
        if (!strcmp(name, "13")) k = A52_KEY_START;             /* (a52sim's RETURN) */
        if (!strcmp(name, "27") || !strcmp(name, "*")) k = A52_KEY_STAR;
        if (!strcmp(name, "#")) k = A52_KEY_HASH;
        if (!strcmp(name, "start")) k = A52_KEY_START;
    }
    (void)code;
    if (down && k >= 0) { SES(press)(ses, A52_TARGET_KEY(k), 1); held = k; }
    else if (!down && held >= 0) { SES(press)(ses, A52_TARGET_KEY(held), 0); held = -1; }
#else
    static uint32_t held, heldu;
    uint32_t sym = 0, uni = 0;
    if (name) { uni = !strcmp(name, "space") ? ' ' : (unsigned char)name[0]; sym = uni; }
    if (code == 12) sym = A800_KEYSYM_RETURN, uni = 0;          /* (asim's AKEY codes) */
    if (code == 28) sym = A800_KEYSYM_ESCAPE, uni = 0;
    if (down && sym) { SES(key)(ses, sym, uni, 1); held = sym; heldu = uni; }
    else if (!down && held) { SES(key)(ses, held, heldu, 0); held = 0; }
#endif
}

int main(int argc, char **argv)
{
    SES(paths) paths = { 0 };
    SES(start_opts) opts;
    char cfg[600], data[600], line[512], cmd[32], a1[256], a2[256], a3[64];
    FILE *sf;
    long n, max;
    unsigned addr, val;
    int ne;
    if (argc < 5) { fprintf(stderr, "usage: gorun ADDR MAP SCRIPT OUTDIR [CART]\n"); return 2; }
    load_map(argv[2]);
    out = argv[4];
    snprintf(cfg, sizeof cfg, "%s/go-config", out);
    snprintf(data, sizeof data, "%s/go-data", out);
    paths.config_dir = cfg;
    paths.data_dir = data;
    paths.fujinet_lib = "";                     /* FujiNet is the rig's own fujinet-pc */
    if (!(ses = SES(new)(&paths))) { fprintf(stderr, "no session\n"); return 3; }
    SES(default_opts)(ses, &opts);
    opts.enable_fujinet = 1;                    /* (the link; external: no runtime of its own) */
    opts.enable_audio = 0;
    opts.enable_gamepad = 0;
    opts.external_fujinet = 1;
    opts.fujinet_addr = argv[1];
#ifdef GO52
    opts.cart_path = argc > 5 ? argv[5] : "";
#else
    if (argc > 5) opts.enable_fujinet = opts.external_fujinet = 0;  /* a disk of our own: no FujiNet */
#endif
    if (SES(start)(ses, &opts) != 0) { fprintf(stderr, "start: %s\n", SES(last_error)(ses)); return 3; }
    dbg = DBG(get)(ses);
#ifndef GO52
    if (argc > 5 && a800session_open(ses, argv[5], line, sizeof line) != 0) { fprintf(stderr, "open: %s\n", line); return 3; }
#endif
    if (!(sf = fopen(argv[3], "r"))) { perror(argv[3]); return 2; }
    while (fgets(line, sizeof line, sf)) {
        a1[0] = a2[0] = a3[0] = 0;
        if (sscanf(line, "%31s %255s %255s %63s", cmd, a1, a2, a3) < 1 || cmd[0] == '#') continue;
        if (!strcmp(cmd, "wait")) frames(atol(a1));
        else if (!strcmp(cmd, "coldstart")) SES(power_cycle)(ses);
        else if (!strcmp(cmd, "joy0")) { n = atol(a1); stick(n & 1 ? "u" : n & 2 ? "d" : n & 4 ? "l" : n & 8 ? "r" : ""); }
        else if (!strcmp(cmd, "trig0")) SES(press)(ses, PORT(FIRE), atoi(a1));
#ifdef GO52     /* (a52sim.py's scenario: the game's test hook, inp_hook in src/atari5200/input.c) */
        else if (!strcmp(cmd, "press")) {
            DBG(write)(dbg, (uint16_t)value("inp_hook", 0), 1);
            DBG(write)(dbg, (uint16_t)value("inp_hook_btn", 0), 1);
            frames(3);
            DBG(write)(dbg, (uint16_t)value("inp_hook_btn", 0), 0);
        } else if (!strcmp(cmd, "hold")) {
            n = strcmp(a1, "none") ? (strchr(a1, 'u') ? 1 : 0) | (strchr(a1, 'd') ? 2 : 0) | (strchr(a1, 'l') ? 4 : 0) | (strchr(a1, 'r') ? 8 : 0) : 0;
            DBG(write)(dbg, (uint16_t)value("inp_hook", 0), 1);
            DBG(write)(dbg, (uint16_t)value("inp_hook_dir", 0), (uint8_t)n);
        } else if (!strcmp(cmd, "key")) {
            DBG(write)(dbg, (uint16_t)value("inp_hook", 0), 1);
            DBG(write)(dbg, (uint16_t)value("inp_hook_key", 0), (uint8_t)(isdigit((unsigned char)a1[0]) && a1[1] ? atoi(a1) : a1[0]));
            frames(2);
        }
        else if (!strcmp(cmd, "pad")) { key(a1, 0, 1); frames(8); key(NULL, 0, 0); }
#else
        else if (!strcmp(cmd, "press")) { SES(press)(ses, PORT(FIRE), 1); frames(8); SES(press)(ses, PORT(FIRE), 0); }
        else if (!strcmp(cmd, "hold")) stick(strcmp(a1, "none") ? a1 : "");
        else if (!strcmp(cmd, "key")) key(a1, 0, 1);
        else if (!strcmp(cmd, "keycode")) key(NULL, atoi(a1), 1);
        else if (!strcmp(cmd, "nokey")) key(NULL, 0, 0);
#endif
        else if (!strcmp(cmd, "shot") || !strcmp(cmd, "snap")) shot(a1);
        else if (!strcmp(cmd, "film")) film(a1, atoi(a2));
#ifdef GO52
#define HEX 0
#else
#define HEX 1
#endif
        else if (!strcmp(cmd, "poke")) DBG(write)(dbg, (uint16_t)value(a1, HEX), (uint8_t)strtol(a2, NULL, HEX ? 16 : 0));
        else if (!strcmp(cmd, "peek")) {
            addr = (unsigned)value(a1, HEX);
            n = a2[0] ? strtol(a2, NULL, HEX ? 16 : 0) : 1;
            printf("PEEK %s", a1);
            while (n-- > 0) printf(" %02X", peek(addr++));
            printf("\n");
        } else if (!strcmp(cmd, "until") || !strcmp(cmd, "untilne")) {
            addr = (unsigned)value(a1, HEX);
            val = (unsigned)strtol(a2, NULL, HEX ? 16 : 0);
            max = a3[0] ? atol(a3) : 36000;
            ne = cmd[5] == 'n';
            for (n = 0; n < max && ((peek(addr) == val) == ne); ++n) frames(1);
            printf("%s %s %s: %ld frames\n", cmd, a1, a2, n);
        }
        fflush(stdout);
    }
    fclose(sf);
    SES(stop)(ses);
    SES(free)(ses);
    return 0;
}
