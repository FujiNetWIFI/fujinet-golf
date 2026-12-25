/* arcgo -- tools/arcsim's scenarios on FujiNet Go Arcadia Desktop's core
 * instead of MAME (tools/arcsim/arcsim.py runs it with ARCSIM_GO=1).
 *
 *   arcgo IMAGE OUTDIR FUJINET TESTHK [pal] [fast] [wav FILE] < STEPS
 *
 * STEPS: one a line, its numbers in decimal; keys are one mask: the core's
 * key matrix, the stick's bits from bit 32. The machine is stepped a frame
 * at a time against the clock (fast: as it comes). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "arc_internal.h"

static arc_machine_t mach;
static uint8_t image[1 << 20];
static const char *outdir;
static int frames, testhk, recleft;
static FILE *recfile;

static uint8_t peek(int addr) { return arc_machine_peek(&mach, ARC_PEEK_PROG, (uint32_t)addr); }
static void poke(int addr, int val)
{
    /* the cart's RAM is its image's buffer: $0600 and $2900 on */
    if (addr >= 0x1800 && addr < 0x1b00)
        arc_machine_poke(&mach, ARC_PEEK_UVI, (uint32_t)(addr - 0x1800), (uint8_t)val);
    else
        arc_machine_poke(&mach, ARC_PEEK_PROG, (uint32_t)addr, (uint8_t)val);
}

/* record: as tools/arcsim's, as the client reads the cart's tick */
static void on_bus(arc_machine_t *m, void *user, int kind, uint16_t addr, uint8_t data)
{
    static uint8_t now[0x700], key[0x700], last[0x700];
    static const int part[3][2] = { { 0x1800, 0x300 }, { 0x0600, 0x200 }, { 0x2900, 0x200 } };
    int off = 0, i, k;
    (void)m; (void)user; (void)data;
    if (kind != ARC_BUS_MEMR || addr != 0x2c0e || recleft <= 0)
        return;
    for (k = 0; k < 3; k++)
        for (i = 0; i < part[k][1]; i++)
            now[off++] = peek(part[k][0] + i);
    memcpy(key, now, sizeof key);
    memset(key + 0xd0, 0, 0x20);        /* (the time, the input: not the screen's) */
    memset(key + 0xf8, 0, 0x88);
    memset(key + 0x2d0, 0, 0x30);
    if (!memcmp(key, last, sizeof key))
        return;
    memcpy(last, key, sizeof last);
    if (!recfile) {
        char name[600];
        snprintf(name, sizeof name, "%s/play.rec", outdir);
        recfile = fopen(name, "wb");
    }
    if (recfile) {
        uint8_t head[4] = { (uint8_t)frames, (uint8_t)(frames >> 8), (uint8_t)(frames >> 16), 0 };
        fwrite(head, 1, 4, recfile);
        fwrite(now, 1, sizeof now, recfile);
    }
}

static void snap(const char *name)
{
    char file[600];
    FILE *ppm;
    int i;
    snprintf(file, sizeof file, "%s/%s.ppm", outdir, name);
    if (!(ppm = fopen(file, "wb")))
        return;
    fprintf(ppm, "P6\n%d %d\n255\n", ARC_FB_WIDTH, ARC_FB_HEIGHT);
    for (i = 0; i < ARC_FB_WIDTH * ARC_FB_HEIGHT; i++) {
        uint8_t rgb[3] = { (uint8_t)(mach.fb[i] >> 16), (uint8_t)(mach.fb[i] >> 8), (uint8_t)mach.fb[i] };
        fwrite(rgb, 1, 3, ppm);
    }
    fclose(ppm);
    printf("SNAP %s %d\n", name, frames);
}

static void text(void)
{
    static const char glyph[] = " /\\#^|_|::::<><>0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ.,+$%<!?>-:/";
    int row, col;
    for (row = 0; row < 13; row++) {
        printf("TEXT %2d |", row);
        for (col = 0; col < 16; col++)
            putchar(glyph[peek(0x1800 + 16 * row + col) & 0x3f]);
        printf("|\n");
    }
}

static bool fast;
static FILE *wav;
static uint32_t wavlen;

static void frame(void)
{
    static struct timespec due;
    int i;
    arc_machine_run_frame(&mach);
    frames++;
    if (wav) {
        for (i = 0; i < mach.out_frames; i++) {
            float val = mach.out[2 * i];
            int16_t pcm = (int16_t)(val > 1 ? 32767 : val < -1 ? -32767 : val * 32767);
            fwrite(&pcm, 2, 1, wav);
        }
        wavlen += 2u * (uint32_t)mach.out_frames;
    }
    if (recleft > 0 && --recleft == 0 && recfile) {
        fclose(recfile);
        recfile = NULL;
    }
    if (fast)
        return;
    if (!due.tv_sec)
        clock_gettime(CLOCK_MONOTONIC, &due);
    due.tv_nsec += mach.is_pal ? 20000000 : 16666667;
    if (due.tv_nsec >= 1000000000) {
        due.tv_nsec -= 1000000000;
        due.tv_sec++;
    }
    clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &due, NULL);
}
static void run(int count) { while (count-- > 0) frame(); }

static void keys(long long mask)
{
    mach.keys_live = (uint64_t)mask & 0xffffffffu;
    mach.joy_live[0] = (uint8_t)(mask >> 32);
}

static void wavhead(void)
{
    uint32_t num;
    uint16_t half;
    fseek(wav, 0, SEEK_SET);
    fwrite("RIFF", 1, 4, wav); num = 36 + wavlen; fwrite(&num, 4, 1, wav);
    fwrite("WAVEfmt ", 1, 8, wav); num = 16; fwrite(&num, 4, 1, wav);
    half = 1; fwrite(&half, 2, 1, wav); fwrite(&half, 2, 1, wav);
    num = ARC_AUDIO_RATE; fwrite(&num, 4, 1, wav);
    num *= 2; fwrite(&num, 4, 1, wav);
    half = 2; fwrite(&half, 2, 1, wav); half = 16; fwrite(&half, 2, 1, wav);
    fwrite("data", 1, 4, wav); fwrite(&wavlen, 4, 1, wav);
}

int main(int argc, char **argv)
{
    arc_machine_opts_t opts = { 0 };
    arc_fujinet_t *cart;
    char why[160] = "", line[512], word[80];
    size_t len;
    FILE *file;
    int i;

    if (argc < 5) {
        fprintf(stderr, "usage: arcgo IMAGE OUTDIR FUJINET TESTHK [pal] [fast] [wav FILE] < STEPS\n");
        return 2;
    }
    outdir = argv[2];
    testhk = atoi(argv[4]);
    opts.machine = ARC_MACHINE_ARCADIA;
    for (i = 5; i < argc; i++) {
        if (!strcmp(argv[i], "pal")) opts.machine = ARC_MACHINE_ARCADIA_PAL;
        else if (!strcmp(argv[i], "fast")) fast = true;
        else if (!strcmp(argv[i], "wav") && i + 1 < argc) wav = fopen(argv[++i], "wb");
    }
    setvbuf(stdout, NULL, _IOLBF, 0);
    if (!(file = fopen(argv[1], "rb")))
        return perror(argv[1]), 2;
    len = fread(image, 1, sizeof image, file);
    fclose(file);
    cart = arc_fujinet_create();
    if (!cart || arc_fujinet_power_on(cart, image, (uint32_t)len, argv[3], false, why, sizeof why) != 0) {
        fprintf(stderr, "arcgo: %s\n", why);
        return 2;
    }
    opts.cart = arc_fujinet_cart(cart);
    opts.fujinet = cart;
    arc_machine_init(&mach, &opts);
    mach.audio_gain = 1;
    mach.bus_hook = on_bus;
    mach.watch = ARC_WATCH_MEMR;
    if (wav)
        wavhead();

    while (fgets(line, sizeof line, stdin)) {
        char *rest = line, *end;
        long long num[40];
        int count = 0, used = 0;
        char name[80] = "";
        if (sscanf(line, "%79s%n", word, &used) != 1)
            continue;
        rest += used;
        if (!strcmp(word, "snap") || !strcmp(word, "burst")) {
            sscanf(rest, "%79s%n", name, &used);
            rest += used;
        }
        while (count < 40 && (num[count] = strtoll(rest, &end, 10), end != rest)) {
            rest = end;
            count++;
        }
        if (!strcmp(word, "wait")) run((int)num[0]);
        else if (!strcmp(word, "hold")) { keys(num[0]); run((int)num[1]); keys(0); run(6); }
        else if (!strcmp(word, "down")) keys(num[0]);
        else if (!strcmp(word, "up")) keys(0);
        else if (!strcmp(word, "snap")) snap(name);
        else if (!strcmp(word, "burst")) {
            for (i = 0; i < num[0]; i++) {
                char one[100];
                snprintf(one, sizeof one, "%s_%03d", name, i);
                frame();
                snap(one);
            }
        } else if (!strcmp(word, "text")) text();
        else if (!strcmp(word, "record")) recleft = (int)num[0];
        else if (!strcmp(word, "peek")) {
            printf("PEEK %04X:", (int)num[0]);
            for (i = 0; i < num[1]; i++)
                printf(" %02X", peek((int)num[0] + i));
            printf("\n");
        } else if (!strcmp(word, "poke")) {
            for (i = 1; i < count; i++)
                poke((int)num[0] + i - 1, (int)num[i]);
        } else if (!strcmp(word, "until")) {
            for (i = 0; i < num[2] && peek((int)num[0]) != num[1]; i++)
                frame();
            printf("UNTIL %04X %s%02X %d\n", (int)num[0], i < num[2] ? "" : "timeout ", peek((int)num[0]), frames);
        } else if (!strcmp(word, "test")) {
            while (peek(testhk + 1) != 0xc3)
                frame();
            poke(testhk + 2, (int)num[0]);
            poke(testhk + 3, (int)num[1]);
            poke(testhk, 0x5a);
            while (peek(testhk) != 0xa5)
                frame();
            printf("TEST %d\n", frames);
        } else if (!strcmp(word, "reset")) {
            printf("RESET %d\n", frames);
            mach.reset_live = true;
            run(20);
            mach.reset_live = false;
            frame();
        } else {
            fprintf(stderr, "arcgo: no step %s\n", word);
            return 2;
        }
    }
    printf("DONE %d\n", frames);
    if (recfile)
        fclose(recfile);
    if (wav) {
        wavhead();
        fclose(wav);
    }
    arc_fujinet_power_off(cart);
    return 0;
}
