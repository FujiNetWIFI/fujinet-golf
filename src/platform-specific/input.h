/* input.h -- the joystick and keyboard. input_poll() runs once a frame. */
#ifndef INPUT_H
#define INPUT_H

#include <stdint.h>

/* inp_dir bits */
#define IN_UP    1
#define IN_DOWN  2
#define IN_LEFT  4
#define IN_RIGHT 8

#define KEY_NONE   0
#define KEY_RETURN 13
#define KEY_ESC    27
#define KEY_BACK   8

/* What this machine's screens call them, and the hole's help line (a
   machine with no keyboard has stand-ins: its input.c says which). */
#if defined(TMS9918)            /* 32 columns; the Adam has a keyboard */
#define TXT_ESC    "ESC"
#define TXT_CARD   "S"
#define TXT_RETURN "RETURN"
#define TXT_AIM    " STICK:AIM/CLUB FIRE:SWING M:MAP"
#elif defined(__ATARI5200__)
#define TXT_ESC    "*"
#define TXT_CARD   "#"
#define TXT_RETURN "START"
#define TXT_AIM    " STICK: AIM/CLUB  FIRE: SWING LOWER: MAP"
#elif defined(APPLE2GS)         /* (its keyboard has all four arrows; or the joystick) */
#define TXT_ESC    "ESC"
#define TXT_CARD   "S"
#define TXT_RETURN "RETURN"
#define TXT_AIM    " ARROWS: AIM, CLUB  SPACE: SWING  M: MAP"
#define TXT_FIRE   "SPACE"
#define TXT_STICK  "ARROWS"
#define TXT_GAP    " "
#elif defined(__APPLE2__)       /* (a II+ has no up and down arrows: A and Z) */
#define TXT_ESC    "ESC"
#define TXT_CARD   "S"
#define TXT_RETURN "RETURN"
#define TXT_AIM    " ARROWS:AIM  A,Z:CLUB  SPACE:SWING M:MAP"
#elif defined(_COCO_BASIC_)     /* (its keys are BREAK and ENTER) */
#define TXT_ESC    "BREAK"
#define TXT_CARD   "S"
#define TXT_RETURN "ENTER"
#ifdef COCO3
#define TXT_AIM    " ARROWS: AIM, CLUB  SPACE: SWING  M: MAP"
#else                           /* (32 columns) */
#define TXT_AIM    " ARROWS:AIM/CLUB SPACE:HIT M:MAP"
#define TXT_WAIT_HOST " WAIT FOR THE HOST. BREAK: LEAVE"    /* (BREAK is two letters more than ESC) */
#endif
#elif defined(__MSDOS__)        /* (arrows or A and Z; a joystick's buttons: swing, map) */
#define TXT_ESC    "ESC"
#define TXT_CARD   "S"
#define TXT_RETURN "ENTER"
#define TXT_AIM    " ARROWS: AIM, CLUB  SPACE: SWING  M: MAP"
#define TXT_FIRE   "SPACE"
#define TXT_STICK  "ARROWS"
#define TXT_GAP    " "
#elif defined(__SPECTRUM__)     /* (32 columns; the keys, or a Kempston joystick) */
#define TXT_ESC    "BREAK"
#define TXT_CARD   "S"
#define TXT_RETURN "ENTER"
#define TXT_AIM    " QAOP:AIM/CLUB SPACE:HIT M:MAP"
#define TXT_WAIT_HOST " WAIT FOR THE HOST. BREAK: LEAVE"
#define TXT_FIRE   "SPACE"
#define TXT_STICK  "QAOP"
#define TXT_GAP    " "
#elif defined(__H89__)          /* (the keypad's arrows; the terminal has no keys held) */
#define TXT_ESC    "ESC"
#define TXT_CARD   "S"
#define TXT_RETURN "RETURN"
#define TXT_AIM    " ARROWS: AIM, CLUB  SPACE: SWING  M: MAP"
#define TXT_FIRE   "SPACE"
#define TXT_STICK  "ARROWS"
#define TXT_GAP    " "
#elif defined(__NES__)          /* (the pad: src/nes/input.c; 32 columns) */
#define TXT_ESC    "START"
#define TXT_CARD   "SELECT"
#define TXT_RETURN "A"
#define TXT_AIM    " \x1E\x1F AIM  \x1C\x1D CLUB  A:HIT  B:MAP"
#define TXT_WAIT_HOST " WAIT FOR THE HOST. START: LEAVE"
#define TXT_FIRE   "A"
#define TXT_STICK  "PAD"
#define TXT_GAP    " "
#elif defined(__SMS__)          /* (the pad: src/sms/input.c; 32 columns) */
#define TXT_ESC    "2 AND PAUSE"
#define TXT_CARD   "PAUSE"
#define TXT_RETURN "1"
#define TXT_AIM    " \x1E\x1F AIM  \x1C\x1D CLUB  1:HIT  2:MAP"
#define TXT_WAIT_HOST " WAIT FOR HOST. 2+PAUSE: LEAVE"
#define TXT_FIRE   "1"
#define TXT_STICK  "PAD"
#define TXT_GAP    " "
#elif defined(__ATARI7800__)    /* (the joystick and the console's switches: src/atari7800/input.c) */
#define TXT_ESC    "RESET"
#define TXT_CARD   "PAUSE"
#define TXT_RETURN "1"
#define TXT_AIM    " \x1E\x1F AIM  \x1C\x1D CLUB   1: SWING   2: MAP"
#define TXT_FIRE   "1"
#define TXT_STICK  "STICK"
#define TXT_GAP    "  "
#elif defined(__OSIC1P__)       /* (O and P, Q and A; or joystick 1. 24 or 48 columns) */
#define TXT_ESC    "ESC"
#define TXT_CARD   "S"
#define TXT_RETURN "RETURN"
#if OSI_LAYOUT == 48
#define TXT_AIM    " O P: AIM  Q A: CLUB  SPACE: SWING  M: MAP"
#else
#define TXT_AIM    "O P:AIM Q A:CLUB SPC:HIT"
#endif
#define TXT_FIRE   "SPACE"
#define TXT_STICK  "O P"
#define TXT_GAP    " "
/* Joystick 1 is wired across the keys 4 to 7: they are digits only while
 * this is 1 (a course's number, a name). */
extern uint8_t input_digits;
#else
#define TXT_ESC    "ESC"
#define TXT_CARD   "S"
#define TXT_RETURN "RETURN"
#define TXT_AIM    " STICK: AIM, CLUB   FIRE: SWING   M: MAP"
#endif
/* the button and the stick in the other screens' help lines, and the space
   between a line's parts (a machine whose names are longer has one less) */
#ifndef TXT_FIRE
#define TXT_FIRE   "FIRE"
#define TXT_STICK  "STICK"
#define TXT_GAP    "  "
#endif

/* after " YOU: PLAYING": how to change it (then PLAY or WATCH) */
#if defined(__NES__) || defined(__SMS__) || defined(__ATARI7800__)      /* (the font's arrows) */
#define TXT_YOU      "   \x1E\x1F: "
#define TXT_YOU_CARD "   \x1C\x1D: "
#elif defined(TMS9918) || defined(__SPECTRUM__) || (defined(_COCO_BASIC_) && !defined(COCO3))
#define TXT_YOU      "   W: "        /* (32 columns) */
#define TXT_YOU_CARD TXT_YOU
#elif defined(__OSIC1P__)
#define TXT_YOU      " W: "          /* (24) */
#define TXT_YOU_CARD TXT_YOU
#else
#define TXT_YOU      "    LEFT, RIGHT: "
#if defined(__APPLE2__) || defined(__MSDOS__) || defined(__H89__) || defined(COCO3)
#define TXT_YOU_CARD "    W: "
#else
#define TXT_YOU_CARD "    UP, DOWN: "
#endif
#endif

#ifndef TXT_WAIT_HOST           /* a guest's waiting room, in 32 columns */
#define TXT_WAIT_HOST " WAIT FOR THE HOST.  " TXT_ESC ": LEAVE"
#endif

extern uint8_t inp_dir;     /* held */
extern uint8_t inp_btn;     /* held */
extern uint8_t ev_btn;      /* pressed since the last input_take */
extern uint8_t ev_key;      /* a key (ASCII, upper case), KEY_NONE if none */

void input_init(void);
void input_poll(void);
void input_take(void);      /* the latches into ev_btn / ev_key */

/* Test hook: while inp_hook is set, inp_hook_dir/btn/key replace the hardware. */
extern uint8_t inp_hook, inp_hook_dir, inp_hook_btn, inp_hook_key;

#endif
