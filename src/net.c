/*
 * net.c -- the stream protocol (docs/PROTOCOL.md) over the link (nstrans.h).
 *
 * The server keeps four documents for us, at our picture's shape: the
 * CATALOG (once), the STATE (patches to a staged copy, then a commit), the
 * SCENE (the picture, decoded as it comes: view.h) and each shot's SCRIPT
 * (segments into script[], played by play.c). We report what we took from
 * the ring (credit) so it never sends more than the ring holds. From
 * FujiBarrage's (FujiBlast's and M.U.L.E.'s before it).
 */
#include <string.h>
#include "game.h"
#include "nstrans.h"
#include "plat.h"

#define PING_EVERY 300          /* frames between keepalives (each is answered) */
#ifdef __ATARI__
#define DEAD_AFTER 540          /* (FujiNet redials a lost connection by itself, and the server
                                 * does not know the new one: a PING gone unanswered is enough) */
#else
#define DEAD_AFTER 900          /* frames without a frame: the link is gone */
#endif
#define ASK_AGAIN  60           /* HELLO unanswered: again */
#define RESYNC_GAP 30           /* frames between RESYNCs */
#define ANSWER     150          /* frames a RESYNC's STATE, or a scene's next piece, may take */
#define QUIET_SAY  60           /* frames of silence before a quiet credit (and every 256 after) */

uint8_t st[STATE_LEN];
#if defined(__CC65__) && !defined(__APPLE2__)   /* (the Apple's BSS has the room) */
#pragma bss-name (push, "HIGH")
#endif
static uint8_t stage[STATE_LEN];
uint8_t rooms[MAX_ROOMS][ROOM_REC];
uint8_t courses[COURSE_PAGE][COURSE_REC];
uint8_t script[SCRIPT_BUF];
#if defined(__CC65__) && !defined(__APPLE2__)
#pragma bss-name (pop)
#endif
uint16_t course_first, course_total;
uint8_t course_n;
uint8_t net_err, net_heard, net_wait;
uint8_t net_resyncs;                    /* (for the rigs: how often a frame was lost) */
#ifdef NET_DEBUG
uint8_t net_bad[3][136];
#endif
uint8_t net_why[4];                     /* ...and why: a bad frame, a scene's piece, a script's, the link's errors */
uint8_t catalog[CAT_MAX];
uint16_t cat_len;
uint16_t seg_len;
uint8_t seg_ready, seg_sid, seg_no, seg_flags;
#ifdef APPLE2GS                 /* (this file's page, BSSG, is full) */
#pragma bss-name (push, "BSS")
#endif
char net_text[N_TEXTS][TEXT_W + 2];
#ifdef APPLE2GS
#pragma bss-name (pop)
#endif
uint8_t net_said;

#ifdef TEST_NO_NET
/* a test build with no room for the link (the 5200's: its fixture fills the
 * cartridge): the offline scenes only */
uint8_t net_open(void) { return 0; }
void net_hello(void) {}
uint8_t net_poll(void) { return NET_NONE; }
uint8_t net_rooms(void) { return 0; }
void net_courses(uint16_t first) { (void)first; }
uint8_t net_act(uint8_t act, const uint8_t *args, uint8_t n) { (void)act; (void)args; (void)n; return 1; }
void net_done(void) { seg_ready = 0; }
void net_leave(void) {}
void net_close(void) {}
void nst_close(void) {}
#else
static uint8_t link, joined, seq, credited, resync_hold, resync_owed, d_owed, d_sid, d_seg;
static uint8_t room_n, room_have;
static uint16_t quiet, q_ping, scene_off;
static uint8_t q_ask, q_d;
static uint8_t q_sync, q_view, q_act;   /* frames since a RESYNC (0: answered), a scene's piece, an action */
static uint8_t last_act[10], last_n;    /* the action, till it is answered */

static void send_d(void);
static uint8_t raw[40];

/* a + b, mod 255, with no division (256 is 1, mod 255) */
static uint8_t add255(uint8_t a, uint8_t b)
{
    a += b;
    if (a < b)
        ++a;
    return a == 255 ? 0 : a;
}

/* A frame: COBS of type, payload, Fletcher-16; then 0. */
static void send(uint8_t type, const uint8_t *p, uint8_t n)
{
    uint8_t s1 = 0, s2 = 0, i, from = 0;
    raw[0] = type;
    memcpy(raw + 1, p, n);
    ++n;
    for (i = 0; i < n; ++i) {
        s1 = add255(s1, raw[i]);
        s2 = add255(s2, s1);
    }
    raw[n++] = s1;
    raw[n++] = s2;
    for (i = 0; i <= n; ++i) {
        if (i == n || raw[i] == 0) {
            nst_put(i - from + 1);
            for (; from < i; ++from)
                nst_put(raw[from]);
            ++from;
        }
    }
    nst_put(0);
}

static void send_credit(void)
{
    credited = nst_taken;
    send(SC_CREDIT, &credited, 1);
}

/* something was lost: the state, the scene and the script again, whole */
static void resync(void)
{
    uint8_t r[3];
    resync_owed = 1;
    if (resync_hold)
        return;
    r[0] = nst_taken;
    r[1] = (uint8_t)cat_len;
    r[2] = cat_len >> 8;
    credited = nst_taken;
    send(SC_RESYNC, r, 3);
    ++net_resyncs;
    seg_len = 0;
    resync_hold = RESYNC_GAP;
    q_sync = 1;
    resync_owed = 0;
}

#ifdef VIEW_AGAIN
/* The picture went under a text screen (one bitmap for both) and was too
 * long to keep: the state, the scene and the script again, though no frame
 * was lost. */
void net_again(void)
{
    uint8_t n = net_resyncs;
    resync();
    net_resyncs = n;
}
#endif

uint8_t net_open(void)
{
    if (link)
        return 1;
    joined = 0;
    credited = 0;
    quiet = q_ping = q_ask = 0;
    link = nst_open(srv_host, srv_port);
    return link;
}

static void hello_frame(void)
{
#define h stage                         /* (nothing is staged yet; net_hello clears it after) */
    h[0] = PROTO_VERSION;
    h[H_FLAGS] = watching ? HELLO_WATCH : 0;
    h[H_TEXT] = TEXT_W;
    strncpy((char *)h + H_ROOM, srv_table, ROOM_LEN);
    strncpy((char *)h + H_NAME, my_name, NAME_LEN);
    h[H_W] = (uint8_t)VIEW_W;
    h[H_W + 1] = VIEW_W >> 8;
    h[H_H] = VIEW_H;
    h[H_PAR] = VIEW_PAR;
    h[H_HZ] = plat_hz();
    h[H_FAMILY] = VIEW_FAMILY;
    h[H_P1] = VIEW_P1;
    h[H_P2] = VIEW_P2;
    h[H_P3] = VIEW_P3;
    h[H_FG] = (uint8_t)VIEW_FG;
    h[H_FG + 1] = VIEW_FG >> 8;
    h[H_BUF] = (uint8_t)SCRIPT_BUF;
    h[H_BUF + 1] = SCRIPT_BUF >> 8;
    h[H_CAPS] = PLAT_CAPS;
    h[H_PLAT] = PLAT_ID;
#ifdef VIEW_FG2
    h[H_FG2] = (uint8_t)VIEW_FG2;
    h[H_FG2 + 1] = VIEW_FG2 >> 8;
#endif
    send(SC_HELLO, h, HELLO_LEN_TXT);
#undef h
}

void net_hello(void)
{
    joined = 1;
    net_heard = 0;
    net_err = 0;
    quiet = q_ping = q_ask = 0;
    resync_owed = q_sync = q_view = net_wait = 0;
    cat_len = 0;
    cat_ok = 0;
    seg_len = seg_ready = 0;
    seg_sid = 0;
    view_sv = 0;
    view_whole = 0;
    memset(stage, 0, sizeof(stage));
    memset(net_text, 0, sizeof(net_text));
    net_text[TEXT_TALK][0] = net_text[TEXT_WATCH][0] = ' ';
    hello_frame();
    memset(stage, 0, HELLO_LEN_TXT);
}

static void drop(void)
{
    nst_close();
    link = joined = 0;
}

/* one frame, in nst_buf (n bytes: type, payload) */
static uint8_t frame(uint8_t n)
{
    uint8_t *p = nst_buf + 1;
    uint16_t off, i;
    uint8_t len;
    char *t;
    switch (nst_buf[0]) {
    case CS_PATCH:
        if (n > 122 && !(p[0] | p[1]) && p[2] >= 122)
            q_sync = 0;                 /* the STATE from its start: our RESYNC was heard */
        for (i = 1; i + 3 <= n; i += len) {
            off = nst_buf[i] | W16(nst_buf[i + 1]) << 8;
            len = nst_buf[i + 2];
            i += 3;
            if (i + len > n || off + len > STATE_LEN)
                break;
            memcpy(stage + off, nst_buf + i, len);
        }
        break;
    case CS_COMMIT:
        if (joined) {
            memcpy(st, stage, STATE_LEN);
            net_heard = 1;
            if (p[0] == seq)
                net_wait = 0;
            return NET_STATE;
        }
        break;
    case CS_ROOM:
        if (n >= 3 + ROOM_REC && p[0] < MAX_ROOMS) {
            memcpy(rooms[p[0]], p + 2, ROOM_REC);
            room_have |= 1 << p[0];
        }
        if (n >= 3)
            room_n = p[1] > MAX_ROOMS ? MAX_ROOMS : p[1];
        break;
    case CS_COURSE:
        if (n >= 5) {
            off = LE16(p);
            course_total = LE16(p + 2);
            if (course_n == 0xFF)
                course_n = 0;
            if (n >= 5 + COURSE_REC && off >= course_first && off < course_first + COURSE_PAGE) {
                len = (uint8_t)(off - course_first);
                memcpy(courses[len], p + 4, COURSE_REC);
                if (len >= course_n)
                    course_n = len + 1;
            }
        }
        break;
    case CS_TEXT:
        len = n - 2;                    /* (the letters) */
        if (len <= TEXT_W && p[0] < N_TEXTS) {
            t = net_text[p[0]] + 1;
            memcpy(t, p + 1, len);
            t[len] = 0;
            net_said = 1;
        }
        break;
    case CS_ERROR:
        net_err = p[0];
        return NET_ERROR;
    case CS_CATALOG:
        off = LE16(p);
        if (off == cat_len && cat_len + n - 3 <= CAT_MAX) {
            memcpy(catalog + cat_len, p + 2, n - 3);
            cat_len += n - 3;
        }
        break;
    case CS_SCENE:
        if (n < 6)
            break;
        q_view = 0;
        off = LE16(p + 2);
        if (off == 0) {
            view_begin(p[0]);
            scene_off = 0;
        }
        if (p[0] != view_sv || off != scene_off) {
            ++net_why[1];
            resync();                   /* a frame of it missing */
            break;
        }
        view_feed(p + 4, n - 5);
        scene_off += n - 5;
        break;
    case CS_SCRIPT:
        off = LE16(p + 3);
        if (off == 0) {
            seg_len = 0;
            seg_sid = p[0];
            seg_no = p[1];
            seg_ready = 0;
        }
        if (p[0] != seg_sid || p[1] != seg_no || off != seg_len || seg_len + n - 6 > SCRIPT_BUF) {
            ++net_why[2];
            resync();
            break;
        }
        memcpy(script + seg_len, p + 5, n - 6);
        seg_len += n - 6;
        if (p[2] & S_LAST_FRAME) {
            seg_ready = 1;
            seg_flags = p[2];
            return NET_SCRIPT;
        }
        break;
    }
    return NET_NONE;
}

uint8_t net_poll(void)
{
    uint8_t n, r = NET_NONE, f;
    if (!link)
        return NET_LOST;
    if (nst_lost()) {
        drop();
        return NET_LOST;
    }
    if (resync_hold)
        --resync_hold;
    else if (resync_owed)
        resync();
    while ((n = nst_frame()) != 0) {
        tap();                          /* (a picture's frames are long work) */
        quiet = q_ping = q_ask = 0;
        d_owed = 0;
        if (n == 255) {
#ifdef NET_DEBUG                        /* (a rig's build: the bad frames' bytes, as the decoder left them) */
            if (net_why[0] < 3)
                memcpy(net_bad[net_why[0]], nst_buf, 136);
#endif
            ++net_why[0];
            resync();
            continue;
        }
#ifdef CREDIT_FIRST                     /* (the next bytes set off while these are decoded) */
        if ((uint8_t)(nst_taken - credited) >= 48)
            send_credit();
#endif
        f = frame(n);
        if (f == NET_STATE)
            r = NET_STATE;
        else if (f == NET_ERROR || f == NET_SCRIPT) {
            r = f;
            break;
        }
    }
    if ((uint8_t)(nst_taken - credited) >= 48)
        send_credit();
    if (nst_garbled()) {
        ++net_why[3];
        resync();
    }
    ++quiet;
    /* Nothing for a second: say so. A byte lost on the way was counted by
     * the server and never by us; told the link is quiet, the server takes
     * our count for its own (or the window would stay that much smaller). */
    if ((uint8_t)quiet == QUIET_SAY) {
        uint8_t c[2];
        c[0] = credited = nst_taken;
        c[1] = CREDIT_QUIET;
        send(SC_CREDIT, c, 2);
    }
    if (++q_ping == PING_EVERY) {
        q_ping = 0;
        send_credit();
        send(SC_PING, 0, 0);
    }
    if (++q_ask == ASK_AGAIN) {
        q_ask = 0;
        if (joined && !net_heard)
            hello_frame();
    }
    if (net_wait && ++q_act == ASK_AGAIN) {     /* our action was lost, or its answer */
        q_act = 0;                      /* (the server knows it by its seq) */
        send(SC_ACT, last_act, last_n);
    }
    if (q_sync && ++q_sync == ANSWER)   /* our RESYNC was lost */
        resync();
#ifndef VIEW_AGAIN                      /* (those let a picture go under a text screen) */
    /* The scene the STATE means is not here, or not all of it, and no more
     * comes: a piece was lost whole, so nothing after it showed that. */
    if (net_heard && st[O_PHASE] == PH_PLAY && st[O_SV] && (!view_whole || view_sv != st[O_SV])) {
        if (++q_view == ANSWER) {
            q_view = 0;
            ++net_why[1];
            resync();
        }
    } else {
        q_view = 0;
    }
#endif
    if (d_owed && ++q_d == ASK_AGAIN) { /* our D may have been lost */
        q_d = 0;
        send_d();
    }
    if (quiet > DEAD_AFTER) {
        drop();
        return NET_LOST;
    }
    return r;
}

static void send_d(void)
{
    uint8_t d[3];
    d[0] = d_sid;
    d[1] = d_seg;
    d[2] = nst_taken;
    credited = nst_taken;
    send(SC_DONE, d, 3);
    d_owed = 1;
    q_d = 0;
}

/* the segment is played */
void net_done(void)
{
#ifdef TEST_SCENES
    if (!link) {                        /* (an offline scene: nobody to tell) */
        seg_ready = 0;
        return;
    }
#endif
    d_sid = seg_sid;
    d_seg = seg_no;
    seg_ready = 0;
    send_d();
}

/* The room list (blocking): asked again until it comes. */
uint8_t net_rooms(void)
{
    uint16_t t;
    uint8_t want;
    if (!net_open())
        return 0;
    room_n = 0xFF;
    room_have = 0;
    for (t = 0; t < 600; ++t) {
        if (room_n == 0xFF && t % ASK_AGAIN == 0)
            send(SC_ROOMS, 0, 0);
        frame_wait();
        if (net_poll() == NET_LOST)
            return 0;
        if (room_n != 0xFF) {
            want = (uint8_t)((1 << room_n) - 1);
            if ((room_have & want) == want)
                return room_n;
        }
    }
    return 0;
}

void net_courses(uint16_t first)
{
    uint8_t a[2];
    course_first = first;
    course_n = 0xFF;
    a[0] = (uint8_t)first;
    a[1] = first >> 8;
    send(SC_COURSES, a, 2);
}

uint8_t net_act(uint8_t act, const uint8_t *args, uint8_t n)
{
    if (++seq == 0)
        seq = 1;
    last_act[0] = seq;
    last_act[1] = act;
    if (n > 8)
        n = 8;
    memcpy(last_act + 2, args, n);
    last_n = 2 + n;
    q_act = 0;
    net_wait = 1;
    send(SC_ACT, last_act, last_n);
    return seq;
}

void net_leave(void)
{
    if (joined)
        net_act(ACT_LEAVE, 0, 0);
    joined = 0;
}

void net_close(void)
{
    if (link) {
        if (joined)
            send(SC_BYE, 0, 0);
        drop();
    }
}
#endif
