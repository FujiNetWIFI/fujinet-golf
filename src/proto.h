/* FujiNet Golf wire constants. Made by `make proto` from
   server/internal/proto: do not edit. See docs/PROTOCOL.md. */
#ifndef PROTO_H
#define PROTO_H

/* sizes */
#define PROTO_VERSION      1
#define MAX_FRAME          128
#define MAX_PAYLOAD        125
#define WINDOW             192
#define GOLF_PORT          9914
#define GOLF_APPKEY        20
#define NAME_LEN           8
#define ROOM_LEN           8
#define SEATS              8
#define NO_SEAT            255
#define MAX_HOLES          18
#define ROOM_REC           24
#define HELLO_LEN          33
#define HELLO_LEN_PAL      35
#define HELLO_LEN_TXT      36
#define TEXT_MIN           16
#define TEXT_MAX           48
#define COURSE_NAME        16
#define AUTHOR_LEN         8
#define COURSE_REC         28

/* HELLO */
#define H_FLAGS            1
#define H_ROOM             2
#define H_NAME             10
#define H_W                18
#define H_H                20
#define H_PAR              21
#define H_HZ               22
#define H_FAMILY           23
#define H_P1               24
#define H_P2               25
#define H_P3               26
#define H_FG               27
#define H_BUF              29
#define H_CAPS             31
#define H_PLAT             32
#define H_FG2              33
#define H_TEXT             35
#define HELLO_WATCH        1

/* display families */
#define FAM_FREE           0
#define FAM_LINE           1
#define FAM_CELL           2
#define FAM_CARD           3
#define FAM_PAL            4
#define FAM_SPLIT          5
#define FAM_VDC            6
#define FAM_TILE           7

/* a split family's inks */
#define SPLIT_WHITE        10
#define SPLIT_FLAG         11
#define SPLIT_GOLFER       12
#define SPLIT_NONE         13
#define SPLIT_INKS         14
#define SPLIT_MASK         15
#define SPLIT_TARGET       8
#define SPLIT_MARGIN       6
#define SPLIT_GRID         4

/* an 8244 scene's bands */
#define VDC_LOAD           1

/* capabilities */
#define CAP_EXACT          1
#define CAP_PLAIN          2
#define CAP_EDGE           4

/* platforms */
#define PLAT_TEST          0
#define PLAT_ATARI         1
#define PLAT_ATARI5200     2
#define PLAT_ADAM          3
#define PLAT_COLECO        4
#define PLAT_APPLE2        5
#define PLAT_COCO          6
#define PLAT_COCO3         7
#define PLAT_MSDOS         8
#define PLAT_MSDOS_JR      9
#define PLAT_MSDOS_VGA     10
#define PLAT_INTV          11
#define PLAT_H89           12
#define PLAT_ATARI2600     13
#define PLAT_ASTROCADE     14
#define PLAT_CHANNELF      15
#define PLAT_STUDIO2       16
#define PLAT_OSIC1P        17
#define PLAT_ZXSPECTRUM    18
#define PLAT_ODYSSEY2      19
#define PLAT_ARCADIA       20
#define PLAT_NES           21
#define PLAT_SMS           22
#define PLAT_ATARI7800     23
#define PLAT_APPLE2GS      24
#define PLAT_PMD85         25

/* classes */
#define C_SKY              0
#define C_ROUGH            1
#define C_FAIRWAY          2
#define C_GREEN            3
#define C_SAND             4
#define C_WATER            5
#define C_LEAF             6
#define C_DARK             7
#define C_TRUNK            8
#define C_CUP              9
#define N_CLASSES          10

/* scene kinds */
#define SK_VIEW            0
#define SK_PUTT            1
#define SK_MAP             2

/* SCENE header */
#define SN_SV              0
#define SN_KIND            1
#define SN_HORIZON         2
#define SN_BALLX           3
#define SN_BALLY           5
#define SN_PINX            6
#define SN_PINY            8
#define SN_PINH            9
#define SN_AIMROW          10
#define SN_AIMX            11
#define SN_AIMLO           13
#define SN_AIMHI           15
#define SCENE_HDR          17
#define ROW_REPEAT         240
#define NO_HORIZON         255
#define NO_BALL            65535
#define AIM_QUARTER        4
#define V_LAST             1

/* SCRIPT ops */
#define OP_END             0
#define OP_SET             1
#define OP_FLY             2
#define OP_SIZE            3
#define OP_SOUND           4
#define OP_WAIT            5
#define OP_SWING           6
#define SIZE_NO_SHADOW     128
#define S_LAST_FRAME       1
#define S_LAST_SEG         2

/* sounds */
#define SND_HIT            1
#define SND_PUTT           2
#define SND_BOUNCE         3
#define SND_SAND           4
#define SND_SPLASH         5
#define SND_TREE           6
#define SND_CUP            7
#define SND_ROLL           8

/* client -> server */
#define SC_HELLO           72
#define SC_ROOMS           84
#define SC_ACT             65
#define SC_DONE            68
#define SC_RESYNC          82
#define SC_CREDIT          67
#define SC_PING            80
#define SC_BYE             66
#define SC_COURSES         76
#define CREDIT_QUIET       1
#define RESYNC_STATE       1

/* server -> client */
#define CS_PATCH           81
#define CS_COMMIT          67
#define CS_ROOM            84
#define CS_ERROR           69
#define CS_CATALOG         75
#define CS_SCENE           86
#define CS_SCRIPT          83
#define CS_COURSE          76
#define CS_TEXT            87

/* rows of words */
#define TEXT_TALK          0
#define TEXT_WATCH         1
#define N_TEXTS            2

/* errors */
#define ERR_NO_ROOM        1
#define ERR_VERSION        2
#define ERR_FULL           3
#define ERR_CAPS           4

/* actions */
#define ACT_AIM            1
#define ACT_CLUB           2
#define ACT_TURN           3
#define ACT_SWING          4
#define ACT_VIEW           5
#define ACT_SET            6
#define ACT_COURSE         7
#define ACT_START          8
#define ACT_DONE           9
#define ACT_LEAVE          10
#define ACT_SIT            11

/* phases */
#define PH_WAIT            0
#define PH_PLAY            1
#define PH_CARD            2
#define PH_OVER            3

/* what a seat is doing */
#define SS_WAIT            0
#define SS_AIM             1
#define SS_FLY             2
#define SS_IN              3

/* seat flags */
#define SF_USED            1
#define SF_HUMAN           2
#define SF_CONN            4
#define SF_AWAY            8
#define SF_IN              16

/* lies */
#define LIE_TEE            0
#define LIE_FAIRWAY        1
#define LIE_ROUGH          2
#define LIE_SAND           3
#define LIE_GREEN          4
#define N_LIES             5

/* settings */
#define SET_HOLES          0
#define SET_PLAY           1
#define SET_BOTS           2
#define SET_SKILL          3
#define SET_WIND           4
#define SET_CLOCK          5
#define SET_GIMME          6
#define SET_GREENS         7
#define N_SETTINGS         8
#define PLAY_TURNS         0
#define PLAY_TOGETHER      1

/* messages */
#define MSG_NONE           0
#define MSG_FAIRWAY        1
#define MSG_ROUGH          2
#define MSG_SAND           3
#define MSG_GREEN          4
#define MSG_WATER          5
#define MSG_OUT            6
#define MSG_TREE           7
#define MSG_GIMME          8
#define MSG_PICKUP         9
#define MSG_ACE            10
#define MSG_ALBATROSS      11
#define MSG_EAGLE          12
#define MSG_BIRDIE         13
#define MSG_PAR            14
#define MSG_BOGEY          15
#define MSG_DOUBLE         16
#define MSG_HOLED          17
#define MSG_CLOCK          18
#define N_MESSAGES         19

/* STATE */
#define O_PHASE            0
#define O_SEAT             1
#define O_HOST             2
#define O_HOLE             3
#define O_ROUND_AT         4
#define O_ROUND_OF         5
#define O_PAR              6
#define O_YARDS            7
#define O_SUBJECT          9
#define O_SUB              10
#define O_TURN             11
#define O_SV               12
#define O_SID              13
#define O_LIE              14
#define O_DIST             15
#define O_UNIT             17
#define O_CLUB             18
#define O_STROKE           19
#define O_WIND_DIR         20
#define O_WIND_MPH         21
#define O_AIMX             22
#define O_PUTT_FT          24
#define O_FALL_DIR         25
#define O_FALL_PCT         26
#define O_CLOCK            27
#define O_MSG              28
#define O_MSG_SEAT         29
#define O_MSG_VAL          30
#define O_MSG_N            32
#define O_SET              33
#define O_COURSE           41
#define O_CNAME            43
#define O_CAUTHOR          59
#define O_CPAR             67
#define O_CHOLES           68
#define O_CAT_LEN          69
#define O_CAT_SUM          71
#define O_SEATS            73
#define SEAT_REC           16
#define S_NAME             0
#define S_FLAGS            8
#define S_STROKES          9
#define S_TO_PAR           10
#define S_THRU             11
#define S_SUB              12
#define S_MAPX             13
#define S_MAPY             15
#define O_CARD_PAR         201
#define O_CARD             219
#define STATE_LEN          363

#endif
