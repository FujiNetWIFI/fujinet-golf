; equ.inc -- the screens' layout, the pages' entries, the client's own
; numbers. The hardware's are in hvglib.inc and fujilib.inc, the protocol's
; in proto.inc (tools/astro/mkproto.py from src/proto.h), the play
; screen's lines and its interrupts' scanlines in layout.inc (astrogen
; -client, from the server's own model of this screen).

; ---- the screens ------------------------------------------------------------------
; The play screen is PLINES lines: a header of words, the picture, a row
; of words (layout.inc). The screens of words show TLINES lines over the
; same RAM and what follows it, the hole's own tables (ram.inc): a picture
; is sent again after one.
SCR     EQU     NORMEM          ; 4000H
MAGOFF  EQU     4000H           ; a magic write's address = screen address - 4000H
TXH     EQU     6               ; a row of words on a screen of them: the 4x6 glyph
TLINES  EQU     78              ; ...and its lines: 13 rows
TROWS   EQU     TLINES/TXH
PAR     EQU     54              ; a pixel's width/height in 64ths
SCRIPT_BUF EQU  128             ; a script segment (HELLO says so)

; ---- the raster --------------------------------------------------------------------
; The play screen's interrupts are core.inc's, by layout.inc's scanlines.
; A screen of words has a band a row or a run of rows (bands.inc), each
; asked for a scanline early.
TVERBL  EQU     TLINES*2        ; a screen of words' end (VERBL, in scanlines)
PVERBL  EQU     PLINES*2        ; the play screen's
TFRSCAN EQU     204             ; a screen of words' frame interrupt
TBPAD   EQU     5               ; a words band's NOPs (FujiBlast's measure)
TPAD    EQU     13              ; the words' NOPs under the picture: the first
                                ;  write a scanline and a bit after the interrupt
TPAD2   EQU     5               ; the top's (it looks at FL_SHOW first)
TBLINE  MACRO   ln              ; a words band's INLIN: one starting at line ln
        DB      2*(ln)-1
        ENDM

; ---- the pages -------------------------------------------------------------------
; Every page opens with the 55H header (the BIOS's menu link, the name,
; RSTENT), then its entries, a JP each.
PGENT   EQU     2007H
E_ENTER EQU     PGENT           ; the screens' pages: drawn afresh
E_STATE EQU     PGENT+3         ;   a new state
E_TICK  EQU     PGENT+6         ;   a frame
E_EXTRA EQU     PGENT+9
E_TEXT  EQU     PGENT+12        ;   a row of the server's words came

; ---- input -------------------------------------------------------------------------
D_UP    EQU     01H             ; INDIR bits: the handle's own (port 10H b0-3)
D_DOWN  EQU     02H
D_LEFT  EQU     04H
D_RIGHT EQU     08H
K_NONE  EQU     0FFH            ; EVKEY: a key that went down this frame
K_ENT   EQU     0AH             ; '=' (0-9: the digits)
K_CLR   EQU     0BH             ; 'C'
K_MUTE  EQU     0CH             ; 'MR' (FRAME takes it: never seen by the game)
K_BACK  EQU     0DH             ; 'CE'
K_PLUS  EQU     0EH             ; '+'
K_MINUS EQU     0FH             ; '-'
K_MUL   EQU     10H             ; 'x'
K_DIV   EQU     11H             ; the divide key
K_PCT   EQU     12H             ; '%'
K_UP    EQU     13H             ; the up arrow
K_DN    EQU     14H             ; the down arrow
K_DOT   EQU     15H             ; '.'
K_MS    EQU     16H             ; 'MS'
K_CH    EQU     17H             ; 'CH'

; ---- the sounds the client makes of its own (after the server's SND_*) ----------------
UI_TICK   EQU   9               ; a choice moves
UI_SELECT EQU   10              ; a choice is made
UI_GO     EQU   11              ; the ball is struck on the line
UI_TURN   EQU   12              ; it is our shot
MUS_TITLE EQU   13              ; the title's tune
TCOLS   EQU     40              ; a row of words: its columns

; ---- flags (FLAGS) ------------------------------------------------------------------
FL_ROOM  EQU    01H             ; the lobby's key holds our server and room
FL_TEST  EQU    02H             ;   an offline test scene: the link is quiet
FL_MUTE  EQU    04H             ;   all sound off
FL_SNDON EQU    10H             ;   the cart is ours: the frame interrupt plays the sound
FL_SHOW  EQU    08H             ;   the picture's bands are whole: it shows (bit 3)
FL_PLAY  EQU    20H             ;   the play screen's raster (else a screen of words')
FL_GAUGE EQU    40H             ;   the gauge is up: the left's registers are its own
FL_LIST  EQU    80H             ;   the waiting room is up: the course list's page is ours

; ---- the screens of a room (SHOWN) ----------------------------------------------------
S_NONE  EQU     0
S_WAIT  EQU     1               ; the waiting room
S_PLAY  EQU     2               ; a hole
S_CARD  EQU     3               ; the scorecard
JOIN_WAIT EQU   900             ; frames for the first STATE before giving up

NONE    EQU     0FFH

; ---- watching, and the server's words ------------------------------------------------
TEXT_W  EQU     40              ; letters in a row of them (HELLO says so)
WF_WATCH EQU    01H             ; WFLG: we go in to watch (HELLO's flag),
WF_ASKED EQU    02H             ;   PLAY or WATCH has been asked for this room,
WF_TALK EQU     04H             ;   GBSAVE holds the commentary (the play screen's)

; ---- the link (p_net.inc) ------------------------------------------------------------
NK_READ   EQU   1               ; NKIND: the transaction out
NK_STATUS EQU   2
NK_WRITE  EQU   3
NL_LINK   EQU   1               ; NLINK: the socket is open
NL_JOINED EQU   2               ;   HELLO sent: in a room
NL_HEARD  EQU   4               ;   a commit came since
EV_STATE  EQU   01H             ; NEVT: what this frame's step brought
EV_ERROR  EQU   02H
EV_LOST   EQU   04H
EV_SCRIPT EQU   10H
EV_TEXT EQU     08H             ;   a row of the server's words
TX_HELLO  EQU   01H             ; TXF: frames of ours that are due, the first first
TX_RESYNC EQU   02H
TX_DONE   EQU   04H
TX_ACT    EQU   08H
TX_CREDIT EQU   10H
TX_QUIET  EQU   20H
TX_PING   EQU   40H
TX_ROOMS  EQU   80H
TX2_COURSES EQU 01H             ; TXF2
TX2_BYE   EQU   02H
ACT_MAX   EQU   9               ; an action in the queue: its length, seq, act, 6 args
ACT_Q     EQU   2               ;  and how many wait at the most
MAX_ROOMS EQU   8               ; the rooms' list
CRS_PAGE  EQU   8               ; the courses' list: a page of it
NETDEV  EQU     71H             ; N1:
NCOPEN  EQU     4FH             ; 'O'
NCCLOSE EQU     43H             ; 'C'
NCREAD  EQU     52H             ; 'R'
NCWRITE EQU     57H             ; 'W'
NCSTAT  EQU     53H             ; 'S'
NMRDWR  EQU     0CH             ; OPEN: read and write
FCCKEY  EQU     0DBH            ; CLOSE_APPKEY
FCOKEY  EQU     0DCH            ; OPEN_APPKEY
FCRKEY  EQU     0DDH            ; READ_APPKEY
FCWKEY  EQU     0DEH            ; WRITE_APPKEY
