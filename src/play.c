/*
 * play.c -- a hole: the picture the server drew, the words around it, the
 * aim, the club, the swing bar and the shot's flight.
 *
 * The bar is Mean 18's kind: FIRE starts it rising, FIRE again takes the
 * power where it is (past 100 is an overswing: mistakes count for more),
 * then a mark falls back to the line at the bar's foot and a third FIRE
 * on the line hits the ball straight: early hooks it, late slices it. It
 * is timed in sixtieths of a second on every machine. The server gets the
 * club, where the aim mark was, the power and the timing, and sends back
 * the flight as a SCRIPT in this screen's own pixels and frames.
 */
#include <string.h>
#include "game.h"
#include "scr.h"
#include "input.h"
#include "plat.h"
#include "sound.h"

enum { P_IDLE, P_AIM, P_UP, P_DOWN, P_SENT };

#define BAR_SPEED  0x180        /* the gauge's rows a sixtieth, 8.8: the line to 100% in a second */
#define SNAP_LATE  8            /* this late (or early) is the whole mistake, sixtieths */
#define AIM_STEP   4            /* quarter pixels a step: a pixel, the least the mark can show */
#define AIM_FIRST  12           /* sixtieths the stick is held before the mark runs */
#define SWING_FRAMES 10         /* the golfer's downswing */
#define EDGE_HOLD  24           /* the stick held at the picture's edge this long turns the view */

static uint8_t mode, placed, card_up, want_map;
static uint8_t club, shot_key, wait_sv, turn_t, held;
static uint16_t aim;            /* quarter pixels */
static uint16_t aim_sent;
static uint8_t aim_t;
static uint8_t level, bar_dir, fall_t, fall_n;    /* level: the power taken, per cent */
static uint16_t bar_p;                  /* the gauge's height, rows 8.8 */
static uint8_t bar_rows;                /* ...when the power was taken */
static uint8_t bar_seen;                /* the clock when the gauge last moved */
static void power_row(void);
static uint8_t hud_n = 0xFF;
static char line[LINE_BUF];

/* the script being played */
static const uint8_t *pc;
static uint8_t playing, n_fly, n_wait, size, swing_t, vbi_seen;
static uint16_t bxi, byf, syf;          /* the ball's x (pixels), y and shadow y (8.8) */
static uint8_t bxf;
static int16_t vx, vy, vs;

static uint8_t mine(void)
{
    return my_seat != NONE && st[O_SUBJECT] == my_seat;
}

static uint8_t ready(void)
{
    /* the scene the server means is here, whole, and a view */
    return view_whole && view_sv == st[O_SV] && view_hdr[SN_KIND] != SK_MAP;
}

/* ---- the words ---- */
/* Where they go: the Atari has three rows of 40 under the picture; a
 * 32-column machine has six, and each thing its own row. A machine with a
 * panel beside its picture (the H89: view.h) has a thing a row there, in
 * twelve letters, and the messages and the help in the screen's last two
 * rows: its HUD rows are the screen's own. */
#ifdef HUD_PANEL
#define R_WHO  2
#define R_DIST 5
#define R_CLUB 8
#define R_FALL 11
#define R_MSG  23
#define R_HELP 24
#define C_WIND 26
#elif defined(HUD_SHORT)                /* (24 letters a row, or 48: short_words) */
#define R_WHO  1
#define R_DIST 2
#define R_CLUB 3
#define R_MSG  HUD_ROWS
#define R_HELP HUD_ROWS
#elif HUD_ROWS >= 6
#define R_WHO  1
#define R_DIST 2
#define R_CLUB 3
#define R_FALL 4
#define R_MSG  5
#define R_HELP 6
#ifdef __ATARI7800__
#define C_WIND 26
#else
#define C_WIND 22
#endif
#else
#define R_WHO  1
#define R_CLUB 2
#define R_MSG  3
#define R_HELP 3
#define C_WIND 26
#endif

static void put(uint8_t row, const char *s)
{
    static char b[HUD_COLS + 1];
    uint8_t n = strlen(s);
    if (n > HUD_COLS)
        n = HUD_COLS;
    memset(b, ' ', HUD_COLS);
    memcpy(b, s, n);
    b[HUD_COLS] = 0;
    hud_text(row, 0, b);
}

#ifdef HUD_SHORT                        /* (the C1P's ROM has all eight) */
static const char *const arrows[8] = {
    "\x10", "\x11", "\x12", "\x13", "\x14", "\x15", "\x16", "\x17",
};
#elif defined(__NES__) || defined(__SMS__)    /* (next to the wind's figures: no space) */
static const char *const arrows[8] = {
    "\x1C", "\x1C\x1F", "\x1F", "\x1D\x1F", "\x1D", "\x1E\x1D", "\x1E", "\x1E\x1C",
};
#else
static const char *const arrows[8] = {
    "\x1C ", "\x1C\x1F", "\x1F ", "\x1D\x1F", "\x1D ", "\x1E\x1D", "\x1E ", "\x1E\x1C",
};
#endif

#ifdef HUD_PANEL
/* the panel: whose shot and which, how far and from what, the club and
 * what it carries, the green's fall */
static void panel(void)
{
    char *end, word[24];
    uint8_t seat = st[O_SUBJECT], stick;
    if (seat == NONE) {
        put(R_WHO, view_hdr[SN_KIND] == SK_MAP ? "THE HOLE" : "");
        put(R_WHO + 1, view_hdr[SN_KIND] == SK_MAP ? "FROM ABOVE" : "");
        put(R_DIST, "");
        put(R_DIST + 1, "");
        put(R_CLUB, "");
        put(R_CLUB + 1, "");
        put(R_FALL, "");
        return;
    }
    if (mine()) {
        add(line, "YOUR");
    } else {
        memcpy(line, SEAT_NAME(seat), NAME_LEN);
        line[NAME_LEN] = 0;
        add(line + strlen(line), "'S");
    }
    put(R_WHO, line);
    end = add(line, "SHOT ");
    numstr(end, st[O_STROKE]);
    put(R_WHO + 1, line);
    end = numstr(line, ST16(O_DIST));
    add(end, st[O_UNIT] ? " FEET" : " YARDS");
    put(R_DIST, line);
    cat_lie(st[O_LIE], line);
    put(R_DIST + 1, line);
    stick = mode == P_IDLE ? st[O_CLUB] : club;
    end = add(line, "CLUB ");
    cat_club(stick, word);
    add(end, word);
    put(R_CLUB, line);
    if (st[O_PUTT_FT] && stick + 1 == cat_clubs()) {
        end = add(line, "BAR ");
        end = numstr(end, st[O_PUTT_FT]);
        add(end, " FEET");
    } else {
        end = numstr(line, cat_carry(stick));
        add(end, " YARDS");
    }
    put(R_CLUB + 1, line);
    line[0] = 0;
    if (st[O_FALL_PCT] && st[O_UNIT]) {
        end = add(line, "FALL ");
        end = add(end, arrows[((st[O_FALL_DIR] + 1) >> 1) & 7]);
        *end++ = ' ';
        *end++ = '0' + st[O_FALL_PCT] / 10;
        *end++ = '.';
        *end++ = '0' + st[O_FALL_PCT] % 10;
        *end = 0;
    }
    put(R_FALL, line);
}
#endif

#ifdef HUD_SHORT
#if HUD_COLS < 48
#define TXT_YDS " YARDS"
#define TXT_BAR "  BAR "
#else
#define TXT_YDS " YDS"
#define TXT_BAR "  "
#endif
/* to a column of the line: spaces, or cut there */
static char *upto(char *end, uint8_t col)
{
    while (end < line + col)
        *end++ = ' ';
    end = line + col;
    *end = 0;
    return end;
}

/* The words of a screen of 24 letters or 48: the hole and the wind over the
 * picture; under it whose shot, how far, the club (a row each, or all in
 * one), then a row for the help or a message. */
static uint8_t told[O_CLOCK + 1], told_club;    /* what the words were made from */
static char told_name[NAME_LEN];
static void hud(void)
{
    char *end, word[24];
    uint8_t seat = st[O_SUBJECT], stick, putter;
    memcpy(told, st, O_CLOCK + 1);
    end = add(line, "HOLE ");
    end = numstr(end, st[O_HOLE]);
    end = add(end, " PAR ");
    end = numstr(end, st[O_PAR]);
    *end++ = ' ';
    end = numstr(end, ST16(O_YARDS));
#if HUD_COLS >= 48
    add(end, " YDS");
    end = upto(end + 4, 34);
    end = add(end, st[O_WIND_MPH] ? "WIND " : "CALM");
#else
    *end++ = 'Y';
    end = upto(end, HUD_COLS - (st[O_WIND_MPH] >= 10 ? 3 : 2));
#endif
    if (st[O_WIND_MPH]) {
        end = numstr(end, st[O_WIND_MPH]);
        add(end, arrows[((st[O_WIND_DIR] + 1) >> 1) & 7]);
    }
    put(0, line);
    if (seat == NONE) {
        put(R_WHO, view_hdr[SN_KIND] == SK_MAP ? "THE HOLE FROM ABOVE" : "");
#if HUD_COLS < 48
        put(R_DIST, "");
        put(R_CLUB, "");
#endif
        return;
    }
    stick = mode == P_IDLE ? st[O_CLUB] : club;
    told_club = stick;
    memcpy(told_name, SEAT_NAME(seat), NAME_LEN);
    putter = st[O_PUTT_FT] && stick + 1 == cat_clubs();
    line[0] = ' ';
    if (mine()) {
        end = add(line + 1, "YOUR");
    } else {
        memcpy(line + 1, SEAT_NAME(seat), NAME_LEN);
        line[1 + NAME_LEN] = 0;
        end = line + strlen(line);
#if HUD_COLS < 48
        end = add(end, "'S");
#endif
    }
    end = add(end, " SHOT ");
    end = numstr(end, st[O_STROKE]);
#if HUD_COLS < 48
    if (st[O_CLOCK] != 0xFF && st[O_SUB] == SS_AIM)     /* the shot clock, at the row's end */
        numstr(upto(end, HUD_COLS - 3), st[O_CLOCK]);
    put(R_WHO, line);
    end = line + 1;
#else
    end = add(end, "  ");
#endif
    end = numstr(end, ST16(O_DIST));
    end = add(end, st[O_UNIT] ? " FEET  " : TXT_YDS "  ");
    if (st[O_FALL_PCT] && st[O_UNIT]) { /* (on the green: which way it falls) */
        end = add(end, "FALL ");
        end = add(end, arrows[((st[O_FALL_DIR] + 1) >> 1) & 7]);
        *end++ = '0' + st[O_FALL_PCT] / 10;
        *end++ = '.';
        *end++ = '0' + st[O_FALL_PCT] % 10;
        *end = 0;
    } else {
        cat_lie(st[O_LIE], word);
        end = add(end, word);
    }
#if HUD_COLS < 48
    put(R_DIST, line);
    end = add(line, " CLUB ");
#else
    end = add(end, "  ");
#endif
    cat_club(stick, word);
    end = add(end, word);
    end = add(end, putter ? TXT_BAR : "  ");
    end = numstr(end, putter ? st[O_PUTT_FT] : cat_carry(stick));
    add(end, putter ? " FEET" : TXT_YDS);
#if HUD_COLS < 48
    put(R_CLUB, line);
#else
    if (st[O_CLOCK] != 0xFF && st[O_SUB] == SS_AIM)
        numstr(upto(line + strlen(line), HUD_COLS - 3), st[O_CLOCK]);
    put(R_WHO, line);
#endif
}

/* A new state: the words are 90 ms of a 1 MHz 6502, and most states only
 * count the shot clock down, over a swing too. Then its figures alone. */
static void hud_state(void)
{
    char *end;
    if (memcmp(told, st, O_CLOCK) || told[O_CLOCK] == 0xFF || st[O_CLOCK] == 0xFF || st[O_SUB] != SS_AIM
        || st[O_SUBJECT] == NONE || told_club != (mode == P_IDLE ? st[O_CLUB] : club)
        || memcmp(told_name, SEAT_NAME(st[O_SUBJECT]), NAME_LEN)) {
        hud();
        return;
    }
    if (told[O_CLOCK] == st[O_CLOCK])
        return;
    told[O_CLOCK] = st[O_CLOCK];
    for (end = numstr(line, st[O_CLOCK]); end < line + 3; ++end)
        *end = ' ';
    *end = 0;
    hud_text(R_WHO, HUD_COLS - 3, line);
}
#define HUD_STATE() hud_state()
#else
#define HUD_STATE() hud()
static void hud(void)
{
    char *p, v[24];
    uint8_t s = st[O_SUBJECT];
#if defined(__NES__) || defined(__SMS__)    /* (a television hides the first column) */
    p = add(line, " HOLE ");
    p = numstr(p, st[O_HOLE]);
    p = add(p, " PAR ");
    p = numstr(p, st[O_PAR]);
    p = add(p, " ");
#elif SCR_COLS < 40                     /* (from the row's first column: the wind must fit) */
    p = add(line, "HOLE ");
    p = numstr(p, st[O_HOLE]);
    p = add(p, " PAR ");
    p = numstr(p, st[O_PAR]);
    p = add(p, " ");
#else
    p = add(line, " HOLE ");
    p = numstr(p, st[O_HOLE]);
    p = add(p, "  PAR ");
    p = numstr(p, st[O_PAR]);
    p = add(p, "  ");
#endif
    p = numstr(p, ST16(O_YARDS));
#if defined(__NES__) || defined(__SMS__)
    p = add(p, " YD");
#else
    p = add(p, " YDS");
#endif
    while (p < line + C_WIND)
        *p++ = ' ';
    if (st[O_WIND_MPH]) {
        p = add(p, "WIND ");
        p = numstr(p, st[O_WIND_MPH]);
#if !defined(__NES__) && !defined(__SMS__)
        *p++ = ' ';
#endif
        p = add(p, arrows[((st[O_WIND_DIR] + 1) >> 1) & 7]);
    } else {
        p = add(p, "CALM");
    }
#if SCR_COLS >= 40 && !defined(__ATARI7800__)    /* (there it is in whose shot's row) */
    if (st[O_CLOCK] != 0xFF && st[O_SUB] == SS_AIM) {
        while (p < line + 37)
            *p++ = ' ';
        numstr(p, st[O_CLOCK]);
    }
#endif
    put(0, line);

#ifdef HUD_PANEL
    (void)v;
    panel();
#else
    if (s == NONE) {
        put(R_WHO, view_hdr[SN_KIND] == SK_MAP ? " THE HOLE FROM ABOVE" : "");
        put(R_CLUB, "");
#if HUD_ROWS >= 6
        put(R_DIST, "");
        put(R_FALL, "");
#endif
        return;
    }
    line[0] = ' ';
    p = line + 1;
    if (mine())
        p = add(p, "YOUR");
    else {
        memcpy(p, SEAT_NAME(s), NAME_LEN);
        p[NAME_LEN] = 0;
        p += strlen(p);
        p = add(p, "'S");
    }
    p = add(p, " SHOT ");
    p = numstr(p, st[O_STROKE]);
#if HUD_ROWS >= 6
    if (st[O_CLOCK] != 0xFF && st[O_SUB] == SS_AIM) {   /* the shot clock, at the row's end */
        while (p < line + SCR_COLS - 3)
            *p++ = ' ';
        numstr(p, st[O_CLOCK]);
    }
    put(R_WHO, line);
    line[0] = ' ';
    p = line + 1;
#else
    while (p < line + 20)
        *p++ = ' ';
#endif
    p = numstr(p, ST16(O_DIST));
    p = add(p, st[O_UNIT] ? " FEET  " : " YARDS  ");
    cat_lie(st[O_LIE], v);
    add(p, v);
#if HUD_ROWS >= 6
    put(R_DIST, line);
#else
    put(1, line);
#endif

    p = add(line, " CLUB ");
    cat_club(mode == P_IDLE ? st[O_CLUB] : club, v);
    p = add(p, v);
    if (st[O_PUTT_FT] && (mode == P_IDLE ? st[O_CLUB] : club) + 1 == cat_clubs()) {
        p = add(p, "  THE BAR IS ");
        p = numstr(p, st[O_PUTT_FT]);
        p = add(p, " FEET");
    } else {
        p = add(p, "  ");
        p = numstr(p, cat_carry(mode == P_IDLE ? st[O_CLUB] : club));
        p = add(p, " YARDS");
    }
#if HUD_ROWS >= 6
    put(R_CLUB, line);
    line[0] = 0;
    p = line;
    if (st[O_FALL_PCT] && st[O_UNIT]) {
        p = add(p, " THE GREEN FALLS ");
#else
    if (st[O_FALL_PCT] && st[O_UNIT]) {
        while (p < line + 29)
            *p++ = ' ';
        p = add(p, "FALL ");            /* (to the row's last column: 29 + 5 + 2 + 1 + 3) */
#endif
        p = add(p, arrows[((st[O_FALL_DIR] + 1) >> 1) & 7]);
        *p++ = ' ';
        *p++ = '0' + st[O_FALL_PCT] / 10;
        *p++ = '.';
        *p++ = '0' + st[O_FALL_PCT] % 10;
        *p = 0;
    }
#if HUD_ROWS >= 6
    put(R_FALL, line);
#else
    put(2, line);
#endif
#endif
}
#endif

#ifdef HUD_SHORT                        /* (the power goes in after " POWER ": power_row) */
#define TXT_TAKE " POWER    % SPACE: TAKE"
#define TXT_LINE " POWER    % SPC ON LINE"
#else
#define TXT_TAKE " POWER    %   " TXT_FIRE ": TAKE IT"
#define TXT_LINE " POWER    %   " TXT_FIRE " ON THE LINE"
#endif

#if defined(__SPECTRUM__) || defined(__NES__) || defined(__SMS__)
/* The last shot's yards, after a line that ends at P: 32 columns hold the
 * longest name and lie only without the indent, the comma and the word. */
static void yards_row(char *ptr)
{
    uint8_t len = ptr - line;
    ptr = add(ptr, len > 23 ? " " : ", ");
    ptr = numstr(ptr, ST16(O_MSG_VAL));
    add(ptr, len > 21 ? " YDS" : " YARDS");
    put(R_MSG, len > 23 ? line + 1 : line);
}
#endif

static void message_row(void)
{
    char *p, v[24];
    uint8_t s = st[O_MSG_SEAT];
#if R_HELP != R_MSG                     /* its own row: the last message stays in sight */
    if (mode == P_AIM) {
        put(R_HELP, TXT_AIM);
    } else if (mode == P_UP || mode == P_DOWN) {
        put(R_HELP, mode == P_UP ? TXT_TAKE : TXT_LINE);
        power_row();
    } else {
        put(R_HELP, "");
    }
#else
    if (mode == P_AIM) {
        put(R_HELP, TXT_AIM);
        return;
    }
    if (mode == P_UP || mode == P_DOWN) {
        put(R_HELP, mode == P_UP ? TXT_TAKE : TXT_LINE);
        power_row();
        return;
    }
#endif
    if (!st[O_MSG] || s >= SEATS) {
        put(R_MSG, "");
        return;
    }
    line[0] = ' ';
    memcpy(line + 1, SEAT_NAME(s), NAME_LEN);
    line[1 + NAME_LEN] = 0;
    p = line + strlen(line);
#if HUD_COLS < 32
    p = add(p, " ");
#else
    p = add(p, ": ");
#endif
    cat_msg(st[O_MSG], v);
    p = add(p, v);
    if (ST16(O_MSG_VAL) && st[O_MSG] < MSG_GIMME) {
#if defined(__SPECTRUM__) || defined(__NES__) || defined(__SMS__)
        yards_row(p);
        return;
#elif HUD_COLS < 32                       /* (the yards only where they fit) */
        if (p < line + HUD_COLS - 4) {
            *p++ = ' ';
            p = numstr(p, ST16(O_MSG_VAL));
            add(p, "Y");
        }
#else
        p = add(p, ", ");
        p = numstr(p, ST16(O_MSG_VAL));
        add(p, " YARDS");
#endif
    }
    put(R_MSG, line);
}

/* ---- the things on the picture ---- */
static uint16_t hdr16(uint8_t o)
{
    return view_hdr[o] | W16(view_hdr[o + 1]) << 8;
}

static void show_aim(void)
{
    if (!ready() || st[O_SUBJECT] == NONE || (st[O_SUB] != SS_AIM && mode == P_IDLE)) {
        pm_aim(0, 0xFF);
        return;
    }
    pm_aim(mode == P_IDLE ? ST16(O_AIMX) : aim, view_hdr[SN_AIMROW]);
}

/* A display that paints slowly (a terminal on a serial line) has the gauge
 * up, empty, for as long as the aim is ours, so a swing starts on a gauge
 * already drawn; and keeps it as the swing left it until the flight is over. */
#ifdef PM_BAR_KEPT
#define bar_rest() pm_bar(0, 0x80)
#else
#define bar_rest() pm_bar_off()
#endif

static uint8_t posed = 0xFF;            /* the golfer's pose as drawn */
#if defined(TMS9918) || defined(__SPECTRUM__) || defined(__NES__) || defined(__SMS__) || defined(__ATARI7800__)
static uint8_t posed_s;                 /* ...and for whom: he wears his seat's colour */
#endif
static void pose(uint8_t n);

/* the scene is whole: the pin, the ball and the golfer go on it */
static void place(void)
{
    uint8_t i, n = 0;
    placed = view_sv;
#ifdef PM_BAR_KEPT
    if (mode == P_AIM)
        bar_rest();
    else
#endif
    pm_bar_off();
    pm_golfer(0xFF, 0, 0);
    if (view_hdr[SN_KIND] == SK_MAP) {
        /* the map: our ball, and up to three others */
        pm_pin(hdr16(SN_PINX), view_hdr[SN_PINY], 5);
        pm_aim(0, 0xFF);
        if (my_seat != NONE && (SEAT(my_seat, S_FLAGS) & SF_USED))
            pm_ball(SEAT(my_seat, S_MAPX) | W16(SEAT(my_seat, S_MAPX + 1)) << 8, SEAT(my_seat, S_MAPY), 2, 0xFF);
        (void)i;
        (void)n;
        return;
    }
    pm_pin(hdr16(SN_PINX), view_hdr[SN_PINY], view_hdr[SN_PINH]);
    posed = 0xFF;
    if (hdr16(SN_BALLX) != 0xFFFFu) {
        pm_ball(hdr16(SN_BALLX), view_hdr[SN_BALLY], 2, 0xFF);
        pose(0);
    }
    show_aim();
}

static void pose(uint8_t n)
{
    if (n == posed)
        return;
    posed = n;
#if defined(TMS9918) || defined(__SPECTRUM__) || defined(__NES__) || defined(__SMS__) || defined(__ATARI7800__)
    posed_s = st[O_SUBJECT];
#endif
    if (view_hdr[SN_KIND] == SK_VIEW && hdr16(SN_BALLX) != 0xFFFFu)
        pm_golfer(n, hdr16(SN_BALLX), view_hdr[SN_BALLY]);
}

/* it is our shot: the caddie's club and line to begin with */
static void begin_aim(void)
{
    mode = P_AIM;
    club = st[O_CLUB];
    aim = ST16(O_AIMX);
    aim_sent = aim;
    level = 0;
    bar_rest();
    snd_cue(UI_TURN, 0);
}

void play_enter(void)
{
#if defined(HUD_PANEL) || defined(HUD_SHORT)
    uint8_t row;
#endif
    mode = P_IDLE;
    playing = 0;
    card_up = want_map = 0;
    placed = 0;
    shot_key = 0xFF;
    wait_sv = 0;
#if defined(HUD_PANEL) || defined(HUD_SHORT)
    for (row = 0; row <= HUD_ROWS; ++row)
        hud_clear(row);
#else
    hud_clear(0);
    hud_clear(1);
    hud_clear(2);
    hud_clear(3);
#if HUD_ROWS >= 6
    hud_clear(4);
    hud_clear(5);
    hud_clear(6);
#endif
#endif
    if (view_sv != st[O_SV])            /* the last hole's picture is not this one's */
        view_blank();
    view_show();
    play_state();
}

void play_state(void)
{
    uint8_t key;
    if (card_up) {
        card_draw();
        return;
    }
    /* a turn is a seat's stroke on a hole: a new one starts our aim */
    key = (uint8_t)(st[O_SUBJECT] * 16 + st[O_STROKE] + st[O_HOLE] * 64);
    if (mine() && st[O_SUB] == SS_AIM) {
        if (mode == P_IDLE && !playing && key != shot_key) {
            shot_key = key;
            begin_aim();
        }
    } else if (mode != P_IDLE && !(mode == P_SENT && st[O_SUB] == SS_FLY)) {
        mode = P_IDLE;                  /* no longer ours (the clock, or the hole ended) */
        pm_bar_off();
    }
    if (mode == P_SENT && st[O_SUB] == SS_AIM && mine() && net_acked && !playing && !seg_ready && key != shot_key) {
        shot_key = key;
        begin_aim();
    }
#ifdef PM_BAR_KEPT
    if (mode == P_IDLE && !playing && !seg_ready)
        pm_bar_off();                   /* (the flight is over: the gauge of its swing goes) */
#endif
    HUD_STATE();
    if (hud_n != st[O_MSG_N] || mode == P_IDLE)
        message_row();
    hud_n = st[O_MSG_N];
    if (ready() && placed == view_sv && !playing) {
#if defined(TMS9918) || defined(__SPECTRUM__) || defined(__NES__) || defined(__SMS__) || defined(__ATARI7800__)
        /* the next player from the same spot: the picture is the same one,
         * the golfer is not (his colour; at address) */
        if (st[O_SUBJECT] != NONE && st[O_SUBJECT] != posed_s && mode < P_UP) {
            posed = 0xFF;
            pose(0);
        }
#endif
        show_aim();
    }
}

uint8_t play_esc(void)
{
    if (card_up) {
        card_up = 0;
        view_show();
        return 1;
    }
    if (want_map) {
        uint8_t a = SK_VIEW;
        want_map = 0;
        net_act(ACT_VIEW, &a, 1);
        return 1;
    }
    return 0;
}

/* ---- the script ---- */
void play_script(void)
{
    if (!seg_ready || !ready() || playing)
        return;                         /* (play_frame starts it once the scene is whole) */
    pc = script;
    playing = 1;
    n_fly = n_wait = 0;
    vbi_seen = vbi_count;
    if (mode != P_IDLE) {
        mode = P_IDLE;
#ifndef PM_BAR_KEPT
        pm_bar_off();
#endif
    }
    pm_aim(0, 0xFF);
    message_row();
}

static void draw_ball(void)
{
    pm_ball(bxi, byf >> 8, size & 0x7F, (size & SIZE_NO_SHADOW) ? 0xFF : (uint8_t)(syf >> 8));
}

static void fly(void)
{
    uint16_t f = (uint16_t)bxf + (uint8_t)vx;
    bxf = (uint8_t)f;
    bxi += (vx >> 8) + (f >> 8);
    byf += vy;
    syf += vs;
}

/* one frame of the script */
static void script_frame(void)
{
    if (swing_t) {
        if (--swing_t == SWING_FRAMES / 2)
            pose(3);
        if (!swing_t)
            pose(4);
        return;
    }
    if (n_fly) {
        --n_fly;
        fly();
        draw_ball();
        return;
    }
    if (n_wait) {
        --n_wait;
        return;
    }
    for (;;) {
        switch (*pc++) {
        case OP_END:
            playing = 0;
            net_done();
            return;
        case OP_SET:
            bxf = pc[0];
            bxi = pc[1] | W16(pc[2]) << 8;
            byf = pc[3] | W16(pc[4]) << 8;
            syf = pc[5] | W16(pc[6]) << 8;
            pc += 7;
            draw_ball();
            break;
        case OP_FLY:
            n_fly = pc[0] - 1;
            vx = pc[1] | W16(pc[2]) << 8;
            vy = pc[3] | W16(pc[4]) << 8;
            vs = pc[5] | W16(pc[6]) << 8;
            pc += 7;
            fly();
            draw_ball();
            return;
        case OP_SIZE:
            size = *pc++;
            draw_ball();
            break;
        case OP_SOUND:
            snd_cue(*pc++, 0);
            break;
        case OP_WAIT:
            n_wait = *pc++ - 1;
            return;
        case OP_SWING:
            swing_t = SWING_FRAMES;
            pose(2);
            return;
        default:                        /* not a script: end it */
            playing = 0;
            net_done();
            return;
        }
    }
}

/* ---- a frame ---- */
static void swing(int8_t snap)
{
    uint8_t a[6];
    a[0] = club;
    a[1] = (uint8_t)aim;
    a[2] = aim >> 8;
    a[3] = level;
    a[4] = (uint8_t)snap;
    a[5] = view_sv;
    net_act(ACT_SWING, a, 6);
    mode = P_SENT;
    message_row();
}

/* the power's number alone, where message_row put it (no line is built) */
static void power_row(void)
{
    char v[4];
    uint8_t n = level;
    v[0] = n >= 100 ? '1' : ' ';
    if (n >= 100)
        n -= 100;
    v[1] = '0';
    while (n >= 10) {
        n -= 10;
        ++v[1];
    }
    if (v[1] == '0' && v[0] == ' ')
        v[1] = ' ';
    v[2] = '0' + n;
    v[3] = 0;
    hud_text(R_HELP, 7, v);
}

/* the power a gauge rows high is: its height squared (view.h) */
static uint8_t power_at(uint8_t rows)
{
    uint16_t p = (uint16_t)rows * rows / (BAR_G * BAR_G / 100);
    return p > 120 ? 120 : (uint8_t)p;
}

/* The gauge goes by the clock (sixtieths, frame_count), not by how often
 * we get here: a slow pass moves it further, never slower. */
static void bar_frame(void)
{
    int16_t late;
    uint8_t d = (uint8_t)frame_count - bar_seen, was = level;
#ifdef PLAT_FIRE_AT
    /* (a machine that knows the jiffy its button went down: the gauge is
     * where it stood then, however late this pass comes to it) */
    if (ev_btn) {
        d = (uint8_t)(PLAT_FIRE_AT - bar_seen);
        if (d > 127)
            d = 0;
    }
#endif
    bar_seen += d;
    if (d > 6)
        d = 6;
    if (mode == P_UP) {
        while (d--) {
            if (bar_dir) {
                bar_p += BAR_SPEED;
                if (bar_p >= (uint16_t)BAR_MAX << 8) {
                    bar_p = (uint16_t)BAR_MAX << 8;
                    bar_dir = 0;
                }
            } else if (bar_p <= BAR_SPEED) {
                mode = P_AIM;           /* it fell back: no swing */
                bar_rest();
                pose(0);
                message_row();
                return;
            } else {
                bar_p -= BAR_SPEED;
            }
        }
        bar_rows = bar_p >> 8;
        level = power_at(bar_rows);
        pm_bar(bar_rows, 0x80);
        pose(bar_rows > 60 ? 2 : bar_rows > 20 ? 1 : 0);
        if (ev_btn) {
            /* the power is taken; the mark falls to the line as fast as it rose */
            mode = P_DOWN;
            fall_n = (bar_p + BAR_SPEED - 1) / BAR_SPEED;
            fall_t = 0;
            if (!level)
                level = 1;
            snd_cue(UI_SELECT, 0);
            message_row();
        } else if (level != was) {
            power_row();
        }
        return;
    }
    /* P_DOWN */
    fall_t += d;
    late = (int16_t)fall_t - fall_n;
    pm_bar(bar_rows, (uint8_t)(int8_t)(-late * 3 / 2));
    if (ev_btn || late * 3 / 2 >= BAR_LOW) {
        if (late > SNAP_LATE)
            late = SNAP_LATE;
        if (late < -SNAP_LATE)
            late = -SNAP_LATE;
        snd_cue(late ? UI_SELECT : UI_GO, 0);
        swing((int8_t)(late * (100 / SNAP_LATE)));
    }
}

/* Test hook (the rigs): while play_auto is set the shot is played for us,
 * the caddie's club along the caddie's line, as hard as the distance asks.
 * 2: and the scorecard is passed too. */
uint8_t play_auto;

static void auto_swing(void)
{
    uint16_t d = ST16(O_DIST), full = cat_carry(club);
    if (st[O_PUTT_FT] && club + 1 == cat_clubs())
        full = st[O_PUTT_FT], d += 2;
    level = !full || d >= full ? 100 : (uint8_t)(d * 100 / full);
    if (level < 4)
        level = 4;
    swing(0);
}

static void aim_frame(void)
{
    uint8_t a[2], n = cat_clubs();
    uint16_t lo = hdr16(SN_AIMLO), hi = hdr16(SN_AIMHI);
    if (play_auto) {
        auto_swing();
        return;
    }
    /* a push moves the mark a pixel; held, it runs */
    if (inp_dir & (IN_LEFT | IN_RIGHT)) {
        if (held < 255)
            ++held;
    } else {
        held = 0;
        turn_t = 0;
    }
    if (held == 1 || held > AIM_FIRST) {
        if (inp_dir & IN_LEFT) {
            if (aim >= lo + AIM_STEP) {
                aim -= AIM_STEP;
                turn_t = 0;
            } else if (++turn_t > EDGE_HOLD && view_hdr[SN_KIND] == SK_VIEW) {
                a[0] = 0;
                goto turn;
            }
        } else {
            if (aim + AIM_STEP <= hi) {
                aim += AIM_STEP;
                turn_t = 0;
            } else if (++turn_t > EDGE_HOLD && view_hdr[SN_KIND] == SK_VIEW) {
                a[0] = 1;
                goto turn;
            }
        }
    }
#ifdef NAME_WHEEL                       /* (no keyboard: the keypad's 4 and 6 turn the view) */
    if (ev_key == '4')
        ev_key = '<';
    if (ev_key == '6')
        ev_key = '>';
#endif
#ifdef __SPECTRUM__                     /* (',' and '.' are shifted keys: Z and X) */
    if (ev_key == 'Z')
        ev_key = '<';
    if (ev_key == 'X')
        ev_key = '>';
#endif
    if (ev_key == ',' || ev_key == '<' || ev_key == '.' || ev_key == '>') {
        if (view_hdr[SN_KIND] == SK_VIEW) {
            a[0] = ev_key == '.' || ev_key == '>';
        turn:
            net_act(ACT_TURN, a, 1);
            wait_sv = view_sv;          /* no swing until the turned view is here */
            turn_t = 0;
            snd_cue(UI_TICK, 0);
            return;
        }
    }
    if (pressed(IN_UP) && club) {
        --club;
        goto clubbed;
    }
    if (pressed(IN_DOWN) && club + 1 < n) {
        ++club;
    clubbed:
        net_act(ACT_CLUB, &club, 1);
        snd_cue(UI_TICK, 0);
        hud();
    }
    pm_aim(aim, view_hdr[SN_AIMROW]);
    if (aim != aim_sent && ++aim_t >= 30) {     /* the others see the mark move */
        aim_t = 0;
        aim_sent = aim;
        a[0] = (uint8_t)aim;
        a[1] = aim >> 8;
        net_act(ACT_AIM, a, 2);
    }
    if (ev_btn) {
        mode = P_UP;
        level = 0;
        bar_p = 0;
        bar_dir = 1;
#ifdef PLAT_FIRE_AT
        bar_seen = PLAT_FIRE_AT;
#else
        bar_seen = (uint8_t)frame_count;
#endif
        pm_bar(0, 0x80);
        snd_cue(UI_SELECT, 0);
        message_row();
    }
}

uint8_t play_passes;                    /* (for the rigs: how often we get here) */

void play_frame(void)
{
    uint8_t d, a;
    ++play_passes;
    if (card_up) {
        if (ev_key == 'S' || ev_btn) {
            card_up = 0;
            view_show();
        } else {
            card_frame();
        }
        tick_dir();
        return;
    }
    if (ev_key == 'S' && mode <= P_AIM && !playing) {
        card_up = 1;
        card_enter();
        tick_dir();
        return;
    }
    if (ev_key == 'M' && mode <= P_AIM && !playing) {
        want_map = !want_map;
        a = want_map ? SK_MAP : SK_VIEW;
        net_act(ACT_VIEW, &a, 1);
        wait_sv = view_sv;
        snd_cue(UI_TICK, 0);
    }
    if (view_whole && placed != view_sv) {
        place();
        if (wait_sv != view_sv)
            wait_sv = 0;
        if (view_hdr[SN_KIND] == SK_MAP)
            want_map = 1;
        else
            want_map = 0;
        hud();
        if (mode == P_AIM) {            /* the view turned: the line is its middle again */
            aim = hdr16(SN_AIMX);
            aim_sent = aim;
        }
    }
    if (playing) {
        d = vbi_count - vbi_seen;
        vbi_seen += d;
        if (d > 4)
            d = 4;
        while (d-- && playing)
            script_frame();
        tick_dir();
        return;
    }
    vbi_seen = vbi_count;
    if (seg_ready && ready()) {
        play_script();
        tick_dir();
        return;
    }
    if (mode != P_IDLE && (!ready() || (wait_sv && wait_sv == view_sv))) {
        tick_dir();                     /* our view is on its way */
        return;
    }
    switch (mode) {
    case P_AIM:
        aim_frame();
        break;
    case P_UP:
    case P_DOWN:
        bar_frame();
        break;
    }
    tick_dir();
}
