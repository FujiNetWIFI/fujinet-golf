/*
 * menus.c -- the title, the name and the room list (text screens), and the
 * little things every screen uses: a frame's tick, messages, numbers.
 */
#include <string.h>
#include "game.h"
#include "scr.h"
#include "input.h"
#include "plat.h"
#include "sound.h"

#if defined(__NES__) || defined(__ATARI7800__)    /* (the helpers are every overlay's: the fixed banks) */
#pragma code-name (push, "CODE")
#endif
static uint8_t prev_dir;
#if defined(__OSIC1P__) && OSI_LAYOUT == 48
#define ASK_ROW 5               /* ask_play's rows: all in the 12 */
#else
#define ASK_ROW 9               /* ask_play's rows */
#endif

#ifdef TAPS
static uint8_t taps;

/* between the rows of a screen being drawn: a tap of the stick, the button
 * or a key meanwhile is for the next tick() */
void tap(void)
{
    uint8_t dir = inp_dir;
    input_poll();
    taps |= inp_dir;
    inp_dir = dir;
}
#endif

#ifdef LINK_STATS
void marks_main(void);
uint8_t main_beat;                      /* (dsp.s shows it: the main loop runs) */
#endif

void tick(void)
{
#ifdef LINK_STATS
    ++main_beat;
    marks_main();
#endif
    frame_wait();
    input_poll();
    input_take();
#ifdef TAPS
    inp_dir |= taps;
    taps = 0;
#endif
}

uint8_t pressed(uint8_t bit)
{
    return (inp_dir & bit) && !(prev_dir & bit);
}

void tick_dir(void)
{
    prev_dir = inp_dir;
}

void centre(uint8_t row, const char *s)
{
    uint8_t n = strlen(s);
    scr_text(row, n < SCR_COLS ? (SCR_COLS - n) / 2 : 0, s);
}

char *add(char *p, const char *s)
{
    while (*s)
        *p++ = *s++;
    *p = 0;
    return p;
}

/* v in decimal at out; returns the end (a 0 there) */
char *numstr(char *out, uint16_t v)
{
    char b[6], *q = b + 5;
    *q = 0;
    do {
        *--q = '0' + v % 10;
        v /= 10;
    } while (v);
    return add(out, q);
}

char *addnum(char *p, const char *s, uint16_t v)
{
    return numstr(add(p, s), v);
}

char *pad(char *p, char *end)
{
    while (p < end)
        *p++ = ' ';
    *p = 0;
    return p;
}

#ifdef SCR_WIDE
/* s in the middle of a whole line of the screen */
static void wide(uint8_t row, uint8_t pal, const char *text)
{
    char full[SCR_WIDE + 1];
    uint8_t len = strlen(text);
    if (len > SCR_WIDE)
        len = SCR_WIDE;
    memset(full, ' ', SCR_WIDE);
    memcpy(full + (SCR_WIDE - len) / 2, text, len);
    full[SCR_WIDE] = 0;
    scr_line(row, pal, full);
}
#endif

void message(const char *a, const char *b, uint8_t frames)
{
    scr_begin();
#ifdef SCR_WIDE
#if SCR_WIDE == 48
#define MSG_ROW 4
#else
#define MSG_ROW 10
#endif
    wide(MSG_ROW, PAL_HEAD, a);
    wide(MSG_ROW + 2, PAL_HEAD, b);
#else
    scr_row(10, PAL_HEAD);
    scr_row(11, PAL_HEAD);
    scr_row(12, PAL_HEAD);
    centre(10, a);
    centre(12, b);
#endif
    scr_show();
    if (!frames) {
        do {
            tick();
        } while (!ev_btn && ev_key == KEY_NONE);
        return;
    }
    while (frames--)
        tick();
}

#if defined(__NES__) || defined(__ATARI7800__)
#pragma code-name (pop)
#endif
#ifdef __OSIC1P__                /* (from here on: the ROOM overlay, src/osic1p/ovl.s) */
#pragma code-name (push, "OVRCODE")
#pragma rodata-name (push, "OVRRODATA")
/* A 24x24 screen, or a 48x12 one; the keys, which nothing on the machine
 * says, and ESC to go back to CONFIG. */
void title(void)
{
#if SCR_WIDE == 48
    static const uint8_t rows[] = { 1, 2, 4, 6, 7, 9, 11 };
#else
    static const uint8_t rows[] = { 2, 4, 5, 8, 9, 10, 11, 12, 13, 14, 18, 22 };
#endif
    static const char *const text[] = {
        "F U J I N E T   G O L F",
#if SCR_WIDE == 48
        "EIGHT PLAYERS, ANY MACHINE",
        "PICK A CLUB, FIND YOUR LINE, AND MIND THE WATER",
        "O P: AIM    Q A: CLUB    SPACE: SWING",
        "M: MAP    S: SCORECARD    ESC: LEAVE",
        "PRESS SPACE",
        "COURSES BY EVERYONE: BUILD YOUR OWN",
#else
        "EIGHT PLAYERS,",
        "ANY MACHINE",
        "O P .... AIM        ",
        "Q A .... CLUB       ",
        "SPACE .. SWING      ",
        "M ...... MAP        ",
        "S ...... SCORECARD  ",
        "ESC .... LEAVE      ",
        "OR JOYSTICK 1       ",
        "PRESS SPACE",
        "BUILD COURSES ONLINE",
#endif
    };
    uint8_t idx;
    scr_begin();
    for (idx = 0; idx < sizeof(rows); ++idx)
        wide(rows[idx], idx == 0 ? PAL_TITLE : text[idx][0] == 'P' && text[idx][1] == 'R' ? PAL_HILITE : idx < 3 ? PAL_HEAD : PAL_TEXT, text[idx]);
    scr_show();
    snd_title(1);
    do {
        tick();
        if (ev_key != KEY_NONE && plat_title_key(ev_key))
            ev_key = KEY_NONE;
    } while (!ev_btn && ev_key == KEY_NONE);
    snd_title(0);
    snd_cue(UI_GO, 0);
}
#elif !defined(OWN_TITLE)
void title(void)
{
    uint8_t r;
    scr_begin();
    for (r = 3; r < 8; ++r)
        scr_row(r, PAL_TITLE);
    centre(4, "F U J I N E T   G O L F");
    centre(6, "EIGHT PLAYERS, ANY MACHINE");
    centre(11, "PICK A CLUB, FIND YOUR LINE,");
    centre(12, "AND MIND THE WATER.");
#if SCR_COLS < 40
    centre(15, "COURSES BY EVERYONE:");
    centre(16, "BUILD YOUR OWN IN THE EDITOR.");
#else
    centre(15, "COURSES BY EVERYONE: BUILD YOUR OWN");
    centre(16, "IN THE COURSE EDITOR.");
#endif
    scr_row(20, PAL_HILITE);
    centre(20, "PRESS " TXT_FIRE);
#ifdef PLAT_TITLE
    plat_title();
#endif
    scr_show();
    do {
        tick();
#ifdef PLAT_TITLE
        if (ev_key != KEY_NONE && plat_title_key(ev_key))
            ev_key = KEY_NONE;
#endif
    } while (!ev_btn && ev_key == KEY_NONE);
    snd_cue(UI_GO, 0);
}
#endif

#ifdef NAME_WHEEL
/* no keyboard: a letter wheel. The stick's up and down turn it, right or
   the button takes the letter, left takes one back; START is done. */
static const char wheel[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
#endif

void name_entry(void)
{
    uint8_t n = 0;
#ifdef __OSIC1P__
    uint8_t drawn = 0xFF;
    input_digits = 1;
#endif
#ifdef NAME_WHEEL
    uint8_t w = 0;
    char c[2];
    c[1] = 0;
#endif
    scr_begin();
#ifdef __OSIC1P__
#if SCR_WIDE == 48
#define NAME_ROW 5
#else
#define NAME_ROW 11
#endif
    wide(NAME_ROW - 2, PAL_HEAD, "WHAT'S YOUR NAME?");
    wide(NAME_ROW + 3, PAL_TEXT, "TYPE IT, THEN " TXT_RETURN);
#else
    scr_row(8, PAL_HEAD);
    centre(8, "WHAT'S YOUR NAME?");
    scr_row(11, PAL_HILITE);
#endif
#ifdef NAME_WHEEL
    centre(16, "UP/DOWN: LETTER  " TXT_FIRE ": TAKE IT");
#if defined(__SMS__) || defined(__ATARI7800__)
    centre(18, "LEFT: BACK  PAUSE: DONE");
#else
    centre(18, "LEFT: BACK  START: DONE");
#endif
#elif !defined(__OSIC1P__)
    centre(16, "TYPE IT, THEN " TXT_RETURN);
#endif
    scr_show();
    for (;;) {
#ifdef __OSIC1P__                       /* (drawn where it shows: only when it changes) */
        if (n != drawn) {
            char typed_name[NAME_LEN + 2];
            memset(typed_name, ' ', sizeof(typed_name));      /* (it stays where it starts) */
            memcpy(typed_name, my_name, n);
            typed_name[n] = '_';
            typed_name[NAME_LEN + 1] = 0;
            drawn = n;
            wide(NAME_ROW, PAL_HILITE, typed_name);
        }
#else
        scr_clear_row(11);
        scr_text(11, (SCR_COLS - NAME_LEN) / 2, my_name);
#ifdef NAME_WHEEL
        if (n < NAME_LEN) {
            c[0] = wheel[w];
            scr_text(11, (SCR_COLS - NAME_LEN) / 2 + n, c);
        }
#endif
#ifdef __ATARI7800__                    /* (its letters fill their cells: arrows, not an inverse one) */
        scr_clear_row(10);
        scr_clear_row(12);
        if (n < NAME_LEN) {
            scr_text(10, (SCR_COLS - NAME_LEN) / 2 + n, "\x1C");
            scr_text(12, (SCR_COLS - NAME_LEN) / 2 + n, "\x1D");
        }
#else
        scr_inverse(11, (SCR_COLS - NAME_LEN) / 2 + n, 1);
#endif
#endif
        tick();
#ifdef __NES__                          /* (START, B: src/nes/input.c's ESC and M) */
        ev_key = ev_key == KEY_ESC ? KEY_RETURN : ev_key == 'M' ? KEY_BACK : KEY_NONE;
#elif defined(__SMS__) || defined(__ATARI7800__)    /* (Pause, 2: src/sms/input.c's and src/atari7800/input.c's S and M) */
        ev_key = ev_key == 'S' || ev_key == KEY_ESC ? KEY_RETURN : ev_key == 'M' ? KEY_BACK : KEY_NONE;
#endif
        if (ev_key == KEY_RETURN && n)
            break;
#ifdef NAME_WHEEL
        if (pressed(IN_UP))
            w = w ? w - 1 : sizeof(wheel) - 2;
        else if (pressed(IN_DOWN))
            w = w < sizeof(wheel) - 2 ? w + 1 : 0;
        else if ((pressed(IN_RIGHT) || ev_btn) && n < NAME_LEN)
            ev_key = wheel[w];
        else if (pressed(IN_LEFT))
            ev_key = KEY_BACK;
        tick_dir();
#endif
        if (ev_key == KEY_BACK && n)
            my_name[--n] = 0;
        else if (n < NAME_LEN && ((ev_key >= 'A' && ev_key <= 'Z') || (ev_key >= '0' && ev_key <= '9'))) {
            my_name[n++] = ev_key;
            my_name[n] = 0;
            snd_cue(UI_TICK, 0);
        }
    }
#ifdef __OSIC1P__
    input_digits = 0;
#endif
}

/* The server's rooms: pick one. 1: srv_table is it; 0: none, or ESC. */
uint8_t room_list(void)
{
    uint8_t n, i, cur = 0, k;
    char line[LINE_BUF], *p;
#if SCR_COLS < 32
    static const char *const phase[] = { "WAIT", "HOLE", "HOLE", "ENDS" };
#else
    static const char *const phase[] = { "WAITING", "ON HOLE", "ON HOLE", "FINISHING" };
#endif
    message("ASKING FOR THE ROOMS", srv_host, 1);
    n = net_rooms();
    if (!n) {
        message("NO ANSWER FROM", srv_host, 0);
        return 0;
    }
    scr_begin();
    scr_row(1, PAL_TITLE);
    centre(1, "FUJINET GOLF: THE ROOMS");
#if SCR_COLS < 32
#define ROOM_COL 1
#define ROOM_NAME 11
    scr_text(4, ROOM_COL, "ROOM       IN");
#elif SCR_COLS < 40
#define ROOM_COL 1
#define ROOM_NAME 13
    scr_text(4, ROOM_COL, "ROOM         PLAYERS");
#else
#define ROOM_COL 4
#define ROOM_NAME 14
    scr_text(4, 4, "ROOM          PLAYERS");
#endif
#ifdef __NES__
    centre(21, "PAD, THEN A.  START: BACK");
#elif defined(__SMS__)
    centre(21, "PAD, THEN 1.  2 + PAUSE: BACK");
#elif defined(__SPECTRUM__)             /* (32 columns, and longer words) */
    centre(21, "Q/A, THEN " TXT_FIRE ".  " TXT_ESC ": BACK");
#elif SCR_COLS < 32
    centre(21, "Q A, THEN " TXT_FIRE);
    centre(22, TXT_ESC ": BACK");
#else
    centre(21, "UP/DOWN, THEN " TXT_FIRE ".  " TXT_ESC ": BACK");
#endif
    scr_show();
    for (;;) {
        for (i = 0; i < n; ++i) {
            scr_row(6 + i, i == cur ? PAL_HILITE : PAL_TEXT);
            scr_clear_row(6 + i);
            memset(line, ' ', ROOM_NAME);
#if SCR_COLS < 32
            for (k = 0; k < 10 && rooms[i][8 + k]; ++k)
                line[k] = rooms[i][8 + k];
            p = numstr(line + ROOM_NAME, rooms[i][20]);
            p = add(p, "/");
#else
            for (k = 0; k < 12 && rooms[i][8 + k]; ++k)
                line[k] = rooms[i][8 + k];
            p = numstr(line + ROOM_NAME, rooms[i][20]);
            p = add(p, " OF ");
#endif
            p = numstr(p, rooms[i][21]);
#if SCR_COLS < 32
            p = add(p, " ");
#elif SCR_COLS < 40
            p = add(p, "  ");
#else
            p = add(p, "   ");
#endif
            p = add(p, phase[rooms[i][22] & 3]);
            if (rooms[i][22] == PH_PLAY || rooms[i][22] == PH_CARD) {
                p = add(p, " ");
                numstr(p, rooms[i][23]);
            }
            scr_text(6 + i, ROOM_COL, line);
        }
        do {
            tick();
            if (net_poll() == NET_LOST)
                return 0;
            if (ev_key == KEY_ESC)
                return 0;
            if (ev_btn || ev_key == KEY_RETURN) {
                for (k = 0; k < ROOM_LEN && rooms[cur][k]; ++k)
                    srv_table[k] = rooms[cur][k] >= 'A' && rooms[cur][k] <= 'Z' ? rooms[cur][k] + 32 : rooms[cur][k];
                srv_table[k] = 0;
                snd_cue(UI_GO, 0);
                return 1;
            }
            i = cur;
            if (pressed(IN_UP) && cur)
                --cur;
            if (pressed(IN_DOWN) && cur + 1 < n)
                ++cur;
            tick_dir();
        } while (i == cur);
        snd_cue(UI_TICK, 0);
    }
}

#ifdef __APPLE2__                       /* (below the picture's page: golf.cfg) */
#pragma code-name (push, "LOWCODE")
#pragma rodata-name (push, "LOWDATA")
#endif
/* Going into a room: to play, or to watch? The stick picks, FIRE takes. */
uint8_t ask_play(void)
{
    uint8_t i;
    scr_begin();
#ifdef __OSIC1P__                       /* (whole lines; with no colour only a '>' shows the pick) */
    wide(ASK_ROW - 4, PAL_TITLE, "GOING INTO");
    wide(ASK_ROW - 2, PAL_HEAD, srv_table);
    wide(ASK_ROW + 4, PAL_TEXT, TXT_STICK ", THEN " TXT_FIRE);
    wide(ASK_ROW + 6, PAL_TEXT, TXT_ESC ": BACK");
#else
    scr_row(ASK_ROW - 4, PAL_TITLE);
    centre(ASK_ROW - 4, "GOING INTO");
    centre(ASK_ROW - 2, srv_table);
    centre(ASK_ROW + 5, TXT_STICK ", THEN " TXT_FIRE);
    centre(ASK_ROW + 7, TXT_ESC ": BACK");
#endif
    scr_show();
    for (;;) {                          /* (a row's words after its colours: some screens need it) */
#ifdef __OSIC1P__
        wide(ASK_ROW, watching ? PAL_TEXT : PAL_HILITE, watching ? "  PLAY  " : "> PLAY  ");
        wide(ASK_ROW + 2, watching ? PAL_HILITE : PAL_TEXT, watching ? "> WATCH " : "  WATCH ");
#else
        scr_row(ASK_ROW, watching ? PAL_TEXT : PAL_HILITE);
        centre(ASK_ROW, "PLAY");
        scr_row(ASK_ROW + 2, watching ? PAL_HILITE : PAL_TEXT);
        centre(ASK_ROW + 2, "WATCH");
#endif
        do {
            tick();
            if (ev_key == KEY_ESC)
                return 0;
            if (ev_btn || ev_key == KEY_RETURN) {
                snd_cue(UI_GO, 0);
                return 1;
            }
            i = pressed(IN_DOWN) || pressed(IN_RIGHT) ? 1 : pressed(IN_UP) || pressed(IN_LEFT) ? 0 : watching;
            tick_dir();
        } while (i == watching);
        watching = i;
        snd_cue(UI_TICK, 0);
    }
}
#ifdef __APPLE2__
#pragma rodata-name (pop)
#pragma code-name (pop)
#endif
#ifdef __OSIC1P__
#pragma rodata-name (pop)
#pragma code-name (pop)
#endif
