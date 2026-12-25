/*
 * smsrun.c -- the Master System game offline in FujiNet Go SMS's core
 * (~/Workspace/fujinet-go-sms-desktop: libsms_core, the FujiNet cartridge's
 * model with it): the test scenes, the exactness checks, the pictures and
 * the sound, as fast as the host goes (FujiBarrage's tools/smssim/smsrun.c).
 *
 *   smsrun ROM MAP SCENARIO [OUTDIR]
 *
 * $SMSRUN_MODEL picks the console (sms1 default; sms, smspal, sms1pal,
 * smsj: the Japanese one, its YM2413); $SMSRUN_BOIP a FujiNet to talk to
 * (host:port of fujinet-pc's BoIP; default none). The ROM runs as the cart
 * serves a claimed image, with no BIOS. $SMSRUN_THROTTLE=1 runs it in real
 * time (a live game: the server's clock is the wall's). A symbol is a name from MAP
 * (z88dk's), with +n, or a hex address (0x...). The scenario's lines:
 *
 *   wait N                    N frames
 *   until SYM V [N]           frames till the byte at SYM is V (N at most: 3600)
 *   untilne SYM V [N]         ... till it isn't V
 *   poke SYM V...             bytes (decimal or 0x..), on the bus
 *   pokew SYM V               a 16-bit word, little-endian
 *   load SYM FILE             the file's bytes at SYM (on the bus)
 *   peek SYM [N]              N bytes (1), printed in hex
 *   peekw SYM                 a word, printed in decimal
 *   dump FILE [ADDR LEN]      the CPU's 64K as it sees them, to OUTDIR/FILE
 *   cartram FILE H            the cart's RAM, half H (16K), to OUTDIR/FILE
 *   vram FILE                 the 16K of VRAM, the 32 colours, the 11 registers
 *   shot FILE                 the picture (PPM) to OUTDIR/FILE
 *   pad MASK                  pad 1 held (hex: 1 up 2 down 4 left 8 right
 *                             10 button 1, 20 button 2; 0 none)
 *   pause                     the Pause button, a frame
 *   wav FILE                  the sound from here to the end, OUTDIR/FILE
 *                             (48 kHz, 16-bit mono)
 *   serve SYM DIR             test.c's segments on request (FIX_EXTERN):
 *                             when the byte at SYM is 80h|k (k < 32) (run on to
 *                             when the cart's RAM half 0 is in slot 2), DIR/segK.bin
 *                             goes into script[] and its length into
 *                             seg_len, and SYM back to 0
 *   prof LO HI N              N frames, the cycles spent with the PC in
 *                             LO..HI-1 and the times it came in
 *   hist FILE N               N frames, the cycles at each PC (with the
 *                             bank in slot 2: "PC bank cycles" lines)
 *   same FILE K [T]           the screen against the K-th of FILE's (smsgen's
 *                             .shown: 256x192 of the chip's color numbers):
 *                             the pixels that differ, counted; over T of them
 *                             (0) both are kept in OUTDIR as wrong-*.ppm, and
 *                             the run fails at its end (4)
 *   film FILE N SYM LEN       from now on, every N frames: the screen (256x192
 *                             color numbers), then the LEN bytes at SYM as the
 *                             last 32 frames left them, added to OUTDIR/FILE
 *                             (server/cmd/smscheck reads it); N 0 ends
 *   auto SYM V [N]            as until, with button 1 tapped every 90 frames
 *   guard                     the guard's counts so far, printed
 *   regs                      the CPU's registers, printed
 *   echo TEXT                 printed
 *
 * The guard: every byte to the VDP's data port less than 26 CPU cycles after
 * the one before, while the chip draws (the display on, lines 0-191): a real
 * one loses such bytes, the core doesn't. The first few are printed.
 *
 * Exits 0 when the scenario ends; 2 if an `until` runs out; 3 if the guard
 * counted any; 4 if a `same` wasn't.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <time.h>
#include "sms_internal.h"

static sms_machine_t unit;
static sms_cart_t *cart;
static const char *outdir = ".";
static FILE *wavf;
static uint32_t wav_n;
static uint64_t frames;
#define VIS_SIDE 2                      /* (the core's picture: 2 columns of border, 256, 10) */
static void film(void);

/* ---- the map ---- */
typedef struct { char *name; uint16_t place; } sym_t;
static sym_t *syms;
static int nsyms;

static void read_map(const char *path)
{
    FILE *stream = fopen(path, "r");
    char line[512], name[256];
    unsigned arga;
    if (!stream) { perror(path); exit(1); }
    while (fgets(line, sizeof line, stream))
        if (sscanf(line, "%255s = $%x", name, &arga) == 2) {
            syms = realloc(syms, (nsyms + 1) * sizeof *syms);
            syms[nsyms].name = strdup(name);
            syms[nsyms].place = (uint16_t)arga;
            ++nsyms;
        }
    fclose(stream);
}

static uint16_t addr_of(const char *text)
{
    char base[256];
    const char *plus = strchr(text, '+');
    long off = plus ? strtol(plus + 1, NULL, 0) : 0;
    int idx, num = plus ? (int)(plus - text) : (int)strlen(text);
    if (text[0] == '0' && (text[1] == 'x' || text[1] == 'X'))
        return (uint16_t)(strtol(text, NULL, 16) + off);
    snprintf(base, sizeof base, "%.*s", num, text);
    for (idx = 0; idx < nsyms; ++idx)
        if (!strcmp(syms[idx].name, base))
            return (uint16_t)(syms[idx].place + off);
    fprintf(stderr, "smsrun: no symbol %s\n", base);
    exit(1);
}

static const char *name_of(uint16_t arga)
{
    int idx, best = -1;
    static char buf[300];
    for (idx = 0; idx < nsyms; ++idx)
        if (syms[idx].place <= arga && syms[idx].place && (best < 0 || syms[idx].place > syms[best].place) && strncmp(syms[idx].name, "__", 2))
            best = idx;
    snprintf(buf, sizeof buf, "%s+%d", best < 0 ? "?" : syms[best].name, best < 0 ? arga : arga - syms[best].place);
    return buf;
}

/* ---- the guard ---- */
static uint64_t guard_last;
static long guard_hits;
static unsigned long long guard_bytes;
static int guard_least = 9999;

static void guard(sms_machine_t *mach, void *user, int kind, uint16_t addr, uint8_t data)
{
    uint64_t now = mach->cycles;
    int gap = now - guard_last > 9999 ? 9999 : (int)(now - guard_last);
    int line = sms_vdp_beam_vpos(&mach->vdp, now) - (mach->vdp.is_pal ? SMS_VIS_Y0_PAL + 24 : SMS_VIS_Y0_NTSC + 16);
    (void)user;
    (void)kind;
    (void)data;
    guard_last = now;
    ++guard_bytes;
    if (!(mach->vdp.reg[1] & 0x40) || line < 0 || line > 191)
        return;
    if (gap < guard_least)
        guard_least = gap;
    if (gap < 26 && guard_hits++ < 8)
        printf("guard: a byte to %04X after %d cycles, line %d, at %s\n", addr, gap, line, name_of(mach->cpu.pc));
}

static uint8_t peek(uint16_t arga) { return sms_machine_peek(&unit, arga); }
static void poke(uint16_t arga, uint8_t val) { sms_machine_poke(&unit, arga, val); }

/* what the mapper's control (FFFCh) last had: its RAM mirror, DFFCh */
static uint8_t slot2_ctl(void) { return unit.mainram[0x1FFC]; }

/* ---- running ---- */
static char serve_dir[512];
static uint16_t serve_at, serve_script, serve_len;
static int pause_frames;

static void after(void)
{
    ++frames;
    sms_cart_frame(cart);
    if (wavf) {
        int idx;
        for (idx = 0; idx < unit.mix.out_frames; ++idx) {
            float text = (unit.mix.out[2 * idx] + unit.mix.out[2 * idx + 1]) * 0.5f;
            int val = (int)(text * 32767.0f);
            int16_t wave = (int16_t)(val > 32767 ? 32767 : val < -32768 ? -32768 : val);
            fwrite(&wave, 2, 1, wavf);
            ++wav_n;
        }
    }
    unit.mix.out_frames = 0;
    film();
    sms_machine_latch_inputs(&unit);
    if (pause_frames && !--pause_frames)
        unit.pause_live = false;
    if (serve_dir[0] && (peek(serve_at) & 0xE0) == 0x80) {
        uint8_t regnum;
        long args;
        for (args = 0; args < 200000 && slot2_ctl() != 0x08; ++args)
            sms_machine_step_instruction(&unit);   /* (on to the moment the store's half is in) */
        regnum = peek(serve_at);
        if (slot2_ctl() == 0x08 && (regnum & 0xE0) == 0x80) {
            char path[600];
            uint8_t seg[4096];
            size_t num, idx;
            FILE *stream;
            snprintf(path, sizeof path, "%s/seg%d.bin", serve_dir, regnum & 0x7F);
            stream = fopen(path, "rb");
            if (!stream) { perror(path); exit(1); }
            num = fread(seg, 1, sizeof seg, stream);
            fclose(stream);
            for (idx = 0; idx < num; ++idx)
                poke((uint16_t)(serve_script + idx), seg[idx]);
            poke(serve_len, (uint8_t)num);
            poke((uint16_t)(serve_len + 1), (uint8_t)(num >> 8));
            poke(serve_at, 0);
        }
    }
}

static int throttle;

/* the screen as the chip's color numbers */
static void screen(uint8_t *dest)
{
    int col, line_y, side = VIS_SIDE, top = (unit.vdp.fb_height - 192) / 2;
    for (line_y = 0; line_y < 192; ++line_y)
        for (col = 0; col < 256; ++col) {
            uint32_t ptr = unit.vdp.fb[(line_y + top) * SMS_FB_WIDTH + col + side];
            *dest++ = (uint8_t)((ptr >> 22 & 3) | (ptr >> 14 & 3) << 2 | (ptr >> 6 & 3) << 4);
        }
}

static FILE *out(const char *name, const char *mode);
static int film_every, film_left, film_len, film_ring_at, same_wrong;
static uint16_t film_sym;
static uint8_t film_ring[32][256];
static FILE *film_file;

static void film(void)
{
    static uint8_t pic[256 * 192];
    int idx;
    if (!film_every)
        return;
    for (idx = 0; idx < film_len; ++idx)
        film_ring[film_ring_at][idx] = peek((uint16_t)(film_sym + idx));
    film_ring_at = (film_ring_at + 1) & 31;
    if (--film_left)
        return;
    film_left = film_every;
    screen(pic);
    fwrite(pic, 1, sizeof pic, film_file);
    for (idx = 0; idx < 32; ++idx)
        fwrite(film_ring[(film_ring_at + idx) & 31], 1, (size_t)film_len, film_file);
}

static void keep(const char *name, const uint8_t *pic)
{
    FILE *stream = out(name, "wb");
    int idx;
    fprintf(stream, "P6\n256 192\n255\n");
    for (idx = 0; idx < 256 * 192; ++idx) {
        unsigned char rgb[3] = { (pic[idx] & 3) * 85, (pic[idx] >> 2 & 3) * 85, (pic[idx] >> 4 & 3) * 85 };
        fwrite(rgb, 1, 3, stream);
    }
    fclose(stream);
}

static void same(const char *file, long args, long most)
{
    static uint8_t want[256 * 192], have[256 * 192];
    FILE *stream = fopen(file, "rb");
    char name[400];
    const char *base = strrchr(file, '/');
    long idx, wrong = 0, first = -1;
    if (!stream || fseek(stream, args * (long)sizeof want, SEEK_SET) || fread(want, 1, sizeof want, stream) != sizeof want) {
        fprintf(stderr, "smsrun: no picture %ld in %s\n", args, file);
        exit(1);
    }
    fclose(stream);
    screen(have);
    for (idx = 0; idx < 256 * 192; ++idx)
        if (want[idx] != have[idx] && !wrong++)
            first = idx;
    if (wrong > most) {
        ++same_wrong;
        printf("same: %s %ld: %ld pixels differ, the first at %ld,%ld (%02X, not %02X)\n", base ? base + 1 : file, args,
               wrong, first % 256, first / 256, have[first], want[first]);
        snprintf(name, sizeof name, "wrong-%.80s-%ld-have.ppm", base ? base + 1 : file, args);
        keep(name, have);
        snprintf(name, sizeof name, "wrong-%.80s-%ld-want.ppm", base ? base + 1 : file, args);
        keep(name, want);
    }
}
static struct timespec begun;

static void frame(void)
{
    sms_machine_run_frame(&unit);
    after();
    if (throttle) {             /* the frame's moment on the wall clock */
        double rate = unit.vdp.is_pal ? 50.0 : 60.0, due = (double)frames / rate, now;
        struct timespec now_ts;
        clock_gettime(CLOCK_MONOTONIC, &now_ts);
        now = (double)(now_ts.tv_sec - begun.tv_sec) + (double)(now_ts.tv_nsec - begun.tv_nsec) / 1e9;
        if (due > now) {
            struct timespec argd;
            argd.tv_sec = (time_t)(due - now);
            argd.tv_nsec = (long)((due - now - (double)argd.tv_sec) * 1e9);
            nanosleep(&argd, NULL);
        }
    }
}

/* a frame an instruction at a time, each one's cycles to fn(pc) */
static void frame_steps(void (*fn)(uint16_t where, uint8_t bank, uint64_t cyc))
{
    uint64_t frame_was = unit.vdp.frame_count;
    while (unit.vdp.frame_count == frame_was) {
        uint16_t where = unit.cpu.pc;
        uint8_t bank = (slot2_ctl() & 8) ? 0x80 | ((slot2_ctl() >> 2) & 1) : unit.mainram[0x1FFF];
        uint64_t cyc_was = unit.cycles;
        sms_machine_step_instruction(&unit);
        fn(where, bank, unit.cycles - cyc_was);
    }
    after();
}

static uint16_t pr_lo, pr_hi;
static int pr_was;
static uint64_t pr_cyc, pr_in;
static uint64_t *pr_hist;

static void prof_fn(uint16_t where, uint8_t bank, uint64_t cyc)
{
    int in = where >= pr_lo && where < pr_hi;
    (void)bank;
    if (in) {
        pr_cyc += cyc;
        if (!pr_was)
            ++pr_in;
    }
    pr_was = in;
}

static void hist_fn(uint16_t where, uint8_t bank, uint64_t cyc)
{
    pr_hist[(where >= 0x8000 ? (uint32_t)bank << 16 : 0) | where] += cyc;
}

static void wav_close(void)
{
    uint32_t bytes = wav_n * 2, val;
    if (!wavf)
        return;
    fseek(wavf, 0, SEEK_SET);
    fwrite("RIFF", 1, 4, wavf); val = 36 + bytes; fwrite(&val, 4, 1, wavf);
    fwrite("WAVEfmt ", 1, 8, wavf); val = 16; fwrite(&val, 4, 1, wavf);
    { uint16_t high[2] = { 1, 1 }; fwrite(high, 2, 2, wavf); }
    val = SMS_AUDIO_RATE; fwrite(&val, 4, 1, wavf); val = SMS_AUDIO_RATE * 2; fwrite(&val, 4, 1, wavf);
    { uint16_t high[2] = { 2, 16 }; fwrite(high, 2, 2, wavf); }
    fwrite("data", 1, 4, wavf); fwrite(&bytes, 4, 1, wavf);
    fclose(wavf);
    wavf = NULL;
}

static FILE *out(const char *name, const char *mode)
{
    char path[1024];
    FILE *stream;
    snprintf(path, sizeof path, "%s/%s", outdir, name);
    stream = fopen(path, mode);
    if (!stream) { perror(path); exit(1); }
    return stream;
}

static void shot(const char *name)
{
    int wide = SMS_FB_WIDTH, high = unit.vdp.fb_height, idx;
    FILE *stream = out(name, "wb");
    fprintf(stream, "P6\n%d %d\n255\n", wide, high);
    for (idx = 0; idx < wide * high; idx++) {
        uint32_t ptr = unit.vdp.fb[idx];
        unsigned char rgb[3] = { (unsigned char)(ptr >> 16), (unsigned char)(ptr >> 8), (unsigned char)ptr };
        fwrite(rgb, 1, 3, stream);
    }
    fclose(stream);
}

static uint8_t *slurp(const char *path, size_t max, size_t *num)
{
    FILE *stream = fopen(path, "rb");
    uint8_t *argb;
    if (!stream) { perror(path); exit(1); }
    argb = malloc(max);
    *num = fread(argb, 1, max, stream);
    fclose(stream);
    return argb;
}

static sms_model_t model_by_id(const char *ident)
{
    int idx;
    for (idx = 0; idx < SMS_MODEL_COUNT; idx++)
        if (strcmp(sms_models[idx].id, ident) == 0)
            return (sms_model_t)idx;
    fprintf(stderr, "smsrun: no model %s\n", ident);
    exit(1);
}

int main(int argc, char **argv)
{
    char line[2048], why[200];
    const char *model = getenv("SMSRUN_MODEL"), *boip = getenv("SMSRUN_BOIP");
    size_t romlen;
    uint8_t *rom;
    FILE *steps;
    int sames = 0;
    if (argc < 4) {
        fprintf(stderr, "usage: smsrun ROM MAP SCENARIO [OUTDIR]\n");
        return 1;
    }
    if (argc > 4)
        outdir = argv[4];
    read_map(argv[2]);
    rom = slurp(argv[1], 4 << 20, &romlen);
    cart = sms_cart_create();
    if (sms_cart_power_on(cart, rom, (uint32_t)romlen, NULL, boip ? boip : "127.0.0.1:1", true,
                          why, sizeof why) != 0) {
        fprintf(stderr, "smsrun: cart: %s\n", why);
        return 1;
    }
    sms_machine_init(&unit, model_by_id(model ? model : "sms1"), NULL, 0, NULL, false, false, cart);
    unit.bus_hook = guard;
    unit.watch = SMS_WATCH_VRAMW | SMS_WATCH_CRAMW;
    throttle = getenv("SMSRUN_THROTTLE") && atoi(getenv("SMSRUN_THROTTLE"));
    clock_gettime(CLOCK_MONOTONIC, &begun);
    steps = fopen(argv[3], "r");
    if (!steps) { perror(argv[3]); return 1; }
    while (fgets(line, sizeof line, steps)) {
        char cmd[64], arga[512], argb[512], argc_[64];
        int args = sscanf(line, "%63s %511s %511s %63s", cmd, arga, argb, argc_);
        if (args < 1 || cmd[0] == '#')
            continue;
        if (!strcmp(cmd, "wait")) {
            long num = strtol(arga, NULL, 0);
            while (num-- > 0)
                frame();
        } else if (!strcmp(cmd, "until") || !strcmp(cmd, "untilne")) {
            uint16_t place = addr_of(arga);
            uint8_t val = (uint8_t)strtol(argb, NULL, 0);
            long num = args > 3 ? strtol(argc_, NULL, 0) : 3600;
            int unlike = cmd[5] == 'n';
            while (num-- > 0 && ((peek(place) == val) == unlike))
                frame();
            if ((peek(place) == val) == unlike) {
                fprintf(stderr, "smsrun: %s %s %s ran out (frame %llu)\n", cmd, arga, argb,
                        (unsigned long long)frames);
                wav_close();
                return 2;
            }
        } else if (!strcmp(cmd, "poke")) {
            uint16_t place = addr_of(arga);
            char *ptr = strchr(line, ' ');
            ptr = ptr ? strchr(ptr + 1, ' ') : NULL;
            while (ptr && *ptr) {
                char *stop_at;
                long val = strtol(ptr, &stop_at, 0);
                if (stop_at == ptr)
                    break;
                poke(place++, (uint8_t)val);
                ptr = stop_at;
            }
        } else if (!strcmp(cmd, "pokew")) {
            uint16_t place = addr_of(arga);
            long val = strtol(argb, NULL, 0);
            poke(place, (uint8_t)val);
            poke((uint16_t)(place + 1), (uint8_t)(val >> 8));
        } else if (!strcmp(cmd, "load")) {
            size_t num, idx;
            uint16_t place = addr_of(arga);
            uint8_t *argd = slurp(argb, 65536, &num);
            for (idx = 0; idx < num; ++idx)
                poke((uint16_t)(place + idx), argd[idx]);
            free(argd);
        } else if (!strcmp(cmd, "peek")) {
            uint16_t place = addr_of(arga);
            long num = args > 2 ? strtol(argb, NULL, 0) : 1, idx;
            printf("%s:", arga);
            for (idx = 0; idx < num; ++idx)
                printf(" %02X", peek((uint16_t)(place + idx)));
            printf("\n");
        } else if (!strcmp(cmd, "peekw")) {
            uint16_t place = addr_of(arga);
            printf("%s: %u\n", arga, peek(place) | peek((uint16_t)(place + 1)) << 8);
        } else if (!strcmp(cmd, "dump")) {
            FILE *stream = out(arga, "wb");
            long place = args > 3 ? addr_of(argb) : 0, num = args > 3 ? strtol(argc_, NULL, 0) : 65536, idx;
            for (idx = 0; idx < num; ++idx)
                fputc(peek((uint16_t)(place + idx)), stream);
            fclose(stream);
        } else if (!strcmp(cmd, "cartram")) {
            static uint8_t sram[1 << 20];
            FILE *stream = out(arga, "wb");
            long high = strtol(argb, NULL, 0);
            uint32_t num = sms_cart_copy_sram(cart, sram, sizeof sram);
            if (num < sizeof sram) { fprintf(stderr, "smsrun: the SRAM is %u bytes\n", num); return 1; }
            fwrite(sram + 0xF8000 + high * 0x4000, 1, 0x4000, stream);
            fclose(stream);
        } else if (!strcmp(cmd, "vram")) {
            FILE *stream = out(arga, "wb");
            fwrite(unit.vdp.vram, 1, 16384, stream);
            fwrite(unit.vdp.CRAM, 1, 32, stream);
            fwrite(unit.vdp.reg, 1, 11, stream);
            fclose(stream);
        } else if (!strcmp(cmd, "shot")) {
            shot(arga);
        } else if (!strcmp(cmd, "pad")) {
            unit.pad_live[0] = (uint8_t)strtol(arga, NULL, 16);
        } else if (!strcmp(cmd, "pause")) {
            unit.pause_live = true;
            pause_frames = 2;
        } else if (!strcmp(cmd, "wav")) {
            static const uint8_t hdr[44];
            wavf = out(arga, "wb");
            fwrite(hdr, 1, 44, wavf);
        } else if (!strcmp(cmd, "serve")) {
            serve_at = addr_of(arga);
            serve_script = addr_of("_script");
            serve_len = addr_of("_seg_len");
            snprintf(serve_dir, sizeof serve_dir, "%s", argb);
        } else if (!strcmp(cmd, "prof") || !strcmp(cmd, "hist")) {
            long num, idx;
            if (!strcmp(cmd, "prof")) {
                pr_lo = addr_of(arga);
                pr_hi = addr_of(argb);
                num = strtol(argc_, NULL, 0);
            } else {
                pr_hist = calloc(1 << 24, sizeof *pr_hist);
                num = strtol(argb, NULL, 0);
            }
            pr_cyc = pr_in = 0;
            pr_was = 0;
            for (idx = 0; idx < num; ++idx)
                frame_steps(pr_hist ? hist_fn : prof_fn);
            if (pr_hist) {
                FILE *stream = out(arga, "w");
                long spot;
                for (spot = 0; spot < (1 << 24); ++spot)
                    if (pr_hist[spot])
                        fprintf(stream, "%04lX %02lX %llu\n", spot & 0xFFFF, spot >> 16, (unsigned long long)pr_hist[spot]);
                fclose(stream);
                free(pr_hist);
                pr_hist = NULL;
            } else {
                printf("prof %s..%s: %llu cycles over %ld frames, %llu times in\n", arga, argb,
                       (unsigned long long)pr_cyc, num, (unsigned long long)pr_in);
            }
        } else if (!strcmp(cmd, "same")) {
            ++sames;
            same(arga, atol(argb), args > 3 ? atol(argc_) : 0);
        } else if (!strcmp(cmd, "film")) {
            char argd[64] = "0";
            sscanf(line, "%*s %*s %*s %*s %63s", argd);
            film_every = film_left = atoi(argb);
            if (film_file)
                fclose(film_file);
            film_file = film_every ? out(arga, "wb") : NULL;
            film_ring_at = 0;
            if (film_every) {
                film_sym = addr_of(argc_);
                film_len = atoi(argd);
            }
        } else if (!strcmp(cmd, "auto")) {
            uint16_t place = addr_of(arga);
            uint8_t val = (uint8_t)strtol(argb, NULL, 0);
            long num = args > 3 ? strtol(argc_, NULL, 0) : 3600, idx;
            for (idx = 0; idx < num && peek(place) != val; ++idx) {
                unit.pad_live[0] = idx % 90 < 6 ? 0x10 : 0;
                frame();
            }
            unit.pad_live[0] = 0;
            if (peek(place) != val) {
                fprintf(stderr, "smsrun: auto %s %s ran out (frame %llu)\n", arga, argb, (unsigned long long)frames);
                wav_close();
                return 2;
            }
        } else if (!strcmp(cmd, "guard")) {
            printf("guard: %ld of %llu bytes too soon, the least %d cycles\n", guard_hits, guard_bytes, guard_least);
        } else if (!strcmp(cmd, "regs")) {
            printf("PC %04X SP %04X AF %04X BC %04X DE %04X HL %04X IX %04X IY %04X slot2 %02X/%02X\n",
                   unit.cpu.pc, unit.cpu.sp, unit.cpu.af, unit.cpu.bc, unit.cpu.de, unit.cpu.hl, unit.cpu.ix, unit.cpu.iy,
                   slot2_ctl(), unit.mainram[0x1FFF]);
        } else if (!strcmp(cmd, "echo")) {
            printf("%s", line + 5);
        } else {
            fprintf(stderr, "smsrun: what is \"%s\"?\n", cmd);
            return 1;
        }
    }
    wav_close();
    if (film_file)
        fclose(film_file);
    if (sames)
        printf("same: %d screens, %d of them wrong\n", sames, same_wrong);
    printf("guard: %ld of %llu bytes too soon, the least %d cycles\n", guard_hits, guard_bytes, guard_least);
    return guard_hits ? 3 : same_wrong ? 4 : 0;
}
