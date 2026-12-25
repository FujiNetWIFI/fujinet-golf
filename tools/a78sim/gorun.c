/*
 * gorun.c -- a78sim.py's scenario on FujiNet Go Atari 7800's own core (its
 * desktop's libmame_fngo.so) in place of MAME: a78sim.py writes the steps
 * with their numbers, this plays them, 60 (50) frames a second.
 *
 *   gorun SYSTEM IMAGE|- PORT DATADIR STEPS OUTDIR
 *
 * Pictures come out as OUTDIR/raw/NNNN.xrgb (a word each: width, height,
 * then the pixels). FujiNet's BoIP is on PORT.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "fngo_mame.h"

#define SEEN 32
#define KEPT 32

static fngo_mame *core;
static struct { char what[8]; int num[4]; char text[200]; } steps[400];
static int nsteps, at, left, tries, shots, films, every, nseen, seen[SEEN];
static uint8_t past[KEPT][SEEN];
static int npast;
static uint32_t pixels[400 * 400];
static int wide, high;
static const char *out;
static FILE *book, *names;
static uint64_t frames;
static double rate;

static uint8_t peek(int addr)
{
    uint8_t val = 0;
    fngo_mame_read(core, (uint32_t)addr, &val, 1);
    return val;
}

static void take(const char *name)
{
    char path[600];
    FILE *file;
    uint32_t size[2];
    snprintf(path, sizeof path, "%s/raw/%05d.xrgb", out, shots++);
    if (!(file = fopen(path, "wb")))
        exit(3);
    size[0] = (uint32_t)wide;
    size[1] = (uint32_t)high;
    fwrite(size, 4, 2, file);
    fwrite(pixels, 4, (size_t)(wide * high), file);
    fclose(file);
    fprintf(names, "%s\n", name);
    fflush(names);
}

static void pad(const char *keys)
{
    static const struct { char key; const char *tag; uint32_t mask; } field[] = {
        { 'u', ":JOYSTICKS", 0x10 }, { 'd', ":JOYSTICKS", 0x20 }, { 'l', ":JOYSTICKS", 0x40 }, { 'r', ":JOYSTICKS", 0x80 },
        { '1', ":BUTTONS", 0x08 }, { '2', ":BUTTONS", 0x02 }, { 'P', ":CONSOLE", 0x08 }, { 'R', ":CONSOLE", 0x01 },
    };
    size_t idx;
    for (idx = 0; idx < sizeof field / sizeof field[0]; ++idx)
        fngo_mame_ioport_set(core, field[idx].tag, field[idx].mask, strchr(keys, field[idx].key) != NULL);
}

static void on_frame(void *user, const uint32_t *xrgb, int width, int height, uint64_t num, int paced)
{
    static struct timespec due;
    (void)user;
    (void)num;
    if (width * height <= (int)(sizeof pixels / 4)) {
        memcpy(pixels, xrgb, (size_t)(width * height) * 4);
        wide = width;
        high = height;
    }
    ++frames;
    if (!paced)
        return;
    if (!due.tv_sec)
        clock_gettime(CLOCK_MONOTONIC, &due);
    due.tv_nsec += (long)(1e9 / rate);
    if (due.tv_nsec >= 1000000000) {
        due.tv_nsec -= 1000000000;
        ++due.tv_sec;
    }
    clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &due, NULL);
}

static void on_audio(void *user, const int16_t *stereo, int count)
{
    (void)user;
    (void)stereo;
    (void)count;
}

static void on_log(void *user, int channel, const char *text)
{
    (void)user;
    if (channel <= FNGO_LOG_WARNING)
        fputs(text, stderr);
}

/* once a frame (the core calls it oftener) */
static void on_service(void *user)
{
    static uint64_t last;
    uint8_t now[SEEN];
    int idx, val;
    (void)user;
    if (!wide)
        return;
    for (idx = 0; idx < nseen; ++idx)
        now[idx] = peek(seen[idx]);
    if (frames != last || memcmp(now, past[0], (size_t)nseen)) {
        memmove(past[1], past[0], sizeof past - sizeof past[0]);
        memcpy(past[0], now, (size_t)nseen);
        if (npast < KEPT)
            ++npast;
    }
    if (frames == last)
        return;
    last = frames;
    if (every && npast == KEPT && frames % (uint64_t)every == 0) {
        char name[32];
        snprintf(name, sizeof name, "film/%05d", films++);
        take(name);
        for (idx = 0; idx < KEPT; ++idx)
            fwrite(past[idx], 1, (size_t)nseen, book);
    }
    for (;;) {
        const char *what;
        int *num;
        if (left) {
            --left;
            return;
        }
        if (at == nsteps) {
            fngo_mame_stop(core);
            return;
        }
        what = steps[at].what;
        num = steps[at].num;
        if (!strcmp(what, "wait")) {
            left = num[0];
        } else if (!strcmp(what, "until") || !strcmp(what, "over")) {
            val = peek(num[0]);
            if (val == num[1] || (what[0] == 'o' && val > num[1])) {
                tries = 0;
            } else if (tries == num[2]) {
                printf("SAID ran out: %s is %d\n", steps[at].text, val);
                tries = 0;
            } else {
                ++tries;
                return;
            }
        } else if (!strcmp(what, "pad")) {
            pad(steps[at].text);
        } else if (!strcmp(what, "poke")) {
            /* (a write on the bus: fngo_mame_write's does not reach the cartridge) */
            char order[40];
            snprintf(order, sizeof order, "do b!%x=%x", num[0], num[1]);
            if (fngo_mame_debug_command(core, order))
                printf("SAID refused: %s\n", order);
        } else if (!strcmp(what, "peek")) {
            printf("SAID %s", steps[at].text);
            for (idx = 0; idx < num[1]; ++idx)
                printf(" %02X", peek(num[0] + idx));
            printf("\n");
        } else if (!strcmp(what, "snap")) {
            take(steps[at].text);
        } else if (!strcmp(what, "film")) {
            every = num[0];
        } else if (!strcmp(what, "seen")) {
            seen[nseen++] = num[0];
        }
        ++at;
    }
}

int main(int argc, char **argv)
{
    fngo_mame_callbacks calls;
    char path[600], line[400];
    FILE *file;
    int err;
    if (argc != 7)
        return 2;
    out = argv[6];
    rate = strcmp(argv[1], "a7800p") ? 59.92 : 49.86;
    if (!(file = fopen(argv[5], "r")))
        return 2;
    while (fgets(line, sizeof line, file) && nsteps < 400) {
        int *num = steps[nsteps].num, used = 0;
        if (sscanf(line, "%7s %d %d %d %n", steps[nsteps].what, num, num + 1, num + 2, &used) < 4)
            return 2;
        snprintf(steps[nsteps].text, sizeof steps[nsteps].text, "%s", line + used);
        steps[nsteps].text[strcspn(steps[nsteps].text, "\n")] = 0;
        ++nsteps;
    }
    fclose(file);
    snprintf(path, sizeof path, "%s/shots.txt", out);
    names = fopen(path, "w");
    snprintf(path, sizeof path, "%s/film.bin", out);
    book = fopen(path, "wb");
    memset(&calls, 0, sizeof calls);
    calls.frame = on_frame;
    calls.audio = on_audio;
    calls.service = on_service;
    calls.log = on_log;
    if (!names || !book || !(core = fngo_mame_create(&calls, argv[4])))
        return 2;
    snprintf(path, sizeof path, "%s/roms", argv[4]);
    fngo_mame_configure(core, argv[1], "none", path);
    fngo_mame_fujinet_link(core, "127.0.0.1", atoi(argv[3]), 0);
    if (strcmp(argv[2], "-")) {
        uint8_t *image;
        uint32_t size;
        char name[256];
        if (fngo_mame_archive_read(argv[2], ".a78", &image, &size, name, sizeof name))
            return 2;
        fngo_mame_fujinet_boot(core, FNGO_BOOT_STAGED, image, size, NULL);
        fngo_mame_free(image);
    }
    err = fngo_mame_run(core);
    fclose(names);
    fclose(book);
    return err;
}
