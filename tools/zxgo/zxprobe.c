/* zxprobe -- FujiNet Golf's ZX Spectrum tape on the FujiNet Go Spectrum
 * desktop's core (FUSE, the card's own firmware, the in-process FujiNet: the
 * user's play path, paced in real time), driven by a script of steps, the
 * program's state read and written through its map. From FujiBarrage's
 * tools/zxgo/zxprobe.c.
 *
 * usage: zxprobe OUTDIR MAP TAP LIBFUJINET STEPS
 *   OUTDIR gets config/ and data/ (the session's, fresh), probe.txt (the
 *   log), and what the steps write.
 *
 * Steps, one a line (';' a comment):
 *   model NAME           16k 48k plus 128k plus2 plus2a plus3 (power cycles)
 *   boot                 CONFIG: the tape (imported to the SD) in slot 1, booted
 *   wait "TEXT" SECS     the screen (the ROM's and CONFIG's fonts, or the
 *                        game's) has TEXT, else FAIL
 *   key NAME[+NAME] [S]  hold Spectrum keys (SPACE, ENTER, CAPS, SYM, A...)
 *   type "WORD"          its letters, one after another
 *   sleep SECS
 *   dump NAME            NAME.mem: the 64K, now
 *   shot NAME            NAME.ppm
 *   trace NAME SYM...    from here, till `traced`, once a frame: these bytes,
 *                        in NAME.txt (the frame, then them, in decimal)
 *   traced
 *   record NAME          the sound from here, till `silence`: NAME.wav
 *   silence
 *   text                 the screen as text, into probe.txt
 *   peek SYM [N]         N bytes at a symbol (here and below: or SYM+N)
 *   poke SYM VAL...      bytes there
 *   expect SYM VAL...    its bytes are these, else FAIL
 *   until SYM VAL SECS   till its byte is VAL, else FAIL
 *   unless SYM VAL SECS  till it is anything else, else FAIL
 *   scenes DIR           a TEST=1 tape: every scene of DIR (server/cmd/zxgen
 *                        -scenes) decoded, and all that may be on it put on
 *                        it: FAIL if a byte of the picture is not the model's
 *   profile SECS         where the program's time goes, by its map's symbols
 *   profile DIR NUM      ...while it decodes scene NUM of DIR (a TEST=1 tape)
 *   pass
 * At the end: frames the program's interrupt missed (the machine's against
 * its vbi_count), the stack's low-water mark (a RIG=1 or TEST=1 tape).
 */
#include <errno.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "zxdebug.h"
#include "zxsession.h"

/* the host's lock (core/zx/host.c): the machine runs a frame holding it */
void zx_host_lock(void);
void zx_host_unlock(void);

static zxsession *sess;
static zxdebug *dbg;
static const char *outdir;
static FILE *log_file;
static double began;

/* ---- the map ---- */

typedef struct { char name[48]; int addr; } symbol;
static symbol syms[8192];
static int sym_count;

static void load_map(const char *file)
{
    FILE *in = fopen(file, "r");
    char line[512];
    if (!in) {
        fprintf(stderr, "zxprobe: %s: %s\n", file, strerror(errno));
        exit(2);
    }
    while (fgets(line, sizeof line, in) && sym_count < 8192) {
        char name[64];
        unsigned addr;
        if (sscanf(line, "%63s = $%x ;", name, &addr) == 2 && strlen(name) < 48) {
            strcpy(syms[sym_count].name, name);
            syms[sym_count++].addr = (int)addr;
        }
    }
    fclose(in);
}

/* a symbol's address, or that of a byte N after it: SYM+N */
static int find(const char *full)
{
    char name[64];
    snprintf(name, sizeof name, "%s", full);
    char *plus = strchr(name, '+');
    if (plus) {
        *plus = 0;
        int addr = find(name);
        return addr < 0 ? addr : addr + atoi(plus + 1);
    }
    for (int num = 0; num < sym_count; num++)
        if (!strcmp(syms[num].name, name) || (syms[num].name[0] == '_' && !strcmp(syms[num].name + 1, name)))
            return syms[num].addr;
    return -1;
}

static int must(const char *name)
{
    int addr = find(name);
    if (addr < 0) {
        fprintf(stderr, "zxprobe: no %s in the map\n", name);
        exit(2);
    }
    return addr;
}

/* ---- little things ---- */

static double now_s(void)
{
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return now.tv_sec + now.tv_nsec / 1e9;
}

static void sleep_ms(int msec)
{
    struct timespec span = {msec / 1000, (long)(msec % 1000) * 1000000L};
    nanosleep(&span, NULL);
}

static void note(const char *fmt, ...)
{
    va_list args;
    fprintf(log_file, "%8.2f ", now_s() - began);
    va_start(args, fmt);
    vfprintf(log_file, fmt, args);
    va_end(args);
    fputc('\n', log_file);
    fflush(log_file);
}

static void peeks(int addr, void *into, int len)
{
    zxdebug_read(dbg, ZX_SPACE_CPU, (uint32_t)addr, into, len);
}

static uint8_t peek(int addr)
{
    uint8_t val = 0;
    peeks(addr, &val, 1);
    return val;
}

static void poke(int space, int addr, const uint8_t *data, int len)
{
    zx_host_lock();
    for (int spot = 0; spot < len; spot++)
        zxdebug_write(dbg, space, (uint32_t)(addr + spot), data[spot]);
    zx_host_unlock();
}

static void poke1(int addr, uint8_t val)
{
    poke(ZX_SPACE_CPU, addr, &val, 1);
}

static long slurp(const char *file, uint8_t *buf, long max)
{
    FILE *in = fopen(file, "rb");
    long len;
    if (!in)
        return -1;
    len = (long)fread(buf, 1, (size_t)max, in);
    fclose(in);
    return len;
}

/* ---- the screen as text: the ROM's and CONFIG's fonts (the session's), or
 * the game's (server/internal/zx/font8.bin: 64 glyphs from 20h, 4 arrows) ---- */

#define GLYPHS 68
static uint8_t font[GLYPHS][8];

static void game_text(char *out, int room)
{
    uint8_t bits[6144];
    int len = 0;
    peeks(0x4000, bits, sizeof bits);
    for (int row = 0; row < 24; row++) {
        char text[33];
        int last = -1;
        for (int col = 0; col < 32; col++) {
            uint8_t cell[8];
            int blank = 1;
            text[col] = '.';
            for (int line = 0; line < 8; line++) {
                cell[line] = bits[((row & 0x18) << 8) | (line << 8) | ((row & 7) << 5) | col];
                blank &= !cell[line];
            }
            for (int num = 0; num < GLYPHS && !blank; num++)
                if (!memcmp(cell, font[num], 8)) {
                    text[col] = num < 64 ? (char)(0x20 + num) : "^v<>"[num - 64];
                    break;
                }
            if (blank)
                text[col] = ' ';
            else
                last = col;
        }
        text[last + 1] = 0;
        len += snprintf(out + len, room > len ? room - len : 0, "%s\n", text);
    }
}

static int screen_has(const char *text)
{
    static char buf[8192];
    zxsession_screen_text(sess, buf, sizeof buf, 0);
    if (strstr(buf, text))
        return 1;
    game_text(buf, sizeof buf);
    return strstr(buf, text) != NULL;
}

static void print_screen(void)
{
    char buf[8192];
    zxsession_screen_text(sess, buf, sizeof buf, 0);
    note("---- screen (ROM, CONFIG) ----\n%s----", buf);
    game_text(buf, sizeof buf);
    note("---- screen (the game's) ----\n%s----", buf);
}

static int wait_text(const char *text, double secs)
{
    double end = now_s() + secs;
    while (now_s() < end) {
        if (screen_has(text))
            return 1;
        sleep_ms(50);
    }
    return screen_has(text);
}

/* ---- keys ---- */

static int key_target(const char *name)
{
    if (!strcmp(name, "CAPS"))
        return ZX_TARGET_CAPS_SHIFT;
    if (!strcmp(name, "SYM"))
        return ZX_TARGET_SYMBOL_SHIFT;
    /* the joystick in the card's Kempston socket */
    static const char *const stick[] = { "JOYUP", "JOYDOWN", "JOYLEFT", "JOYRIGHT", "JOYFIRE" };
    for (int act = 0; act < ZX_JOY_PER_PORT; act++)
        if (!strcmp(stick[act], name))
            return ZX_TARGET_JOY(0, act);
    for (int row = 0; row < ZX_KEY_ROWS; row++)
        for (int col = 0; col < ZX_KEY_COLS; col++) {
            const char *key = zx_key_name(row, col);
            if (key && !strcmp(key, name))
                return ZX_TARGET_KEY(row, col);
        }
    return -1;
}

static void press(const char *names, double secs)
{
    char buf[64];
    int held[3], count = 0;
    snprintf(buf, sizeof buf, "%s", names);
    for (char *key = buf; key && count < 3;) {
        char *plus = strchr(key, '+');
        if (plus)
            *plus = 0;
        held[count] = key_target(key);
        if (held[count] < 0) {
            note("no key %s", key);
            return;
        }
        count++;
        key = plus ? plus + 1 : NULL;
    }
    for (int num = 0; num < count; num++)
        zxsession_press(sess, held[num], 1);
    sleep_ms((int)(secs * 1000));
    for (int num = count - 1; num >= 0; num--)
        zxsession_press(sess, held[num], 0);
    sleep_ms(100);
}

/* ---- dumps ---- */

static void save(const char *name, const char *ext, const void *data, size_t len)
{
    char file[1024];
    FILE *out;
    snprintf(file, sizeof file, "%s/%s.%s", outdir, name, ext);
    if ((out = fopen(file, "wb"))) {
        fwrite(data, 1, len, out);
        fclose(out);
    }
}

static void dump(const char *name)
{
    static uint8_t mem[65536];
    int wait_at = find("l_frame_wait_00101"), idle = 0;
    for (int tries = 0; tries < 500 && !idle; tries++) {
        zxdebug_cpu cpu;
        zx_host_lock();                 /* (all from one frame's end, the program waiting for it) */
        zxdebug_cpu_get(dbg, &cpu);
        idle = wait_at < 0;             /* (the interrupt just taken: its return address counts too) */
        for (int num = -1; num < (cpu.stack_n ? 1 : 0); num++) {
            int where = num < 0 ? cpu.pc : cpu.stack[num];
            idle |= where >= wait_at && where < wait_at + 12;
        }
        if (!idle && tries == 499)
            note("dump %s: at %04X, from %04X", name, cpu.pc, cpu.stack[0]);
        peeks(0, mem, sizeof mem);
        zx_host_unlock();
        if (!idle)
            sleep_ms(3);
    }
    if (!idle)
        note("dump %s: the program was never idle", name);
    save(name, "mem", mem, sizeof mem);
}

static void shot(const char *name)
{
    static uint32_t dots[ZXSESSION_FB_MAX_WIDTH * ZXSESSION_FB_MAX_HEIGHT];
    uint64_t serial = 0;
    int wide, high;
    char file[1024];
    FILE *out;
    zxsession_copy_frame(sess, dots, &serial);
    zxsession_frame_size(sess, &wide, &high);
    snprintf(file, sizeof file, "%s/%s.ppm", outdir, name);
    if (!(out = fopen(file, "wb")))
        return;
    fprintf(out, "P6\n%d %d\n255\n", wide, high);
    for (int spot = 0; spot < wide * high; spot++) {
        unsigned char rgb[3] = {(unsigned char)(dots[spot] >> 16), (unsigned char)(dots[spot] >> 8), (unsigned char)dots[spot]};
        fwrite(rgb, 1, 3, out);
    }
    fclose(out);
}

/* ---- the frames the program's interrupt had, against the machine's ---- */

static int a_frames;
static volatile int counting, quit;
static long missed, had;

static void *counter(void *arg)
{
    (void)arg;
    uint8_t last = 0;
    uint64_t last_machine = 0;
    int primed = 0;
    while (!quit) {
        sleep_ms(4);
        if (!counting) {
            primed = 0;
            continue;
        }
        zx_host_lock();
        uint8_t now = peek(a_frames);
        uint64_t machine = zxsession_frame_count(sess);
        zx_host_unlock();
        if (primed) {
            long ran = (long)(machine - last_machine), ours = (uint8_t)(now - last);
            if (ran > ours + 1)         /* (one may fall between the two readings) */
                missed += ran - ours;
            had += ours;
        }
        primed = 1;
        last = now;
        last_machine = machine;
    }
    return NULL;
}

/* ---- the sound: the machine's, pulled as a sound card would pull it ---- */

#define RATE ZXSESSION_AUDIO_RATE
static int16_t *taken;
static volatile int taken_n, taken_max, recording;

static void *recorder(void *arg)
{
    static float buf[RATE / 5 * 2];
    double from = now_s();
    long asked = 0;
    (void)arg;
    while (!quit) {
        sleep_ms(5);
        long due = (long)((now_s() - from) * RATE) - asked;
        if (due <= 0)
            continue;
        if (due > RATE / 5)
            due = RATE / 5;
        asked += due;
        memset(buf, 0, sizeof buf);
        zxsession_render_audio(sess, buf, (int)due);
        for (long spot = 0; spot < due && recording && taken_n < taken_max; spot++) {
            float val = (buf[spot * 2] + buf[spot * 2 + 1]) * 16000;
            taken[taken_n++] = (int16_t)(val > 32767 ? 32767 : val < -32767 ? -32767 : val);
        }
    }
    return NULL;
}

static void record(void)
{
    if (!taken) {
        taken_max = RATE * 120;
        taken = malloc((size_t)taken_max * 2);
    }
    taken_n = 0;
    recording = 1;
}

static void silence(const char *name)
{
    recording = 0;
    sleep_ms(20);
    uint32_t size = (uint32_t)taken_n * 2;
    uint32_t head[11] = {0x46464952, size + 36, 0x45564157, 0x20746D66, 16, 0x00010001, RATE, RATE * 2, 0x00100002,
                         0x61746164, size};
    char file[1024];
    FILE *out;
    snprintf(file, sizeof file, "%s/%s.wav", outdir, name);
    if ((out = fopen(file, "wb"))) {
        fwrite(head, 1, sizeof head, out);
        fwrite(taken, 1, size, out);
        fclose(out);
    }
}

/* ---- a trace: some bytes, once a frame ---- */

static int traced_at[16], traced_n;
static volatile int tracing;
static FILE *trace_file;

static void *tracer(void *arg)
{
    uint64_t last = 0;
    (void)arg;
    while (!quit) {
        sleep_ms(2);
        if (tracing != 1) {
            if (tracing == 2)
                tracing = 0;
            continue;
        }
        zx_host_lock();
        uint64_t now = zxsession_frame_count(sess);
        if (now != last) {
            fprintf(trace_file, "%llu", (unsigned long long)now);
            for (int num = 0; num < traced_n; num++)
                fprintf(trace_file, " %d", peek(traced_at[num]));
            fputc('\n', trace_file);
            last = now;
        }
        zx_host_unlock();
    }
    return NULL;
}

/* ---- the scenes: src/zxspectrum/ztest.c's hook ---- */

#define PIC_CELLS (17 * 32)
#define CLEAN     0xE800
#define CLEAN_LEN (PIC_CELLS * 9)
#define SAID      19

static int go(int code, int limit_ms)
{
    int hook = must("ztest_go");
    double end = now_s() + limit_ms / 1000.0;
    poke1(hook, (uint8_t)code);
    while (peek(hook)) {
        if (now_s() > end)
            return 0;
        sleep_ms(1);
    }
    return 1;
}

/* the picture on the screen as the clean one is kept: cells, then colours */
static void shown(uint8_t *out)
{
    static uint8_t mem[6912];
    peeks(0x4000, mem, sizeof mem);
    for (int row = 0; row < 17; row++)
        for (int col = 0; col < 32; col++) {
            int spot = row * 32 + col, down = row + 1;
            for (int line = 0; line < 8; line++)
                out[spot * 8 + line] = mem[(down & 0x18) << 8 | line << 8 | (down & 7) << 5 | col];
            out[PIC_CELLS * 8 + spot] = mem[6144 + down * 32 + col];
        }
}

static int differ(const char *what, int num, int turn, const uint8_t *got, const uint8_t *want)
{
    int bad = 0, first = -1;
    for (int spot = 0; spot < CLEAN_LEN; spot++)
        if (got[spot] != want[spot]) {
            if (first < 0)
                first = spot;
            bad++;
        }
    if (bad) {
        int cell = first < PIC_CELLS * 8 ? first / 8 : first - PIC_CELLS * 8;
        note("scene %03d.%d: %s: %d bytes differ, the first in cell %d,%d (%s %d): %02X, not %02X", num, turn, what,
             bad, cell % 32, cell / 32, first < PIC_CELLS * 8 ? "line" : "colour", first % 8, got[first], want[first]);
        char name[64];
        snprintf(name, sizeof name, "bad-%03d-%d", num, turn);
        save(name, "got", got, CLEAN_LEN);
    }
    return bad;
}

static int scenes(const char *dir)
{
    static uint8_t scene[4096], clean[CLEAN_LEN], things[16 * (SAID + CLEAN_LEN)], got[CLEAN_LEN];
    int num, turns = 0, bad = 0, slowest = 0, total = 0;
    int a_took = must("ztest_took"), a_len = must("ztest_len"), a_at = must("ztest_at"), a_way = must("ztest_way");
    for (num = 0;; num++) {
        char file[1024];
        long len, more;
        snprintf(file, sizeof file, "%s/%03d.scene", dir, num);
        if ((len = slurp(file, scene, sizeof scene)) < 0)
            break;
        snprintf(file, sizeof file, "%s/%03d.clean", dir, num);
        if (slurp(file, clean, sizeof clean) != CLEAN_LEN)
            return 0;
        uint8_t size[2] = {(uint8_t)len, (uint8_t)(len >> 8)};
        poke(ZX_SPACE_CARD, 0xD0 * 4096, scene, (int)len);
        poke(ZX_SPACE_CPU, a_len, size, 2);
        if (!go(1, 5000)) {
            note("scene %03d: the program never came back", num);
            return 0;
        }
        int took = peek(a_took);
        total += took;
        if (took > slowest)
            slowest = took;
        if (!peek(must("view_whole"))) {
            note("scene %03d: not whole", num);
            bad++;
        }
        peeks(CLEAN, got, PIC_CELLS * 8);
        peeks(CLEAN + 0x1100, got + PIC_CELLS * 8, PIC_CELLS);
        bad += differ("kept", num, 0, got, clean);
        shown(got);
        bad += differ("shown", num, 0, got, clean);
        snprintf(file, sizeof file, "%s/%03d.things", dir, num);
        more = slurp(file, things, sizeof things);
        for (long spot = 0; spot + SAID + CLEAN_LEN <= more; spot += SAID + CLEAN_LEN) {
            int turn = (int)(spot / (SAID + CLEAN_LEN)) + 1;
            poke(ZX_SPACE_CPU, a_at, things + spot, SAID);
            poke1(a_way, (uint8_t)((num + turn) & 1));
            if (!go(2, 3000) || (turn == 3 && num % 8 == 0 && !go(3, 5000))) {
                note("scene %03d.%d: the program never came back", num, turn);
                return 0;
            }
            shown(got);
            if (differ("things", num, turn, got, things + spot + SAID))
                bad++;
            turns++;
        }
        if (bad > 20)
            break;
    }
    note("SCENES %d scenes and %d sets of things on them: %d wrong; a scene took %.1f frames, %d at most", num, turns,
         bad, num ? (double)total / num : 0, slowest);
    return num > 0 && !bad;
}

/* ---- the profile: the debugger's trace ring (every instruction, with its
 * T-states since power-on), each instruction's time charged to the code
 * symbol at or below its PC; the interrupt's (from the JP at FDFDh to its
 * RETI) apart ---- */

typedef struct { int sym; uint64_t time, count; } charged;

static int by_time(const void *one, const void *two)
{
    const charged *left = one, *right = two;
    return left->time < right->time ? 1 : left->time > right->time ? -1 : 0;
}

static int code_at(int addr)
{
    static int16_t *cache;
    int best = -1;
    if (!cache) {
        cache = malloc(65536 * sizeof *cache);
        for (int spot = 0; spot < 65536; spot++)
            cache[spot] = -2;
    }
    if (cache[addr] != -2)
        return cache[addr];
    for (int num = 0; num < sym_count; num++)
        if (syms[num].addr <= addr && syms[num].addr >= 0x6000 && strncmp(syms[num].name, "__", 2) &&
            (best < 0 || syms[num].addr > syms[best].addr))
            best = num;
    return cache[addr] = (int16_t)best;
}

static void profile(double secs, int hook)
{
    static zxdebug_trace ring[65536];
    static charged spent[2][8192];
    uint64_t sum[2] = {0, 0}, last = 0, lost = 0;
    zxdebug_trace prev = {0};
    int have_prev = 0, isr = 0, done = 0;
    double end = now_s() + secs;
    memset(spent, 0, sizeof spent);
    zxdebug_attach(dbg);
    zxdebug_trace_clear(dbg);
    zxdebug_trace_enable(dbg, 1);
    for (int tries = 0; tries < 400 && !zxdebug_is_stopped(dbg); tries++)
        sleep_ms(5);                    /* (attach stops it; resume only runs a stopped machine) */
    if (hook)
        poke1(hook, 1);
    zxdebug_resume(dbg);
    while (!done) {
        sleep_ms(4);
        done = now_s() > end || (hook && !peek(hook));
        int want = 8192, count;
        for (;;) {
            count = zxdebug_trace_read(dbg, ring, want);
            if (count < want || want == 65536 || (count && ring[count - 1].cycles <= last))
                break;
            want *= 2;
        }
        if (count && last && ring[count - 1].cycles > last) {
            lost++;                     /* (the ring went round between two readings) */
            have_prev = 0;
        }
        for (int spot = count - 1; spot >= 0; spot--) {
            zxdebug_trace *now = &ring[spot];
            if (now->cycles <= last)
                continue;
            if (have_prev && now->cycles - prev.cycles < 100000) {
                int sym = code_at(prev.pc);
                if (sym >= 0) {
                    spent[isr][sym].sym = sym;
                    spent[isr][sym].time += now->cycles - prev.cycles;
                    spent[isr][sym].count++;
                }
                sum[isr] += now->cycles - prev.cycles;
                if (prev.bytes[0] == 0xED && prev.bytes[1] == 0x4D)
                    isr = 0;
            }
            if (now->pc == 0xFDFD)
                isr = 1;
            prev = *now;
            have_prev = 1;
            last = now->cycles;
        }
    }
    zxdebug_trace_enable(dbg, 0);
    zxdebug_detach(dbg);
    note("PROFILE main %llu T, interrupt %llu T, readings that lost some %llu", (unsigned long long)sum[0],
         (unsigned long long)sum[1], (unsigned long long)lost);
    for (int which = 0; which < 2; which++) {
        qsort(spent[which], 8192, sizeof spent[which][0], by_time);
        for (int num = 0; num < (which ? 10 : 40) && spent[which][num].time; num++)
            note("  %-5s %5.1f%% %10llu T %8llu  %s", which ? "isr" : "main",
                 100.0 * spent[which][num].time / (sum[which] + 1), (unsigned long long)spent[which][num].time,
                 (unsigned long long)spent[which][num].count, syms[spent[which][num].sym].name);
    }
}

static int profile_scene(const char *dir, int num)
{
    static uint8_t scene[4096];
    char file[1024];
    snprintf(file, sizeof file, "%s/%03d.scene", dir, num);
    long len = slurp(file, scene, sizeof scene);
    if (len < 0)
        return 0;
    uint8_t size[2] = {(uint8_t)len, (uint8_t)(len >> 8)};
    poke(ZX_SPACE_CARD, 0xD0 * 4096, scene, (int)len);
    poke(ZX_SPACE_CPU, must("ztest_len"), size, 2);
    profile(20, must("ztest_go"));
    note("scene %03d: %ld bytes, %d frames", num, len, peek(must("ztest_took")));
    return 1;
}

/* ---- booting ---- */

static void arg_text(const char *line, char *out, int room)
{
    while (*line == ' ' || *line == '\t')
        line++;
    int quoted = *line == '"', len = 0;
    if (quoted)
        line++;
    while (*line && len < room - 1 && (quoted ? *line != '"' : (*line != ' ' && *line != '\t' && *line != '\n')))
        out[len++] = *line++;
    out[len] = 0;
}

static const char *after_text(const char *line)
{
    while (*line == ' ' || *line == '\t')
        line++;
    if (*line == '"') {
        line++;
        while (*line && *line != '"')
            line++;
        if (*line)
            line++;
    } else
        while (*line && *line != ' ' && *line != '\t')
            line++;
    return line;
}

/* the tape's program, the fourth block: the first 32 bytes of it, to know that
 * it is there (that its interrupt counts says that all of it is) */
static uint8_t image[32];
static int image_at;

static int read_tap(const char *file)
{
    static uint8_t tape[65536];
    long len = slurp(file, tape, sizeof tape), spot = 0;
    int start = 0;
    for (int num = 0; spot + 2 <= len; num++) {
        long size = tape[spot] | tape[spot + 1] << 8;
        const uint8_t *body = tape + spot + 2;
        if (num == 2)
            start = body[14] | body[15] << 8;
        if (num == 3) {
            if (size < 34)
                return 0;
            memcpy(image, body + 1, 32);
            image_at = start;
            return start != 0;
        }
        spot += 2 + size;
    }
    return 0;
}

/* the lobby's appkeys (creator 1, app 1): the name (key 0), the room (golf's
 * key, 14h); written once the tape is in slot 1 (a FujiNet/ folder would come
 * first in the list, and CONFIG takes the slot's file by its place). An empty
 * variable: no such key. */
static void appkey(const char *sdcard, const char *key, const char *env, const char *otherwise)
{
    const char *val = getenv(env);
    char file[1024];
    FILE *out;
    if (!val)
        val = otherwise;
    snprintf(file, sizeof file, "%s/FujiNet/%s.key", sdcard, key);
    if (!*val) {
        unlink(file);
        return;
    }
    if ((out = fopen(file, "w"))) {
        fputs(val, out);
        fclose(out);
    }
}

static void appkeys(void)
{
    const char *sdcard = zxsession_sd_path(sess);
    char dir[1024];
    snprintf(dir, sizeof dir, "%s/FujiNet", sdcard);
    mkdir(dir, 0755);
    appkey(sdcard, "00010100", "NAME", "ZX");
    appkey(sdcard, "00010114", "ROOM", "tcp://127.0.0.1:9914/?table=dev1");
}

static int boot(void)
{
    if (!wait_text("Host Slots", 40))
        return 0;
    sleep_ms(1000);
    press("ENTER", 0.15);
    if (!wait_text("golf.tap", 30))
        return 0;
    sleep_ms(3000);
    /* the bar (a yellow paper) on row 3, the tape's, under the list's header:
     * a key while CONFIG still reads the folder is lost */
    for (int tries = 0;; tries++) {
        uint8_t row2 = peek(0x5800 + 2 * 32 + 1), row3 = peek(0x5800 + 3 * 32 + 1);
        if (((row3 >> 3) & 7) == 6 && ((row2 >> 3) & 7) != 6)
            break;
        if (tries == 8)
            return 0;
        press("CAPS+6", 0.15);
        sleep_ms(1000);
    }
    press("ENTER", 0.15);
    if (!wait_text("Put it in which slot?", 20))
        return 0;
    sleep_ms(1000);
    press("ENTER", 0.15);
    if (!wait_text("Back to the hosts", 20))
        return 0;
    appkeys();
    sleep_ms(1000);
    press("CAPS+SPACE", 0.3);
    if (!wait_text("Boot slot 1", 20))
        return 0;
    sleep_ms(1000);
    press("CAPS+SPACE", 0.3);
    for (int tries = 0, moves = 0; tries < 900; tries++) {
        uint8_t have[32], was = peek(a_frames);
        sleep_ms(100);
        peeks(image_at, have, sizeof have);
        moves = !memcmp(have, image, sizeof have) && peek(a_frames) != was ? moves + 1 : 0;
        if (moves == 4)
            return 1;
    }
    return 0;
}

static int machine_by_name(const char *name)
{
    static const char *const names[ZX_MACHINE_COUNT] = {"16k", "48k", "plus", "128k", "plus2", "plus2a", "plus3"};
    for (int num = 0; num < ZX_MACHINE_COUNT; num++)
        if (!strcmp(name, names[num]))
            return num;
    return -1;
}

/* ---- steps ---- */

static int run(const char *steps)
{
    FILE *in = fopen(steps, "r");
    char line[512], recorded[256] = "sound";
    int number = 0;
    if (!in) {
        note("FAIL: %s: %s", steps, strerror(errno));
        return 1;
    }
    while (fgets(line, sizeof line, in)) {
        char *step = line, text[256];
        number++;
        while (*step == ' ' || *step == '\t')
            step++;
        if (!*step || *step == ';' || *step == '\n')
            continue;
        step[strcspn(step, "\n")] = 0;
        note("> %s", step);
        char *rest = step + strcspn(step, " ");
        int len = (int)(rest - step);
#define IS(word) (len == (int)strlen(word) && !strncmp(step, word, len))
        if (IS("model")) {
            arg_text(rest, text, sizeof text);
            int machine = machine_by_name(text);
            if (machine < 0) {
                note("FAIL line %d: no machine %s", number, text);
                return 1;
            }
            counting = 0;
            zxsession_set_int(sess, "enable_gamepad", 0);   /* (a restart reads the store again) */
            zxsession_set_int(sess, "enable_audio", 0);
            zxsession_set_int(sess, "machine", machine);
            zxsession_restart(sess);
        } else if (IS("boot")) {
            if (!boot()) {
                note("FAIL line %d: no boot", number);
                print_screen();
                return 1;
            }
            counting = 1;
            note("booted");
        } else if (IS("wait")) {
            arg_text(rest, text, sizeof text);
            double secs = atof(after_text(rest));
            if (!wait_text(text, secs)) {
                note("FAIL line %d: no \"%s\" after %.0f s", number, text, secs);
                print_screen();
                return 1;
            }
        } else if (IS("key")) {
            arg_text(rest, text, sizeof text);
            double secs = atof(after_text(rest));
            press(text, secs > 0 ? secs : 0.15);
        } else if (IS("type")) {
            arg_text(rest, text, sizeof text);
            for (const char *key = text; *key; key++) {
                char one[2] = {*key, 0};
                press(one, 0.12);
            }
        } else if (IS("sleep")) {
            sleep_ms((int)(atof(rest) * 1000));
        } else if (IS("dump")) {
            arg_text(rest, text, sizeof text);
            dump(text);
        } else if (IS("shot")) {
            arg_text(rest, text, sizeof text);
            shot(text);
        } else if (IS("trace")) {
            char file[1024], name[64];
            int used;
            arg_text(rest, text, sizeof text);
            snprintf(file, sizeof file, "%s/%s.txt", outdir, text);
            if (tracing || !(trace_file = fopen(file, "w")))
                return 1;
            traced_n = 0;
            for (const char *from = after_text(rest); sscanf(from, "%63s%n", name, &used) == 1 && traced_n < 16; from += used)
                if ((traced_at[traced_n++] = find(name)) < 0) {
                    note("FAIL line %d: no symbol %s", number, name);
                    return 1;
                }
            tracing = 1;
        } else if (IS("traced")) {
            tracing = 2;
            while (tracing)
                sleep_ms(1);
            fclose(trace_file);
        } else if (IS("record")) {
            arg_text(rest, recorded, sizeof recorded);
            record();
        } else if (IS("silence")) {
            silence(recorded);
        } else if (IS("text")) {
            print_screen();
        } else if (IS("peek")) {
            char name[64], hex[256];
            int count = 1, addr, used = 0;
            if (sscanf(rest, "%63s %d", name, &count) < 1 || (addr = find(name)) < 0) {
                note("FAIL line %d: no symbol", number);
                return 1;
            }
            for (int spot = 0; spot < count && spot < 64; spot++)
                used += snprintf(hex + used, sizeof hex - (size_t)used, "%02X ", peek(addr + spot));
            note("PEEK %s: %s", name, hex);
        } else if (IS("poke")) {
            char name[64];
            int addr, used = 0;
            unsigned val;
            if (sscanf(rest, "%63s%n", name, &used) < 1 || (addr = find(name)) < 0) {
                note("FAIL line %d: no symbol", number);
                return 1;
            }
            for (char *from = rest + used; sscanf(from, "%i%n", (int *)&val, &used) == 1; from += used)
                poke1(addr++, (uint8_t)val);
        } else if (IS("expect")) {
            char name[64];
            int addr, used = 0, val, off = 0;
            if (sscanf(rest, "%63s%n", name, &used) < 1 || (addr = find(name)) < 0) {
                note("FAIL line %d: no symbol", number);
                return 1;
            }
            for (char *from = rest + used; sscanf(from, "%i%n", &val, &used) == 1; from += used, off++)
                if (peek(addr + off) != (uint8_t)val) {
                    note("FAIL line %d: %s+%d is %02X, not %02X", number, name, off, peek(addr + off), (uint8_t)val);
                    return 1;
                }
        } else if (IS("until") || IS("unless")) {
            char name[64];
            int addr, val;
            double secs;
            if (sscanf(rest, "%63s %i %lf", name, &val, &secs) != 3 || (addr = find(name)) < 0) {
                note("FAIL line %d: until SYM VAL SECS", number);
                return 1;
            }
            double end = now_s() + secs;
            int other = IS("unless");
            while ((peek(addr) != (uint8_t)val) != other) {
                if (now_s() > end) {
                    note("FAIL line %d: %s is %02X after %.0f s", number, name, peek(addr), secs);
                    print_screen();
                    return 1;
                }
                sleep_ms(2);
            }
        } else if (IS("scenes")) {
            arg_text(rest, text, sizeof text);
            if (!scenes(text)) {
                note("FAIL line %d: the scenes", number);
                return 1;
            }
        } else if (IS("profile")) {
            int num = 0;
            arg_text(rest, text, sizeof text);
            if (sscanf(after_text(rest), "%d", &num) == 1) {
                if (!profile_scene(text, num)) {
                    note("FAIL line %d: no scene", number);
                    return 1;
                }
            } else
                profile(atof(text), 0);
        } else if (IS("pass")) {
            break;
        } else {
            note("FAIL line %d: what is \"%s\"?", number, step);
            return 1;
        }
    }
    fclose(in);
    return 0;
}

static void finish(void)
{
    /* the stack's room, painted A5h at the start */
    enum { LOW = 0xFB20, TOP = 0xFDFD };
    uint8_t room[TOP - LOW];
    int free_now = 0;
    peeks(LOW, room, sizeof room);
    while (free_now < (int)sizeof room && room[free_now] == 0xA5)
        free_now++;
    note("FRAMES %ld, %ld missed", had, missed);
    note("STACK %d of %d bytes never touched", free_now, TOP - LOW);
}

int main(int argc, char **argv)
{
    char config[1024], data[1024], file[1024], dest[1024];
    if (argc != 6) {
        fprintf(stderr, "usage: zxprobe OUTDIR MAP TAP LIBFUJINET STEPS\n");
        return 2;
    }
    outdir = argv[1];
    load_map(argv[2]);
    if (!read_tap(argv[3])) {
        fprintf(stderr, "zxprobe: %s: no program block\n", argv[3]);
        return 2;
    }
    const char *glyphs = getenv("FONT");
    if (!glyphs || slurp(glyphs, font[0], sizeof font) != sizeof font) {
        fprintf(stderr, "zxprobe: FONT: the game's font (server/internal/zx/font8.bin)\n");
        return 2;
    }
    mkdir(outdir, 0755);
    snprintf(config, sizeof config, "%s/config", outdir);
    snprintf(data, sizeof data, "%s/data", outdir);
    {   /* a fresh session each run: CONFIG lists the SD's files by place */
        char cmd[2200];
        snprintf(cmd, sizeof cmd, "rm -rf '%s' '%s'", config, data);
        if (system(cmd) != 0)
            return 2;
    }
    mkdir(config, 0755);
    mkdir(data, 0755);
    snprintf(file, sizeof file, "%s/probe.txt", outdir);
    if (!(log_file = fopen(file, "w")))
        return 2;
    a_frames = must("vbi_count");

    zxsession_paths paths = {config, data, argv[4], NULL};
    sess = zxsession_new(&paths);
    if (!sess)
        return 1;
    zxsession_start_opts opts;
    zxsession_default_opts(sess, &opts);
    opts.enable_audio = 0;
    opts.enable_gamepad = 0;
    began = now_s();
    if (zxsession_start(sess, &opts) != 0) {
        note("FAIL: %s", zxsession_last_error(sess));
        return 1;
    }
    dbg = zxsession_debugger(sess);
    if (zxsession_import_to_sd(sess, argv[3], dest, sizeof dest) != 0) {
        note("FAIL: %s: %s", argv[3], zxsession_last_error(sess));
        return 1;
    }
    pthread_t thread, ears, eyes;
    pthread_create(&thread, NULL, counter, NULL);
    pthread_create(&ears, NULL, recorder, NULL);
    pthread_create(&eyes, NULL, tracer, NULL);
    int failed = run(argv[5]);
    counting = 0;
    sleep_ms(50);
    finish();
    quit = 1;
    pthread_join(thread, NULL);
    pthread_join(ears, NULL);
    pthread_join(eyes, NULL);
    note(failed ? "FAIL" : "PASS");
    fclose(log_file);
    _exit(failed);                      /* (the session's threads: no teardown wait) */
}
