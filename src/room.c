/*
 * room.c -- the waiting room (who is here, the course, the host's
 * settings) and the scorecard, on a text screen.
 */
#include <string.h>
#include "game.h"
#include "scr.h"
#include "input.h"
#include "plat.h"
#include "sound.h"

#if SCR_COLS < 32               /* (24 rows of 24, which a 48x12 screen shows folded after the seats) */
#define ROW_COURSE 1
#define ROW_SEATS  4
#define ROW_SETS   13
#else
#define ROW_COURSE 2
#define ROW_SEATS  5
#define ROW_SETS   14
#endif
#define ROW_HELP   23
#define ROW_WATCH  (ROW_SETS - 1)
#define ROW_YOU    (ROW_SETS + N_SETTINGS)
enum { L_COURSE, L_SETS, L_YOU = L_SETS + N_SETTINGS, N_LINES };    /* what the bar goes down */

static uint8_t cur, typed_n, asked, pend;
static uint16_t typed;
#ifdef __ATARI7800__            /* (zero page has the room: golf-a78.cfg) */
#pragma bss-name (push, "ZPBUF")
#endif
static char line[LINE_BUF];
#ifdef __ATARI7800__
#pragma bss-name (pop)
#endif

/* a whole row at once: no blank moment */
static void row(uint8_t r, uint8_t pal, const char *s)
{
    static char b[LINE_BUF];
    uint8_t n = strlen(s);
    if (n > SCR_COLS)
        n = SCR_COLS;
    memset(b, ' ', SCR_COLS);
    memcpy(b, s, n);
    b[SCR_COLS] = 0;
    scr_row(r, pal);
    scr_text(r, 0, b);
    tap();
}

static char *field(char *p, const uint8_t *s, uint8_t n)
{
    while (n-- && *s)
        *p++ = *s++;
    *p = 0;
    return p;
}

/* are we playing or watching, and how to change that */
static const char *you(const char *how)
{
    char *p = add(line, my_seat == NONE ? " YOU: WATCHING" : " YOU: PLAYING ");
    p = add(p, how);
    add(p, my_seat == NONE ? "PLAY" : "WATCH");
    return line;
}

/* sit down, or stand up and watch. The next STATE says if there was a seat. */
static void change(void)
{
    watching = my_seat != NONE;
    net_act(watching ? ACT_LEAVE : ACT_SIT, 0, 0);
    snd_cue(UI_TICK, 0);
}

/* a row of the server's words */
static void said(uint8_t r, uint8_t pal, uint8_t which)
{
    row(r, pal, net_text[which]);
}

#ifdef __OSIC1P__                /* (two screens' rows) */
#define help(s) row(ROW_HELP, PAL_HEAD, s)
#else
static void help(const char *s)
{
    row(ROW_HELP, PAL_HEAD, s);
}
#endif

#ifdef __OSIC1P__                /* (the waiting room is the ROOM overlay's, the scorecard PLAY's: src/osic1p/ovl.s) */
#pragma code-name (push, "OVRCODE")
#pragma rodata-name (push, "OVRRODATA")
#endif
static uint8_t host(void)
{
    return my_seat != NONE && my_seat == st[O_HOST];
}

/* where the bar is: only the host has more than the one line */
static uint8_t at(void)
{
    return host() ? cur : L_YOU;
}

static void wait_draw(void)
{
    uint8_t i, k;
    char *p, v[24];
#if SCR_COLS < 32
    p = add(line, input_digits ? " COURSE " : " #");
    if (input_digits) {
        if (typed_n)
            p = numstr(p, typed);
        add(p, "_ (" TXT_RETURN ")");
#else
    p = add(line, " COURSE ");
    if (typed_n) {
        p = numstr(p, typed);
        add(p, "_   (" TXT_RETURN ")");
#endif
    } else {
        p = numstr(p, ST16(O_COURSE));
#if SCR_COLS < 32
        p = add(p, " ");
#else
        p = add(p, "  ");
#endif
        field(p, st + O_CNAME, COURSE_NAME);
    }
    row(ROW_COURSE, at() == L_COURSE ? PAL_HILITE : PAL_HEAD, line);
#if SCR_COLS < 40
    p = add(line, " BY ");
#else
    p = add(line, "        BY ");
#endif
    p = field(p, st + O_CAUTHOR, AUTHOR_LEN);
#if SCR_COLS < 32
    row(ROW_COURSE + 1, PAL_TEXT, line);
    p = add(line, " ");
#else
    p = add(p, ", ");
#endif
    p = numstr(p, st[O_CHOLES]);
    addnum(p, " HOLES, PAR ", st[O_CPAR]);
#if SCR_COLS < 32
    row(ROW_COURSE + 2, PAL_TEXT, line);
#else
    row(ROW_COURSE + 1, PAL_TEXT, line);
#endif
    for (i = 0; i < SEATS; ++i) {
        line[0] = ' ';
        line[1] = '1' + i;
        line[2] = ' ';
        line[3] = 0;
        k = SEAT(i, S_FLAGS);
        if (k & SF_USED) {
            p = field(line + 3, (const uint8_t *)SEAT_NAME(i), NAME_LEN);
            p = pad(p, line + 13);
            *p = 0;
            if (i == st[O_HOST])
                p = add(p, "HOST");
            if (i == my_seat)
                add(p, i == st[O_HOST] ? " (YOU)" : "YOU");
        }
#ifdef __NES__                          /* (two seats' rows share their colours) */
        row(ROW_SEATS + i, PAL_SEAT + i, line);
#else
        row(ROW_SEATS + i, (k & SF_USED) ? PAL_SEAT + i : PAL_DIM, line);
#endif
    }
    row(ROW_YOU, at() == L_YOU ? PAL_HILITE : PAL_TEXT, you(TXT_YOU));
    wait_text();
    for (i = 0; i < N_SETTINGS; ++i) {
        cat_label(i, v);
#if SCR_COLS < 32
        p = add(line, " ");
        p = add(p, v);
        p = pad(p, line + 12);
#else
        p = add(line, "   ");
        p = add(p, v);
        p = pad(p, line + 16);
#endif
        cat_value(i, st[O_SET + i], v);
        add(p, v);
        row(ROW_SETS + i, at() == L_SETS + i ? PAL_HILITE : PAL_TEXT, line);
    }
#if SCR_COLS < 32
    if (host()) {
        row(ROW_HELP - 1, PAL_HEAD, " Q A O P  N: COURSE NO.");
        help(" SPACE: PLAY ESC: LEAVE");
        return;
    }
    row(ROW_HELP - 1, PAL_HEAD, my_seat == NONE ? " WATCHING" : " WAITING FOR THE HOST");
    help(" " TXT_ESC ": LEAVE");
#elif SCR_COLS < 40
    if (host())
#ifdef __SPECTRUM__                     /* (a keyboard first) */
        help(" SPACE:PLAY QAOP:SET 0-9:COURSE");
#elif defined(__NES__)                  /* (no digits: the pad goes along the courses) */
        help(" A: PLAY  PAD: SET  START: LEAVE");
#elif defined(__SMS__)
        help(" 1:PLAY PAD:SET 2+PAUSE:LEAVE");
#else
        help(" FIRE:PLAY STICK:SET 0-9:COURSE");
#endif
    else if (my_seat == NONE)
        help(" " TXT_ESC ": LEAVE");
    else
        help(TXT_WAIT_HOST);
#else
#ifdef __ATARI7800__                    /* (no digits: the stick goes along the courses) */
    if (host())
        help(" 1: PLAY  STICK: CHANGE  RESET: LEAVE");
#else
    if (host())
        help(" " TXT_FIRE ": PLAY" TXT_GAP TXT_STICK ": CHANGE" TXT_GAP "0-9: COURSE");
#endif
    else if (my_seat == NONE)
        help(" " TXT_ESC ": LEAVE");
    else
        help(" WAITING FOR THE HOST.   " TXT_ESC ": LEAVE");
#endif
}

void wait_text(void)
{
    said(ROW_WATCH, PAL_TEXT, TEXT_WATCH);
}

void wait_enter(void)
{
    scr_begin();
#if SCR_COLS < 32
    input_digits = 0;
    add(add(line, " GOLF ROOM "), srv_table);
#else
    add(add(line, " FUJINET GOLF: ROOM "), srv_table);
#endif
    row(0, PAL_TITLE, line);
    cur = typed_n = pend = 0;
    asked = 0;
    wait_draw();
    scr_show();
}

void wait_state(void)
{
    wait_draw();
}

/* the course next to ours in the list: dir -1 or 1. 0: not known (yet) */
static uint16_t neighbour(int8_t dir)
{
    uint8_t i;
    uint16_t num = ST16(O_COURSE);
    if (course_n == 0xFF || course_n == 0)
        return 0;
    for (i = 0; i < course_n; ++i)
        if (LE16(courses[i]) == num)
            break;
    if (i == course_n) {                /* not on this page: its first */
        return LE16(courses[0]);
    }
    if (dir > 0) {
        if (i + 1 < course_n)
            return LE16(courses[i + 1]);
        if (course_first + course_n < course_total) {
            net_courses(course_first + COURSE_PAGE);
            pend = 1;
        }
        return 0;
    }
    if (i)
        return LE16(courses[i - 1]);
    if (course_first) {
        net_courses(course_first >= COURSE_PAGE ? course_first - COURSE_PAGE : 0);
        pend = 2;
    }
    return 0;
}

static void pick(uint16_t num)
{
    uint8_t a[2];
    if (!num)
        return;
    a[0] = (uint8_t)num;
    a[1] = num >> 8;
    net_act(ACT_COURSE, a, 2);
    snd_cue(UI_TICK, 0);
}

void wait_frame(void)
{
    uint8_t a[2], n, was = cur, redraw = 0;
    if (ev_key == 'W' || (at() == L_YOU && (pressed(IN_LEFT) || pressed(IN_RIGHT)))) {
        change();
        tick_dir();
        return;
    }
    if (!host()) {
        tick_dir();
        return;
    }
    if (!asked) {                       /* the host wants the list of courses */
        asked = 1;
        net_courses(0);
    }
    if (pend && course_n != 0xFF) {     /* the page we stepped onto came */
        if (course_n)
            pick(LE16(courses[pend == 1 ? 0 : course_n - 1]));
        pend = 0;
    }
#if SCR_COLS < 32                       /* (N: a number is typed, the joystick's keys digits meanwhile) */
    if (ev_key == 'N' && !input_digits) {
        input_digits = 1;
        cur = was = typed_n = 0;
        redraw = 1;
    } else if (input_digits && !typed_n && (ev_btn || ev_key == KEY_RETURN || ev_key == KEY_BACK)) {
        input_digits = 0;
        redraw = 1;
    } else if (!input_digits) {
        if (ev_key >= '0' && ev_key <= '9')
            ev_key = KEY_NONE;
    }
    if (redraw)
        ev_btn = ev_key = 0;
#endif
    if (ev_key >= '0' && ev_key <= '9' && typed_n < 4) {
        typed = typed_n ? typed * 10 + (ev_key - '0') : ev_key - '0';
        ++typed_n;
        cur = was = 0;                  /* (the number is typed on the course's line) */
        redraw = 1;
    } else if (ev_key == KEY_BACK && typed_n) {
        typed /= 10;
        --typed_n;
        redraw = 1;
    } else if (typed_n && (ev_key == KEY_RETURN || ev_btn)) {
        pick(typed);
        typed_n = 0;
#if SCR_COLS < 32
        input_digits = 0;
#endif
        redraw = 1;
    } else if (ev_btn || ev_key == KEY_RETURN) {
        net_act(ACT_START, 0, 0);
        snd_cue(UI_GO, 0);
    } else if (pressed(IN_UP) && cur) {
        --cur;
    } else if (pressed(IN_DOWN) && cur + 1 < N_LINES) {
        ++cur;
    } else if (pressed(IN_LEFT) || pressed(IN_RIGHT)) {
        if (cur == L_COURSE) {
            pick(neighbour(pressed(IN_RIGHT) ? 1 : -1));
        } else {
            a[0] = cur - L_SETS;
            n = cat_count(a[0]);
            a[1] = st[O_SET + a[0]];
            if (pressed(IN_RIGHT))
                a[1] = a[1] + 1 < n ? a[1] + 1 : 0;
            else
                a[1] = a[1] ? a[1] - 1 : n - 1;
            net_act(ACT_SET, a, 2);
            snd_cue(UI_TICK, 0);
        }
    }
    tick_dir();
    if (was != cur) {
        typed_n = 0;
#if SCR_COLS < 32
        input_digits = 0;
#endif
        snd_cue(UI_TICK, 0);
        redraw = 1;
    }
    if (redraw)
        wait_draw();
}

/* ---- the scorecard ---- */
/* Nine holes across 40 columns; six across 32, on as many pages as that
 * takes. */
#ifdef __OSIC1P__
#pragma rodata-name (pop)
#pragma code-name (pop)
#pragma code-name (push, "OVPCODE")
#pragma rodata-name (push, "OVPRODATA")
#endif
#ifdef SCR_WIDE                 /* (whole lines of the screen: 24 letters, or 48 in 12 rows) */
#define row scr_line
#undef ROW_HELP
#endif
#if defined(SCR_WIDE) && SCR_WIDE < 48
#define CARD_PER 6
#define CARD_END 21
#define CARD_HOLE 3             /* the rows: the holes and their pars, the first seat, the help */
#define CARD_SEAT 6
#define ROW_HELP 22
#elif defined(SCR_WIDE)
#define CARD_PER 9
#define CARD_END 36
#define CARD_HOLE 1
#define CARD_SEAT 3
#define ROW_HELP 11
#elif SCR_COLS < 40
#define CARD_PER 6
#define CARD_END 28             /* where the score against par is */
#else
#define CARD_PER 9
#define CARD_END 36
#endif
#ifndef SCR_WIDE
#define CARD_TALK 14            /* the server's words, who we are, who is watching */
#define CARD_YOU  16
#define CARD_WATCH 17
#elif SCR_WIDE < 48
#define CARD_TALK 15
#define CARD_YOU  17
#define CARD_WATCH 18
#endif                          /* (12 rows: the last seat's, while nobody has it, and the help's) */
#ifndef CARD_HOLE
#define CARD_HOLE 2
#define CARD_SEAT 5
#endif
static uint8_t page, sent_done;

static char *two(char *p, uint8_t v)
{
#if CARD_END != 21                      /* (six holes in twelve letters) */
    *p++ = ' ';
#endif
    *p++ = v >= 10 ? '0' + v / 10 : ' ';
    *p++ = '0' + v % 10;
    *p = 0;
    return p;
}

static char *to_par(char *p, int8_t d)
{
    if (d == 0)
        return add(p, "  E");
#if CARD_END != 21
    *p++ = ' ';
#endif
    *p++ = d < 0 ? '-' : '+';
    return numstr(p, d < 0 ? -d : d);
}

#ifdef LINK_STATS
extern uint8_t net_why[4], net_resyncs, ns_framing, ns_overs, blanks_lost;
#endif

#define AT(f) st[O_SEATS + (f) + rec]         /* (rec: a seat's place in the records) */

void card_draw(void)
{
    uint8_t rec, i, k, n = st[O_ROUND_OF], from = page * CARD_PER, to, v, best = 0x7F, full = 0;
    char *p;
    to = from + CARD_PER < n ? from + CARD_PER : n;
    p = add(line, " ");
    p = field(p, st + O_CNAME, COURSE_NAME);
#if CARD_END == 21                      /* (a row each) */
    row(0, PAL_TITLE, line);
    p = line;
    if (st[O_PHASE] == PH_OVER)
        add(p, " FINAL SCORES");
    else {
        p = add(p, " AFTER ");
#else
    if (st[O_PHASE] == PH_OVER)
        add(p, ": FINAL SCORES");
    else {
        p = add(p, ": AFTER ");
#endif
        p = numstr(p, st[O_ROUND_AT] + (st[O_PHASE] == PH_CARD ? 1 : 0));
        addnum(p, " OF ", n);
    }
#if CARD_END == 21
    row(1, PAL_TITLE, line);
    p = add(line, from ? from == 6 ? " 7-12    " : " 13-18   " : " 1-6     ");
    for (k = from; k < to; ++k)         /* (their last figures: the row says which six) */
        p = two(p, (k + 1) % 10);
#else
    row(0, PAL_TITLE, line);
    p = add(line, " HOLE    ");
    for (k = from; k < to; ++k)
        p = two(p, k + 1);
#endif
    row(CARD_HOLE, PAL_HEAD, line);
    p = add(line, " PAR     ");
    for (k = from; k < to; ++k)
        p = two(p, st[O_CARD_PAR + k]);
    row(CARD_HOLE + 1, PAL_HEAD, line);
    /* the lowest score among those who played every hole so far */
    for (rec = 0; rec < SEATS * SEAT_REC; rec += SEAT_REC)
        if ((AT(S_FLAGS) & SF_USED) && (AT(S_THRU) > full || (AT(S_THRU) == full && (int8_t)AT(S_TO_PAR) < (int8_t)best))) {
            full = AT(S_THRU);
            best = AT(S_TO_PAR);
        }
    for (i = rec = 0; i < SEATS; ++i, rec += SEAT_REC) {
        if (!(AT(S_FLAGS) & SF_USED)) {
            row(CARD_SEAT + i, PAL_DIM, "");
            continue;
        }
        line[0] = ' ';
        p = field(line + 1, (const uint8_t *)SEAT_NAME(i), NAME_LEN);
        p = pad(p, line + 9);
        for (k = from; k < to; ++k) {
            v = st[O_CARD + W16(i) * MAX_HOLES + k];
            if (v)
                p = two(p, v);
            else
#if CARD_END == 21
                p = add(p, " .");
#else
                p = add(p, "  .");
#endif
        }
        p = pad(p, line + CARD_END);
        to_par(p, (int8_t)AT(S_TO_PAR));
        row(CARD_SEAT + i, full && AT(S_THRU) == full && AT(S_TO_PAR) == best ? PAL_HILITE :
            i == my_seat ? PAL_SEAT + i : PAL_TEXT, line);
    }
#ifdef CARD_TALK
    row(CARD_YOU, PAL_TEXT, you(TXT_YOU_CARD));
#endif
    card_text();
#ifdef LINK_STATS                       /* (make atari LINK_STATS=1: what the link has been through) */
    p = addnum(line, " BAD ", net_why[0]);
    p = addnum(p, " SCENE ", net_why[1]);
    p = addnum(p, " SHOT ", net_why[2]);
    addnum(p, " LINK ", net_why[3]);
    row(19, PAL_DIM, line);
    p = addnum(line, " AGAIN ", net_resyncs);
    p = addnum(p, " LATE ", ns_overs);
    p = addnum(p, " NOISE ", ns_framing);
    addnum(p, " BLANKS ", blanks_lost);
    row(20, PAL_DIM, line);
#endif
#if CARD_END == 21
    row(ROW_HELP + 1, PAL_HEAD, n > CARD_PER ? " O P: MORE HOLES" : "");
    if (st[O_PHASE] == PH_PLAY)
        help(" " TXT_CARD ": BACK TO THE HOLE");
    else if (my_seat == NONE || sent_done)
        help(" WAITING FOR THE OTHERS");
    else
        help(" " TXT_FIRE ": GO ON");
#elif SCR_COLS < 40 && !defined(SCR_WIDE)
#ifdef __SPECTRUM__
#define CARD_MORE "O P: MORE HOLES"
#define CARD_ON   "SPACE: GO ON"
#elif defined(__NES__)
#define CARD_MORE "PAD: MORE HOLES"
#define CARD_ON   "A: GO ON"
#elif defined(__SMS__)
#define CARD_MORE "PAD: MORE HOLES"
#define CARD_ON   "1: GO ON"
#else
#define CARD_MORE "STICK: MORE HOLES"
#define CARD_ON   "FIRE: GO ON"
#endif
    if (st[O_PHASE] == PH_PLAY)
        help(n > CARD_PER ? " " CARD_MORE "   " TXT_CARD ": BACK" : " " TXT_CARD ": BACK TO THE HOLE");
    else if (my_seat == NONE || sent_done)
        help(" WAITING FOR THE OTHERS");
    else
        help(n > CARD_PER ? " " CARD_ON "  " CARD_MORE : " " CARD_ON);
#elif !defined(CARD_TALK)       /* (12 rows, no YOU row: W is named here, whatever the phase) */
    {
        uint8_t wait = st[O_PHASE] != PH_PLAY && (my_seat == NONE || sent_done);
        p = add(line, st[O_PHASE] == PH_PLAY ? " " TXT_CARD ": BACK" :
                wait ? " WAITING FOR THE OTHERS" : " " TXT_FIRE ": GO ON");
        if (n > 9 && !wait)
            p = add(p, "   " TXT_STICK ": OTHER NINE");
        add(p, my_seat == NONE ? "   W: PLAY" : "   W: WATCH");
        help(line);
    }
#else
    if (st[O_PHASE] == PH_PLAY)
        help(n > 9 ? " " TXT_STICK ": THE OTHER NINE   " TXT_CARD ": BACK" : " " TXT_CARD ": BACK TO THE HOLE");
    else if (my_seat == NONE || sent_done)
        help(" WAITING FOR THE OTHERS");
    else
        help(n > 9 ? " " TXT_FIRE ": GO ON   " TXT_STICK ": THE OTHER NINE" : " " TXT_FIRE ": GO ON");
#endif
}

void card_text(void)
{
#ifdef CARD_TALK
    said(CARD_TALK, PAL_HEAD, TEXT_TALK);
    said(CARD_WATCH, PAL_TEXT, TEXT_WATCH);
#else
    if (!(SEAT(SEATS - 1, S_FLAGS) & SF_USED))           /* (row, not said: the whole line) */
        row(CARD_SEAT + SEATS - 1, PAL_HEAD, net_text[TEXT_TALK]);
#endif
}

void card_enter(void)
{
    scr_begin();
    page = st[O_ROUND_AT] / CARD_PER;
    sent_done = 0;
    card_draw();
    scr_show();
    if (st[O_PHASE] == PH_OVER)
        snd_cue(UI_TURN, 0);
}

void card_state(void)
{
    card_draw();
}

extern uint8_t play_auto;

void card_frame(void)
{
    if (play_auto == 2 && st[O_PHASE] != PH_PLAY && !sent_done)
        ev_btn = 1;
#if CARD_PER < 9
    if (pressed(IN_RIGHT) && (page + 1) * CARD_PER < st[O_ROUND_OF]) {
        ++page;
        card_draw();
    } else if (pressed(IN_RIGHT) && page) {     /* past the last: the first again */
        page = 0;
        card_draw();
    } else if (pressed(IN_LEFT) && page) {
        --page;
        card_draw();
    }
#else
    if ((pressed(IN_LEFT) || pressed(IN_RIGHT)) && st[O_ROUND_OF] > 9) {
        page ^= 1;
        card_draw();
    }
#endif
    if (ev_key == 'W' || pressed(IN_UP) || pressed(IN_DOWN))
        change();
    if ((ev_btn || ev_key == KEY_RETURN) && st[O_PHASE] != PH_PLAY && my_seat != NONE && !sent_done) {
        net_act(ACT_DONE, 0, 0);
        sent_done = 1;
        snd_cue(UI_SELECT, 0);
        card_draw();
    }
    tick_dir();
}
#ifdef __OSIC1P__
#pragma rodata-name (pop)
#pragma code-name (pop)
#endif
