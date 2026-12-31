/*
 * game.h -- FujiNet Golf's client, platform neutral: the STATE the server
 * pushes (proto.h's layout), the documents it sends (net.c), the screens.
 */
#ifndef GAME_H
#define GAME_H

#include <stdint.h>
#include "proto.h"
#include "view.h"
#include "scr.h"

#define NONE 0xFF
#define CAT_MAX 768

/* the last whole STATE */
extern uint8_t st[STATE_LEN];
#define SEAT(s, f)  st[O_SEATS + ((s) << 4) + (f)]
#define SEAT_NAME(s) ((const char *)st + O_SEATS + ((s) << 4) + S_NAME)
/* CMOC (the CoCo's compiler) works a byte and a byte, or a byte and a
 * small constant, out in a byte, where C's rule is an int: W16 widens one
 * of them first. For every other compiler it is nothing. */
#ifdef _CMOC_VERSION_
#define W16(x)      ((uint16_t)(x))
#else
#define W16(x)      (x)
#endif
#ifdef __CC65__                 /* (low byte first, as it is sent) */
#define ST16(o)     (*(const uint16_t *)(st + (o)))
#define LE16(p)     (*(const uint16_t *)(p))
#else
#define ST16(o)     (st[o] | W16(st[(o) + 1]) << 8)
#define LE16(p)     ((p)[0] | W16((p)[1]) << 8)
#endif

extern char my_name[NAME_LEN + 1];
extern char srv_host[61];
extern uint16_t srv_port;
extern char srv_table[ROOM_LEN + 1];
extern uint8_t my_seat;             /* NONE: watching */
extern uint8_t watching;            /* we mean to watch, not play (a link that drops comes back so) */

/* net.c */
enum { NET_NONE, NET_STATE, NET_ERROR, NET_LOST, NET_SCRIPT };
#define MAX_ROOMS 8
#define COURSE_PAGE 8
extern uint8_t rooms[MAX_ROOMS][ROOM_REC];
extern uint8_t courses[COURSE_PAGE][COURSE_REC];
extern uint16_t course_first, course_total;     /* the page held; how many the server has */
extern uint8_t course_n;                        /* records in the page (0xFF: asked, not here yet) */
extern uint8_t net_err, net_heard;
extern uint8_t net_wait;            /* our last action is not answered yet */
#define TEXT_W (HUD_COLS - 1)                   /* letters in a row of the server's words (after a space) */
extern char net_text[N_TEXTS][TEXT_W + 2];      /* the commentary, who is watching: a space, then the words */
extern uint8_t net_said;                        /* 1: one of them is new (whoever draws it clears this) */
extern uint8_t catalog[CAT_MAX];
extern uint16_t cat_len;
extern uint8_t script[SCRIPT_BUF];
extern uint16_t seg_len;
extern uint8_t seg_ready, seg_sid, seg_no, seg_flags;
uint8_t net_open(void);
void net_hello(void);
uint8_t net_poll(void);
uint8_t net_rooms(void);            /* count, 0: none or no answer */
void net_courses(uint16_t first);   /* ask for a page of the course list */
uint8_t net_act(uint8_t act, const uint8_t *args, uint8_t n);
void net_done(void);                /* the segment is played: say so */
void net_leave(void);
void net_close(void);

/* cat.c: the CATALOG */
extern uint8_t cat_ok;
uint8_t cat_check(void);            /* parse it once whole; 1 when usable */
uint8_t cat_clubs(void);
uint16_t cat_carry(uint8_t club);
void cat_club(uint8_t club, char *out);
void cat_lie(uint8_t lie, char *out);
void cat_tier(uint8_t t, char *out);
void cat_label(uint8_t setting, char *out);
uint8_t cat_count(uint8_t setting);
void cat_value(uint8_t setting, uint8_t v, char *out);

/* play.c: the hole */
void play_enter(void);
void play_state(void);              /* a new STATE came */
void play_frame(void);
void play_script(void);             /* a segment is ready */
void play_text(void);               /* new words came */
uint8_t play_esc(void);             /* ESC: 1 if it closed something */

/* menus.c */
void title(void);
void name_entry(void);
uint8_t room_list(void);            /* 1: srv_table picked */
uint8_t ask_play(void);             /* play or watch? (watching); 0: neither, ESC */

/* room.c: the waiting room, the scorecard */
void wait_enter(void);
void wait_state(void);
void wait_frame(void);
void card_enter(void);
void card_state(void);
void card_frame(void);
void card_draw(void);
void wait_text(void);               /* new words came */
void card_text(void);

/* screens */
void tick(void);                    /* a frame: wait, input */
#if defined(__ATARI__) || defined(__ATARI5200__) || defined(PLAT_IS_ADAM) || defined(__NES__) || defined(__SMS__) \
    || (defined(_COCO_BASIC_) && !defined(COCO3))
#define TAPS                        /* (a picture's frames can hold a pass up for 14) */
void tap(void);
#else
#define tap()
#endif
uint8_t pressed(uint8_t bit);       /* the stick pushed this frame */
void tick_dir(void);
void centre(uint8_t row, const char *s);
void message(const char *a, const char *b, uint8_t frames);
char *numstr(char *out, uint16_t v);    /* returns the end */
char *add(char *p, const char *s);
char *addnum(char *p, const char *s, uint16_t v);   /* s, then v */
char *pad(char *p, char *end);          /* spaces up to end */

/* appkey.c */
void appkey_load(void);
void appkey_save_name(void);
void appkey_save_room(void);
void appkey_clear_room(void);

#endif
