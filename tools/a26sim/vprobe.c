/* vprobe -- the Atari 2600 client on the FujiNet Go 2600 desktop's Stella
 * core (the path a player runs it on), stepped a frame at a time by its
 * debugger: every frame's scanlines are counted, none is missed, and the
 * host's load does not matter.
 *
 * usage: vprobe OUTDIR CART [LIBFUJINET RUNTIME] -- token...   (CART -: none: the FujiNet's CONFIG)
 *   fN          run N frames
 *   rN          run N frames at the television's rate (the live rig: the
 *               FujiNet and the server keep the wall's clock)
 *   sNAME       the last frame drawn as OUTDIR/NAME.ppm (tools/a26sim/topng.py
 *               makes PNGs: a PPM is never opened as text)
 *   pNAME       the planes ($1800-$1AFF) and the zero page as OUTDIR/NAME.mem
 *   wAAAA=VV    write a byte (hex) through the bus: a test hook into RAM
 *   kBN         hold a control N frames, then let go: B is U D L R F (the
 *               stick and its button), X (SELECT), Z (RESET); KBN: the
 *               same at the television's rate
 *   hB, uB      hold a control, let it go (frames between are other tokens')
 *   t           the TIA's objects and the CPU, to stdout
 *   xAAAA,N     N bytes from address AAAA (hex), to stdout
 *   ANAME       the sound's registers from here on, a line a frame, as
 *               OUTDIR/NAME.snd (A alone: no more; tools/a26sim/tiawav.py
 *               makes a WAV of them)
 *   aN[,E]      the rig's player for N frames at the television's rate:
 *               the client's own shots are played for it and the scorecard
 *               passed; every E frames at rest a dump and two frames are
 *               saved as auto-000, auto-001... (env CELLS: the client's
 *               cells' addresses; env FLIGHT=low,high: a dump and a frame
 *               as fly-000... while a shot's ball is on those rows)
 *   bB:AAAA     a breakpoint at address AAAA of bank B (hex); B: none
 *   qN          run through N breakpoint stops: the timer's margin at each
 *               address (where a frame's hops come home)
 *   cNAME       the television's colours as OUTDIR/NAME.pal (RRGGBB a register value)
 *   gN          run to scanline N (into a frame: t then shows the picture's state)
 *   yN          N frames, each line's cycles checked: a line the CPU does
 *               not leave at cycle 76 is printed (a kernel off its count)
 * Env PAL=1: a PAL console. LINES=n: the count a frame should have (262;
 * PAL 312). HISTORY=n: the n frames before an odd one are printed with it.
 * With LIBFUJINET and RUNTIME the in-process FujiNet is on (the live rig);
 * without them the cartridge's mailbox runs with no link.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <stdint.h>

#include "a2600debug.h"
#include "a2600session.h"

static uint32_t frame_buf[A2600SESSION_FB_WIDTH * A2600SESSION_FB_MAX_HEIGHT];
static const char *out_dir;
static int line_hist[400], frames_run, frames_odd, want_lines = 262;

static void sleep_ms(int msec)
{
    struct timespec spec = { msec / 1000, (long)(msec % 1000) * 1000000L };
    nanosleep(&spec, NULL);
}

static void halt(a2600debug *dbg)
{
    a2600debug_stop(dbg);
    for (int tries = 0; tries < 2000 && !a2600debug_is_stopped(dbg); tries++)
        sleep_ms(1);
}

/* The sound, kept (ANAME): the TIA's six sound registers after every
 * frame, a line a frame (the core's own sound is off while its debugger
 * steps the frames; tools/a26sim/tiawav.py plays the registers). */
static FILE *snd_file;

static void snd_begin(const char *name)
{
    char path[1024];
    if (snd_file)
        fclose(snd_file);
    snd_file = NULL;
    if (!*name)
        return;
    snprintf(path, sizeof path, "%s/%s.snd", out_dir, name);
    snd_file = fopen(path, "w");
}

static void snd_frame(a2600debug *dbg)
{
    a2600debug_sound snd;
    if (!snd_file)
        return;
    a2600debug_sound_get(dbg, &snd);
    fprintf(snd_file, "%02X %02X %02X %02X %02X %02X\n", snd.audc[0], snd.audf[0], snd.audv[0],
            snd.audc[1], snd.audf[1], snd.audv[1]);
}

/* The frames before an odd one (HISTORY=n in the environment, up to 64):
 * each frame's lines and RAM are kept, and printed as "WAS" lines ahead of
 * the odd frame's own (tools/a26rig/state.py -odd reads both). */
static struct { int frame, lines, bank, pc; uint8_t ram[128]; } was[64];
static int was_at, was_kept;

static void run_frames(a2600debug *dbg, int count)
{
    a2600debug_tia tia;
    a2600debug_cpu cpu;
    int history = getenv("HISTORY") ? atoi(getenv("HISTORY")) : 0;
    if (history > 64)
        history = 64;
    for (int num = 0; num < count; num++) {
        a2600debug_frame(dbg, 1);
        snd_frame(dbg);
        a2600debug_tia_get(dbg, &tia);
        frames_run++;
        if (tia.scanlines_last >= 0 && tia.scanlines_last < 400)
            line_hist[tia.scanlines_last]++;
        if (tia.scanlines_last != want_lines) {
            frames_odd++;
            if (frames_odd <= 60) {
                uint8_t ram[128];
                for (int back = was_kept; back > 0 && frames_odd <= 8; back--) {
                    int slot = (was_at - back + 64) % 64;
                    printf("WAS %d lines, frame %d: pc %X:%04X ", was[slot].lines, was[slot].frame,
                           was[slot].bank, was[slot].pc);
                    for (int spot = 0; spot < 128; spot++)
                        printf("%02X", was[slot].ram[spot]);
                    printf("\n");
                }
                was_kept = 0;
                a2600debug_ram_get(dbg, ram);
                a2600debug_cpu_get(dbg, &cpu);
                printf("ODD %d lines, frame %d: pc %X:%04X ", tia.scanlines_last, tia.frame_count,
                       a2600debug_current_bank(dbg), cpu.pc);
                for (int spot = 0; spot < 128; spot++)
                    printf("%02X", ram[spot]);
                printf("\n");
            }
        } else if (history) {
            a2600debug_cpu_get(dbg, &cpu);
            was[was_at].frame = tia.frame_count;
            was[was_at].lines = tia.scanlines_last;
            was[was_at].bank = a2600debug_current_bank(dbg);
            was[was_at].pc = cpu.pc;
            a2600debug_ram_get(dbg, was[was_at].ram);
            was_at = (was_at + 1) % 64;
            if (was_kept < history)
                was_kept++;
        }
    }
}

/* frames at the television's rate: the link's other end runs on the wall's
 * clock, so a console stepped as fast as the host goes would wait hundreds
 * of frames for an answer a real one has in two */
static void run_paced(a2600debug *dbg, int count)
{
    struct timespec now;
    long long due, step = getenv("PAL") ? 20000000LL : 16683350LL;
    clock_gettime(CLOCK_MONOTONIC, &now);
    due = now.tv_sec * 1000000000LL + now.tv_nsec;
    for (int num = 0; num < count; num++) {
        long long when;
        run_frames(dbg, 1);
        due += step;
        clock_gettime(CLOCK_MONOTONIC, &now);
        when = now.tv_sec * 1000000000LL + now.tv_nsec;
        if (due > when)
            sleep_ms((int)((due - when) / 1000000));
        else
            due = when;
    }
}

static struct { int addr, hits, least, late; } margin_seen[16];
static int margin_kinds, breaks_set, frame_break = -1;

/* One stop of a free run to the next breakpoint: the timer there. Returns
 * the address, or -1 if nothing stopped it. LOW (env): a margin under this
 * many ticks is printed with the RAM (tools/a26rig/state.py -odd reads it). */
static int margin_stop(a2600debug *dbg)
{
    a2600debug_riot riot;
    a2600debug_cpu cpu;
    int slot, low = getenv("LOW") ? atoi(getenv("LOW")) : -1;
    a2600debug_resume(dbg);
    for (int wait = 0; wait < 5000 && !a2600debug_is_stopped(dbg); wait++)
        sleep_ms(1);
    if (!a2600debug_is_stopped(dbg)) {
        halt(dbg);
        return -1;
    }
    a2600debug_cpu_get(dbg, &cpu);
    a2600debug_riot_get(dbg, &riot);
    for (slot = 0; slot < margin_kinds && margin_seen[slot].addr != cpu.pc; slot++)
        ;
    if (slot == margin_kinds && margin_kinds < 16) {
        margin_seen[slot].addr = cpu.pc;
        margin_seen[slot].least = 999;
        margin_kinds++;
    }
    if (slot < margin_kinds) {
        margin_seen[slot].hits++;
        if (riot.timint & 0x80)
            margin_seen[slot].late++;
        else if (riot.intim < margin_seen[slot].least)
            margin_seen[slot].least = riot.intim;
    }
    if ((riot.timint & 0x80) || riot.intim < low) {
        uint8_t ram[128];
        a2600debug_tia tia;
        a2600debug_tia_get(dbg, &tia);
        a2600debug_ram_get(dbg, ram);
        printf("ODD %d lines, frame %d: pc %X:%04X ", (riot.timint & 0x80) ? 999 : riot.intim, tia.frame_count,
               a2600debug_current_bank(dbg), cpu.pc);
        for (int spot = 0; spot < 128; spot++)
            printf("%02X", ram[spot]);
        printf("\n");
    }
    a2600debug_step(dbg);   /* off the breakpoint */
    return cpu.pc;
}

static void margin_report(void)
{
    for (int slot = 0; slot < margin_kinds; slot++)
        printf("MARGIN %04X: %d stops, the timer at least %d, run out %d times\n", margin_seen[slot].addr,
               margin_seen[slot].hits, margin_seen[slot].least, margin_seen[slot].late);
    margin_kinds = 0;
}

/* The timer's margin where the client's hops come home: with breakpoints
 * set (bBANK:ADDR), run through `count` stops and say, for each address,
 * how often it was reached, the least the timer held there and how often
 * it had already run out. The console runs free between stops. */
static void margins(a2600debug *dbg, int count)
{
    for (int num = 0; num < count; num++)
        if (margin_stop(dbg) < 0) {
            printf("margins: no stop\n");
            break;
        }
    margin_report();
}

/* A frame for the rig's player: at the television's rate, or with
 * breakpoints set a free run through the frame's stops to the first
 * breakpoint's (the frame's own), their margins kept. */
static void auto_frame(a2600debug *dbg)
{
    if (!breaks_set) {
        run_paced(dbg, 1);
        return;
    }
    for (int stops = 0; stops < 8; stops++) {
        int addr = margin_stop(dbg);
        if (addr < 0 || addr == frame_break)
            return;
    }
}

static void snapshot(a2600debug *dbg, const char *name);
static void dump(a2600debug *dbg, const char *name);

/* A cell of the client's zero page by its name: CELLS (env) is
 * "NAME=AA,NAME=AA,..." (hex), as tools/a26rig/rig.sh makes it from
 * src/atari2600/gdefs.inc. */
static int cell_at(const char *name)
{
    const char *list = getenv("CELLS");
    size_t len = strlen(name);
    while (list && *list) {
        if (strncmp(list, name, len) == 0 && list[len] == '=')
            return (int)strtol(list + len + 1, NULL, 16);
        list = strchr(list, ',');
        if (list)
            list++;
    }
    fprintf(stderr, "vprobe: no cell %s in CELLS\n", name);
    exit(2);
}

/* The rig's player: `count` frames at the television's rate, the client's
 * own shots played for it as src/play.c's play_auto plays them (the
 * caddie's club along the caddie's line, as hard as the distance asks): the
 * swing is written into the client's cells as its gauge would leave it,
 * and the scorecard is passed. Every `every` frames, if the screen is at
 * rest (a whole scene, nothing playing or coming in), a dump and two
 * frames are saved as auto-NNN (tools/a26rig/check.sh holds them to the
 * server's). CARRY (env): the clubs' carries, yards, the putter's last. */
static void auto_play(a2600debug *dbg, int count, int every)
{
    static const int k_carry[] = { 250, 225, 205, 190, 180, 170, 160, 150, 140, 130, 115, 90, 0 };
    int carry[32], clubs = 0, aimed = 0, saved = 0, since = 0, swings = 0, carded = 0, cards = 0, rest = 0;
    const char *list = getenv("CARRY");
    int a_mscr = cell_at("MSCR"), a_mode = cell_at("MODE"), a_vflags = cell_at("VFLAGS"), a_vsv = cell_at("VSV");
    int a_waitsv = cell_at("WAITSV"), a_hflags = cell_at("HFLAGS"), a_lact = cell_at("LACT"), a_club = cell_at("CLUB");
    int a_level = cell_at("LEVEL"), a_snap = cell_at("SNAP"), a_hc = cell_at("HC"), a_msel = cell_at("MSEL");
    int a_phase = cell_at("PHASE"), a_rleft = cell_at("RLEFT"), a_lreq = cell_at("LREQ"), a_hudd = cell_at("HUDD");
    int a_placed = cell_at("PLACED"), a_lf2 = cell_at("LF2"), a_myseat = cell_at("MYSEAT");
    int a_doty = cell_at("DOTY"), fly_low = 0, fly_high = 0, flown = 0;
    if (getenv("FLIGHT"))
        sscanf(getenv("FLIGHT"), "%d,%d", &fly_low, &fly_high);
    if (list) {
        while (*list && clubs < 32) {
            carry[clubs++] = atoi(list);
            list = strchr(list, ',');
            if (!list)
                break;
            list++;
        }
    } else {
        clubs = (int)(sizeof k_carry / sizeof k_carry[0]);
        memcpy(carry, k_carry, sizeof k_carry);
    }
    for (int num = 0; num < count; num++) {
        uint8_t ram[128], head[43];
        auto_frame(dbg);
        a2600debug_ram_get(dbg, ram);
#define RAM(addr) ram[(addr) - 0x80]
        if (RAM(a_mscr) == 0x07 && RAM(a_phase) != 1 && !(RAM(a_msel) & 0x80) && RAM(a_lact) == 0 && RAM(a_myseat) != 0xFF) {
            /* the scorecard between holes: looked at for three seconds (its
             * picture kept), then seen */
            if (++carded < 180)
                continue;
            {
                char name[32];
                snprintf(name, sizeof name, "card-%03d", cards);
                dump(dbg, name);
                snapshot(dbg, name);
                auto_frame(dbg);
                num++;
                snprintf(name, sizeof name, "card-%03db", cards);
                snapshot(dbg, name);
                cards++;
                carded = 0;
            }
            a2600debug_write(dbg, (uint16_t)a_lact, 9);
            a2600debug_write(dbg, (uint16_t)a_msel, RAM(a_msel) | 0x80);
            printf("AUTO frame %d: the scorecard, passed\n", num);
            continue;
        }
        if (RAM(a_mscr) != 0x10) {
            aimed = 0;
            continue;
        }
        since++;
        /* FLIGHT=low,high: a shot's ball on one of these rows, as the frame
         * showed it (fly-000...: the kernel's seam is between two zones) */
        if (fly_high && (RAM(a_hflags) & 0x01) && RAM(a_doty) >= fly_low && RAM(a_doty) <= fly_high && flown < 60) {
            char name[32];
            snprintf(name, sizeof name, "fly-%03d", flown++);
            dump(dbg, name);
            snapshot(dbg, name);
        }
        /* at rest: a whole scene set out, nothing playing, coming in or due
         * (and for a few frames: a row of words written in a frame's
         * overscan is in the next frame's picture) */
        if ((RAM(a_vflags) & 0x80) && !(RAM(a_hflags) & 0x01) && RAM(a_rleft) == 0 && RAM(a_hudd) == 0
            && RAM(a_placed) == RAM(a_vsv) && !(RAM(a_lf2) & 0x04) && RAM(a_mode) <= 1 && RAM(a_lact) == 0)
            rest++;
        else
            rest = 0;
        if (every > 0 && since >= every && rest >= 4 && RAM(a_lreq) == 0) {
            char name[32];
            snprintf(name, sizeof name, "auto-%03d", saved);
            dump(dbg, name);
            snapshot(dbg, name);
            auto_frame(dbg);
            num++;
            snprintf(name, sizeof name, "auto-%03db", saved);
            snapshot(dbg, name);
            saved++;
            since = 0;
        }
        if (RAM(a_mode) != 1 || !(RAM(a_vflags) & 0x80) || (RAM(a_vflags) & 0x01) || RAM(a_lact) != 0
            || (RAM(a_hflags) & 0x01) || (RAM(a_waitsv) != 0 && RAM(a_waitsv) == RAM(a_vsv))) {
            aimed = 0;
            continue;
        }
        if (++aimed < 45)       /* (a moment at address: the picture is checked there) */
            continue;
        aimed = 0;
        a2600debug_read(dbg, 0x1A00, head, sizeof head);
        {
            int club = RAM(a_club), dist = head[15] | head[16] << 8, full, level;
            full = club < clubs ? carry[club] : 0;
            if (head[24] && club + 1 == clubs) {    /* the putter: the gauge's length in feet */
                full = head[24];
                dist += 2;
            }
            level = (!full || dist >= full) ? 100 : dist * 100 / full;
            if (level < 4)
                level = 4;
            a2600debug_write(dbg, (uint16_t)a_level, (uint8_t)level);
            a2600debug_write(dbg, (uint16_t)a_snap, 0);
            a2600debug_write(dbg, (uint16_t)a_hc, 0);
            a2600debug_write(dbg, (uint16_t)a_mode, 4);
            a2600debug_write(dbg, (uint16_t)a_lact, 4);
            swings++;
            printf("AUTO frame %d: swing %d: club %d, %d to go, power %d\n", num, swings, club, dist, level);
        }
#undef RAM
    }
    printf("AUTO %d swings, %d pictures saved\n", swings, saved);
    if (breaks_set)
        margin_report();
}

static void snapshot(a2600debug *dbg, const char *name)
{
    char path[1024];
    FILE *file;
    int high = a2600debug_frame_snapshot(dbg, frame_buf, 1);
    snprintf(path, sizeof path, "%s/%s.ppm", out_dir, name);
    file = fopen(path, "wb");
    if (!file)
        return;
    fprintf(file, "P6\n%d %d\n255\n", A2600SESSION_FB_WIDTH, high);
    for (int spot = 0; spot < A2600SESSION_FB_WIDTH * high; spot++) {
        uint8_t rgb[3] = { (uint8_t)(frame_buf[spot] >> 16), (uint8_t)(frame_buf[spot] >> 8),
                           (uint8_t)frame_buf[spot] };
        fwrite(rgb, 1, 3, file);
    }
    fclose(file);
    printf("snapshot %s: %d lines\n", name, high);
}

/* the television's colours as this core shows them: 128 lines of RRGGBB,
 * one a register value (0, 2, ... 254) */
static void colours(a2600debug *dbg, const char *name)
{
    char path[1024];
    FILE *file;
    snprintf(path, sizeof path, "%s/%s.pal", out_dir, name);
    file = fopen(path, "w");
    if (!file)
        return;
    for (int code = 0; code < 256; code += 2)
        fprintf(file, "%06X\n", (unsigned)(a2600debug_tia_color(dbg, (uint8_t)code) & 0xFFFFFF));
    fclose(file);
}

static void dump(a2600debug *dbg, const char *name)
{
    char path[1024];
    uint8_t mem[768 + 128];
    FILE *file;
    a2600debug_read(dbg, 0x1800, mem, 768);
    a2600debug_ram_get(dbg, mem + 768);
    snprintf(path, sizeof path, "%s/%s.mem", out_dir, name);
    file = fopen(path, "wb");
    if (!file)
        return;
    fwrite(mem, 1, sizeof mem, file);
    fclose(file);
}

static void show(a2600debug *dbg)
{
    a2600debug_tia tia;
    a2600debug_cpu cpu;
    a2600debug_tia_get(dbg, &tia);
    a2600debug_cpu_get(dbg, &cpu);
    printf("TIA p0 %d p1 %d m0 %d m1 %d bl %d | nusiz %02X %02X | hm %02X %02X %02X %02X | colu %02X %02X %02X %02X | ctrlpf %02X\n",
           tia.pos_p0, tia.pos_p1, tia.pos_m0, tia.pos_m1, tia.pos_bl, tia.nusiz0, tia.nusiz1,
           tia.hm_p0, tia.hm_p1, tia.hm_m0, tia.hm_m1, tia.colup0, tia.colup1, tia.colupf, tia.colubk, tia.ctrlpf);
    printf("CPU pc %04X a %02X x %02X y %02X sp %02X | frame %d line %d cycle %d | last frame %d lines\n",
           cpu.pc, cpu.a, cpu.x, cpu.y, cpu.sp, tia.frame_count, tia.scanlines, tia.cycles_this_line,
           tia.scanlines_last);
}

/* a frame a scanline at a time: where the CPU is when each line ends */
static void by_line(a2600debug *dbg, int count)
{
    a2600debug_tia tia;
    a2600debug_cpu cpu;
    for (int num = 0; num < count; num++) {
        int first, shown = 0;
        a2600debug_tia_get(dbg, &tia);
        first = tia.frame_count;
        for (int line = 0; line < 400; line++) {
            a2600debug_scanline(dbg, 1);
            a2600debug_tia_get(dbg, &tia);
            a2600debug_cpu_get(dbg, &cpu);
            if (tia.frame_count != first)
                break;
            if (getenv("VERBOSE") || (tia.cycles_this_line != 0 && shown < 60)) {
                printf("line %3d: pc %04X cycle %d x %02X y %02X\n", tia.scanlines, cpu.pc,
                       tia.cycles_this_line, cpu.x, cpu.y);
                shown++;
            }
        }
        printf("frame %d by lines: %d lines\n", first, tia.scanlines_last);
    }
}

/* A control held or let go. The desktop's own way in (a2600session_press)
 * queues an event that Stella takes at a running frame's start, and the
 * debugger's frame step runs none: so the stick and its button go through
 * the debugger's commands (a pin low is pressed), and the switches through
 * its RIOT. */
static void control(a2600debug *dbg, char name, int down)
{
    const char *pin = NULL;
    char line[64], answer[256];
    switch (name) {
    case 'U': pin = "joy0up"; break;
    case 'D': pin = "joy0down"; break;
    case 'L': pin = "joy0left"; break;
    case 'R': pin = "joy0right"; break;
    case 'F': pin = "joy0fire"; break;
    case 'X': a2600debug_riot_set(dbg, A2600_RIOT_SELECT, down ? 0 : 1); return;
    case 'Z': a2600debug_riot_set(dbg, A2600_RIOT_RESET, down ? 0 : 1); return;
    default: return;
    }
    snprintf(line, sizeof line, "%s %d", pin, down ? 0 : 1);
    a2600debug_command(dbg, line, answer, sizeof answer);
}

int main(int argc, char **argv)
{
    char cfg[1024], data[1024];
    a2600session_paths paths;
    a2600session_start_opts opts;
    a2600session *sess;
    a2600debug *dbg;
    int first = 3, live = 0;

    if (argc < 4) {
        fprintf(stderr, "usage: vprobe OUTDIR CART [LIBFUJINET RUNTIME] -- token...\n");
        return 2;
    }
    out_dir = argv[1];
    if (strcmp(argv[3], "--") != 0) {
        live = 1;
        first = 5;
    }
    if (first >= argc || strcmp(argv[first], "--") != 0) {
        fprintf(stderr, "vprobe: the tokens come after --\n");
        return 2;
    }
    first++;
    if (getenv("LINES"))
        want_lines = atoi(getenv("LINES"));
    else if (getenv("PAL"))
        want_lines = 312;
    snprintf(cfg, sizeof cfg, "%s/cfg", out_dir);
    snprintf(data, sizeof data, "%s/data", out_dir);
    memset(&paths, 0, sizeof paths);
    paths.config_dir = cfg;
    paths.data_dir = data;
    paths.fujinet_lib = live ? argv[3] : "";
    if (live)
        paths.fujinet_runtime_src = argv[4];
    sess = a2600session_new(&paths);
    a2600session_default_opts(sess, &opts);
    opts.cart_path = strcmp(argv[2], "-") ? argv[2] : NULL;   /* -: none, the FujiNet's CONFIG */
    opts.tv_format = getenv("PAL") ? A2600_TV_PAL : A2600_TV_NTSC;
    opts.enable_audio = 0;
    opts.enable_gamepad = 0;
    opts.enable_fujinet = live;
    opts.external_fujinet = 0;
    if (a2600session_start(sess, &opts) != 0) {
        printf("start: %s\n", a2600session_last_error(sess));
        return 1;
    }
    if (live) {
        int waited = 0;
        while (waited < 15000 && a2600session_cart_link_up(sess) != 1) {
            sleep_ms(50);
            waited += 50;
        }
        printf("link up after %d ms\n", waited);
    }
    dbg = a2600session_debugger(sess);
    halt(dbg);

    for (int num = first; num < argc; num++) {
        const char *tok = argv[num];
        switch (tok[0]) {
        case 'f':
            run_frames(dbg, atoi(tok + 1));
            break;
        case 'r':
            run_paced(dbg, atoi(tok + 1));
            break;
        case 's':
            snapshot(dbg, tok + 1);
            break;
        case 'p':
            dump(dbg, tok + 1);
            break;
        case 'w': {
            unsigned addr = 0, val = 0;
            if (sscanf(tok + 1, "%x=%x", &addr, &val) == 2)
                a2600debug_write(dbg, (uint16_t)addr, (uint8_t)val);
            break;
        }
        case 'k':
            control(dbg, tok[1], 1);
            run_frames(dbg, atoi(tok + 2));
            control(dbg, tok[1], 0);
            break;
        case 'K':
            control(dbg, tok[1], 1);
            run_paced(dbg, atoi(tok + 2));
            control(dbg, tok[1], 0);
            break;
        case 'h':
        case 'u':
            control(dbg, tok[1], tok[0] == 'h');
            break;
        case 'a': {          /* aN[,EVERY]: the rig's player for N frames */
            int every = 0;
            const char *comma = strchr(tok, ',');
            if (comma)
                every = atoi(comma + 1);
            auto_play(dbg, atoi(tok + 1), every);
            break;
        }
        case 'b': {          /* bBANK:ADDR (hex): a breakpoint */
            unsigned bank = 0, addr = 0;
            if (sscanf(tok + 1, "%x:%x", &bank, &addr) == 2) {
                a2600debug_breakpoint_toggle(dbg, (uint16_t)addr, (int)bank);
                if (!breaks_set++)
                    frame_break = (int)addr;
            }
            break;
        }
        case 'q':
            margins(dbg, atoi(tok + 1));
            break;
        case 'B':
            a2600debug_breakpoint_clear(dbg);
            breaks_set = 0;
            break;
        case 'x': {          /* xAAAA,N: N bytes from address AAAA (hex), to stdout */
            unsigned addr = 0, count = 16;
            uint8_t bytes[256];
            sscanf(tok + 1, "%x,%u", &addr, &count);
            if (count > sizeof bytes)
                count = sizeof bytes;
            a2600debug_read(dbg, (uint16_t)addr, bytes, (int)count);
            printf("MEM %04X:", addr);
            for (unsigned spot = 0; spot < count; spot++)
                printf(" %02X", bytes[spot]);
            printf("\n");
            break;
        }
        case 'd': {          /* dCOMMAND: a line for Stella's debugger (underscores are spaces) */
            char line[256], answer[2048];
            snprintf(line, sizeof line, "%s", tok + 1);
            for (char *chr = line; *chr; chr++)
                if (*chr == '_')
                    *chr = ' ';
            answer[0] = 0;
            a2600debug_command(dbg, line, answer, sizeof answer);
            printf("debugger %s: %s\n", line, answer);
            break;
        }
        case 't':
            show(dbg);
            {
                a2600debug_sound snd;
                a2600debug_sound_get(dbg, &snd);
                printf("SOUND audc %02X %02X | audf %02X %02X | audv %02X %02X\n", snd.audc[0], snd.audc[1],
                       snd.audf[0], snd.audf[1], snd.audv[0], snd.audv[1]);
            }
            break;
        case 'c':
            colours(dbg, tok + 1);
            break;
        case 'g': {
            a2600debug_tia tia;
            int want = atoi(tok + 1);
            for (int tries = 0; tries < 700; tries++) {
                a2600debug_tia_get(dbg, &tia);
                if (tia.scanlines == want)
                    break;
                a2600debug_scanline(dbg, 1);
                for (int wait = 0; wait < 2000 && !a2600debug_is_stopped(dbg); wait++)
                    sleep_ms(1);
            }
            break;
        }
        case 'y':
            by_line(dbg, atoi(tok + 1));
            break;
        case 'A':
            snd_begin(tok + 1);
            break;
        }
        fflush(stdout);
    }
    snd_begin("");
    for (int lines = 0; lines < 400; lines++)
        if (line_hist[lines])
            printf("LINES %d: %d frames\n", lines, line_hist[lines]);
    printf("FRAMES %d, not %d lines: %d\n", frames_run, want_lines, frames_odd);
    a2600session_stop(sess);
    fflush(stdout);
    _Exit(0);
}
