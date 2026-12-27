; ram.inc -- every byte of RAM the game keeps, and where.
;
; CONSOLE RAM (the 2637's): fast, read and written by page-0 code (fixed A
;   and every page) directly, by fixed B through pointer words.
;   26-row mode (the hole) shows $1800-$18CF and $1A00-$1ACF, which leaves:
;     zone A   $18D0-$18EF   32   time, input, display pointers, scratch, link
;     island   $18F8-$18FB    4   sound      ($18F0-$18F7: the sprites)
;     zone C   $1AD0-$1AFF   48   the link's decoder, the picture's, clocks
;   13-row mode (every text screen) doesn't show $1A00-$1ACF:
;     TZ       $1A00-$1ACF  208   a text screen's own. DEAD ON THE HOLE: the
;                                 picture's lower half is there, so TZ is
;                                 written only while a text screen shows
;                                 (TEXTSCR first) and holds nothing across it.
;   Nothing that lasts may lie in $1800-$18CF or $1A00-$1ACF: a screen
;   clears them.
;
; CART RAM (the FujiNet cart's, 1K, protocol 2): read like ROM, by any code
;   (RAM-L directly from page 0; RAM-H through pointer words), written ONLY
;   through the mailbox: RAMPUT (CPUT/CPUTR, ~100 clocks, closes a stream)
;   or a stream (CPTR then RAMPUT1, ~39 clocks a byte).
;     RAM-L    $0600-$07FF  512   ST (the STATE, 363), then the variables
;     RAM-H    $2900-$2AFF  512   SCRIPT (128), the scene's header and the row
;                                 being drawn, the flight, the cells that lie
;                                 under what stands on the picture
;   A RESET restarts the 2650 but not the cart: START zeroes all 1K.
;
; tools/arc/checkram.py prints the ledger from the listing at every build
; and fails on an overflow; VAR fails the assembly.
;
; OVERLAYS (tools/arc/checkram.py proves them): two names on the same bytes
; must never be live in the same phase: each is declared with its phases.

VAR     MACRO   name,n
name    EQU     RAMNEXT
RAMNEXT SET     RAMNEXT+(n)
        IF      RAMNEXT > RAMEND
        ERROR   "RAM zone full"
        ENDIF
        ENDM

ZONE    MACRO   lo,hi
RAMNEXT SET     lo
RAMEND  SET     hi
        ENDM

; OVERLAY base,n,phases: bytes base..base+n-1 are live in these phases
; (PB_*): tools/arc/checkram.py reads OVLk_LO/_N/_PH from the listing and
; fails if two declared ranges share a byte and a phase.
PB_MENU EQU     $01             ; the boot, the menus, joining, leaving
PB_ROOM EQU     $02             ; the waiting room
PB_CARD EQU     $04             ; the scorecard
PB_TEST EQU     $08             ; the rigs' test images
OVN     SET     0
OVERLAY MACRO   base,n,ph
OVL{"\{OVN}"}_LO EQU base
OVL{"\{OVN}"}_N EQU n
OVL{"\{OVN}"}_PH EQU ph
OVN     SET     OVN+1
        ENDM

; ---- zone A: time, input, the display's pointers, scratch, the link's hottest --
ZA_LO   EQU     $18D0
ZA_HI   EQU     $18F0
        ZONE    ZA_LO,ZA_HI
        VAR     TICKH,1         ; the cart's tick at the last frame
        VAR     TICKL,1
        VAR     FRMH,1          ; our frame clock (jiffies), big-endian
        VAR     FRML,1
        VAR     DT,1            ; jiffies since the loop last came round (1-8)
        VAR     CURPG,1         ; the page in the window
        VAR     PGSAVE,1        ; PGFAR: the page to give back
        VAR     AXSEL,1         ; the axis the pot reads next vblank (0 vertical)
        VAR     AXV,1           ; the disc, both axes as last read
        VAR     AXH,1
        VAR     INDIR,1         ; directions held (D_*)
        VAR     PRVDIR,1        ; last frame's (a push is an edge)
        VAR     INBTN,1         ; FIRE held
        VAR     EVBTN,1         ; FIRE went down this frame
        VAR     EVKEY,1         ; a key went down this frame (K_*, digits)
        VAR     KRAW,1          ; last frame's key (edges)
        VAR     DROWH,1         ; the display row's base (DAT, DPOS)
        VAR     DROWL,1
        VAR     DCOLOR,1        ; ink bits for DPUTC
        VAR     DSTRH,1         ; the string DTXT reads
        VAR     DSTRL,1
        VAR     T0,1            ; scratch: never across a call that says so
        VAR     T1,1
        VAR     T2,1            ; (T2, T3: MGO's frame counts too)
        VAR     T3,1
        VAR     NSEQ,1          ; the SEQ ACKSEQ echoes when it is done
        VAR     NKIND,1         ; NK_*: the link's transaction out (0 none)
        VAR     NWAIT,1         ; frames it has been out
        VAR     NLINK,1         ; NL_*
        VAR     NEVT,1          ; EV_*: what this frame's step brought
        VAR     TXF,1           ; TX_*: frames waiting to be sent
        VAR     TAKEN,1         ; bytes taken from the link (mod 256)
ZA_END  EQU     RAMNEXT

; ---- the island ($18F0-$18F7 are the sprite registers) -------------------------
ZI_LO   EQU     $18F8
ZI_HI   EQU     $18FC
        ZONE    ZI_LO,ZI_HI
        VAR     SNDPH,1         ; the sound's next note (big-endian, in its page:
        VAR     SNDPL,1         ;  b7 the title's; 0 none plays)
        VAR     SNDCNT,1        ; the note's jiffies left (signed: owed past 0)
        VAR     SNDPRI,1        ; the sound's priority (SNDQUE)
ZI_END  EQU     RAMNEXT

; ---- zone C: the link's decoder and clocks (p_net.inc), the picture's ------------
ZC_LO   EQU     $1AD0
ZC_HI   EQU     $1B00
        ZONE    ZC_LO,ZC_HI
        VAR     CREDITED,1      ; TAKEN when the server was last told
        VAR     DLEFT,1         ; the READ's bytes not yet decoded
        VAR     DRPOS,1         ; the reply's offset of the last one decoded
        VAR     DCNT,1          ; this chunk's bytes left
        VAR     DCODE,1         ; the COBS block's data bytes left
        VAR     DFLAG,1         ; DF_*
        VAR     D1,1            ; the two decoded bytes held back (the sums at
        VAR     D2,1            ;  a frame's end)
        VAR     DN,1            ; how many are held (0-2)
        VAR     FIDX,1          ; the frame's byte: 0 its type, then payload + 2
        VAR     FTYPE,1
        VAR     S1,1            ; the running Fletcher sums
        VAR     S2,1
        VAR     DOUT,1          ; the frame's byte being taken
        VAR     FR,7            ; a frame's own (one frame at a time: below)
        VAR     VOFFL,1         ; the scene's bytes so far
        VAR     VOFFH,1
        VAR     VROW,1          ;  the row of blocks they are at,
        VAR     VCOL,1          ;  its blocks so far,
        VAR     VRN,1           ;  its runs so far (in ROWRUN),
        VAR     VINK,1          ;  b7 | the class of a run whose length comes next
        VAR     SEGLEN,1        ; the segment so far (bytes in SCRIPT)
        VAR     SEGRDY,1        ;  whole, to be played
        VAR     QUIETH,1        ; frames since a good frame
        VAR     QUIETL,1
        VAR     QASK,1          ; the same, mod ASK_AGAIN (HELLO again, D again)
        VAR     RHOLD,1         ; b0-6 frames to the next RESYNC, b7 one owed
        VAR     NBWL,1          ; bytes a STATUS said are waiting, not yet read
        VAR     NBWH,1
        VAR     NUMV,1          ; DNUM's value
        VAR     NUMD,1          ;  and a place's digit
        VAR     VSEEN,1         ; the display seen since the last vblank's work
        VAR     PX,10           ; a page's scratch, within one call of it
ZC_END  EQU     RAMNEXT
; a frame's own bytes, by type (one frame decodes at a time)
QST     EQU     FR              ; Q: a run: 0-1 its offset, 2 its length, 3 its bytes,
QOFFL   EQU     FR+1            ;  4 a bad run; the offset (16), the bytes left
QOFFH   EQU     FR+2
QLEN    EQU     FR+3
SSEG    EQU     FR+1            ; S: the segment, its offset (a buffer < 256)
SOFF    EQU     FR+2            ;  V: its offset's low byte
GNEW    EQU     FR+4            ; S: the shot; V: the scene
GFLG    EQU     FR+5            ; S, V: the flags
GSKIP   EQU     FR+6            ; S, V: 1 not ours (asked again at its end), 2
                                ;  dropped (V: no picture shows)
; E: its code in QOFFL; T: the index in QLEN ($FF out of range), the count in
; QOFFL; L: the place in the page in QLEN ($FF not on it), QOFFL, QOFFH the
; number, SOFF+1 = QLEN
; the picture's (p_pic.inc): one call of it
PROWS   EQU     PX              ; the rows to draw
PFILH   EQU     PX+1            ; a row's fills (FILV or FILP, by its phase)
PFILL   EQU     PX+2
PCEL    EQU     PX+3            ; the cell
PRN     EQU     PX+4            ; the next run
PINK    EQU     PX+5            ; this one's class x 2, its blocks left
PLEFT   EQU     PX+6
PPH     EQU     PX+7            ; the cell's blocks done (0-2), as they are so far
PACC    EQU     PX+8
PODD    EQU     PX+9            ; the row's: 1 the lower of its cells
; (the flight's, p_scr.inc)
BCOL    EQU     PX+6            ; E_BALL's: where it lies
BROW    EQU     PX+7
LTOP    EQU     T0              ; the last cell made of each parity: its halves,
LBOT    EQU     T2              ;  its code (two bytes each)
LCODE   EQU     NUMV
PH0     EQU     DSTRH           ; a run's halves: an even cell's, an odd one's
PH1     EQU     DSTRL
PCNT    EQU     DCOLOR          ; its whole cells
        IF      (T1 <> T0+1) || (T3 <> T2+1) || (NUMD <> NUMV+1) || (DSTRL <> DSTRH+1)
        ERROR   "PAINT: its pairs must be pairs"
        ENDIF

; ---- TZ: a text screen's own (dead on the hole) ----------------------------------
TZ_LO   EQU     $1A00
TZ_HI   EQU     $1AD0
        ZONE    TZ_LO,TZ_HI
        VAR     TESTHK,4        ; the rigs' test hook (the boot's 20 frames)
        VAR     RCOUNT,1        ; a count for a loop around calls
        VAR     JOINTH,1        ; frames waiting for the first state (the JOINING
        VAR     JOINTL,1        ;  message's; the room list's wait)
        VAR     REPN,1          ; frames the disc has been held (the repeat)
TZSCR   EQU     RAMNEXT         ; the screens' own, from here (one at a time)
MSGID   EQU     TZSCR           ; the boot page's message
FAILRM  EQU     TZSCR+1         ;  and E_FAIL's: the room forgotten too
ROOMN   EQU     TZSCR+2         ; T frames: the count ($FF: none yet)
ROOMHAVE EQU    TZSCR+3         ;  and the records in (a bit each)
SEL     EQU     TZSCR+4         ; a menu's choice
NSEL    EQU     TZSCR+5         ;  of how many
        OVERLAY TZSCR,6,PB_MENU
; the waiting room's (p_room.inc, p_sets.inc)
CUR     EQU     TZSCR           ; the cursor: 0 the course, then the settings
ASKED   EQU     TZSCR+1         ; the list of courses asked for
PEND    EQU     TZSCR+2         ; a page stepped onto: 1 its first, 2 its last
CRSN    EQU     TZSCR+3         ; the page's courses ($FF: not here yet)
CRSAT   EQU     TZSCR+4         ;  its place in the list (LE)
CRSTOT  EQU     TZSCR+6         ;  the list's length (LE)
WI      EQU     TZSCR+8         ; a row being drawn
WMV     EQU     TZSCR+9         ; this frame's disc
WOLD    EQU     TZSCR+10        ; the cursor before it
WVAL    EQU     TZSCR+11
CRSES   EQU     TZSCR+12        ;  the courses' numbers (LE)
        OVERLAY TZSCR,12+2*COURSE_PAGE,PB_ROOM
; the scorecard's (p_card.inc)
CPAGE   EQU     TZSCR           ; the page: 0 the scores, then six holes each
CSENT   EQU     TZSCR+1         ; DONE has gone
CBEST   EQU     TZSCR+2         ; the best score + 128, of those who have
CFULL   EQU     TZSCR+3         ;  played the most holes
CROW    EQU     TZSCR+4
CSEATX  EQU     TZSCR+5
CHOLX   EQU     TZSCR+6
CTMP    EQU     TZSCR+7
        OVERLAY TZSCR,8,PB_CARD
        IF      TEST
; the test image's (p_test.inc)
TSCN    EQU     TZSCR
        ENDIF
RAMNEXT SET     TZSCR+12+2*COURSE_PAGE
TZ_END  EQU     RAMNEXT

; ---- cart RAM-L: ST, the variables ---------------------------------------------
ST      EQU     $0600           ; the state (proto.h's layout): ST + O_*
ROOMS   EQU     ST              ; the room list lives in ST before the state does
CL_LO   EQU     ST+STATE_LEN
CL_HI   EQU     $0800
        ZONE    CL_LO,CL_HI
        VAR     MYNAME,NAME_LEN+1       ; ASCII, NUL-padded (key 0)
        VAR     SRVTBL,ROOM_LEN+1       ; the room's id, ASCII, NUL-padded (key 0x14)
        VAR     AARGS,6         ; ACTQ's args
        VAR     ASEQ,1          ; the last action's seq (never 0)
        VAR     NACKED,1        ;  the last one the server says it has
        VAR     AQHD,1          ; the actions waiting: the first (0-3), how many
        VAR     AQN,1
        VAR     CQUIET,1        ; the next credit is a quiet one
        VAR     NERR,1          ; an E frame's code
        VAR     NBAD,1          ; the rigs': bad frames
        VAR     SEGSID,1        ; the segment being received: its shot, its number,
        VAR     SEGNO,1         ;  its flags
        VAR     SEGFLG,1
        VAR     DSID,1          ; our D: what it said (again if unanswered)
        VAR     DSEG,1
        VAR     FLAGS,1         ; FL_*
        VAR     BGCB,1          ; BGCOL without the pot mux
        VAR     MYSEAT,1        ; NO_SEAT: watching (O_SEAT at each commit)
        VAR     SHOWN,1         ; S_*: the screen in the room
        VAR     SHPHASE,1       ;  the phase it was entered in
        VAR     CARDUP,1        ;  the scorecard is over the hole
; the scene (p_pic.inc, p_net.inc)
        VAR     VSV,1           ; the scene here, or arriving
        VAR     VWHOLE,1        ;  whole
        VAR     VDROP,1         ; none is here: passes until it is asked for (SCN_ASK)
; the hole (p_hole.inc): MODE to FALLT zeroed as it is entered
        VAR     MODE,1          ; P_*
        VAR     CLUB,1          ; our shot: the club, the power, the aim
        VAR     POWER,1         ;  (quarter blocks: the picture is 192 of them)
        VAR     AIM,1
        VAR     AIMSNT,1        ;  as the others last heard it
        VAR     AIMTJ,1         ;  jiffies since
        VAR     AIMKP,1         ;  it stays as the next view comes (the map's end)
        VAR     HELDJ,1         ; passes the disc has been held to the side
        VAR     EDGEJ,1         ;  and at the picture's edge
        VAR     WANTMP,1        ; the map asked for
        VAR     WAITSV,1        ; the scene there was when we asked for another
        VAR     PLACED,1        ; the scene the things stand on (0: none)
        VAR     RESTST,1        ; whose ball lies on it
        VAR     MSGJ,1          ; a message's jiffies left
        VAR     LEAVEJ,1        ; ...and of the word that a second Clear leaves
        VAR     WORDSW,1        ; W_*: what the second row says
        VAR     BARP,2          ; the gauge: its height, 8.8
        VAR     BARDIR,1        ;  rising; the mark falling: how late it is (signed)
        VAR     BARAT,1         ;  it has just come up
        VAR     FALLN,1         ;  the mark's fall in jiffies, those gone
        VAR     FALLT,1
HOLEVN  EQU     RAMNEXT-MODE
        VAR     SHOTKY,1        ; whose stroke our aim was for
        VAR     NEWKEY,1
        VAR     MSGSN,1         ; the last message seen
; what stands on the picture (p_thg.inc)
        VAR     POSED,1         ; the golfer's pose (NOBODY: he isn't there)
        VAR     GOLFRW,1        ;  his first row of cells, his first column
        VAR     GOLFCL,1        ;  (it may be over the edge: signed)
        VAR     GOLFOD,1        ;  32 on an odd row of blocks
        VAR     GAUGON,1        ; the gauge is up
        VAR     AIMON,1         ; the third sprite: MK_*
; the flight (p_scr.inc)
        VAR     PLAYNG,1        ; a segment plays
        VAR     FLYEND,1        ;  one has just ended
        VAR     PC0,1           ;  its next byte
        VAR     NFLY,1          ;  jiffies left of a leg, of a wait, of the swing
        VAR     NWAITJ,1
        VAR     SWINGT,1
        VAR     BSIZE,1
        VAR     NPLAYED,1       ; the rigs': segments played
; the server's words and who we are in the room (fixb.inc; kept: JOINAS)
        VAR     TALK,TEXT_W+1   ; the commentary (ASCII, NUL-ended)
        VAR     WATCHW,TEXT_W+1 ;  who is watching: TALK + 17
        VAR     SAID,1          ; b0, b1: a new row of them, not yet shown
        VAR     TNEW,TEXT_W     ; a W frame's letters, until its sums are seen
        VAR     TROW,1          ;  and its row
        VAR     JOINAS,1        ; 0 not asked, 1 to play, 2 to watch
        VAR     ASKING,1        ; the question is up (the rigs')
        VAR     ROTPH,1         ; the waiting room's last row: help, watchers
CLVARS  EQU     RAMNEXT-CL_LO
CL_END  EQU     RAMNEXT

; ---- cart RAM-H --------------------------------------------------------------------
CH_LO   EQU     $2900
CH_HI   EQU     $2B00
        ZONE    CH_LO,CH_HI
        VAR     SCRIPT,SCRIPT_BUF       ; a segment (the stream's: cart offset $200)
        VAR     VHDR,SCENE_HDR          ; the scene's header
        VAR     ROWRUN,FIELD_W          ; a row's runs: class << 4 | blocks (1-15)
        VAR     TOPB,16                 ; the upper row's halves of its cells
        VAR     BXF,1                   ; the flight: x 16.8, y 8.8, shadow's y 8.8
        VAR     BXI,2
        VAR     BYF,2
        VAR     SYF,2
        VAR     VXF,2                   ;  and their speeds, 8.8
        VAR     VYF,2
        VAR     VSF,2
        VAR     GOLSV,32                ; the cells under the golfer
CH_ONE  EQU     RAMNEXT
RAMNEXT SET     $2A00
        VAR     GAUSV,2*22              ; the cells under the gauge
        VAR     AQB,4*9                 ; the actions waiting: length, seq, act, args
CH_END  EQU     RAMNEXT

; ---- the checks the code relies on ------------------------------------------------
        IF      ((MODE-$0600)&$FF)+HOLEVN > $100
        ERROR   "the hole's variables cross a 256"
        ENDIF
        IF      SCRIPT <> $2900
        ERROR   "SCRIPT must start RAM-H: the decoder aims at cart offset $200 + SEGLEN"
        ENDIF
        IF      CH_ONE > $2A00
        ERROR   "a table crosses a 256: CPUTR can't index it"
        ENDIF
        IF      ((MYNAME-$0600)&$FF)+NAME_LEN > $FF
        ERROR   "MYNAME crosses a 256: CPUTR can't index it"
        ENDIF
        IF      (WATCHW <> TALK+TEXT_W+1) || (SAID <> WATCHW+TEXT_W+1)
        ERROR   "TXTCLR: TALK, WATCHW, SAID must be one run"
        ENDIF
        IF      (((TALK-$0600)&$FF)+2*TEXT_W+2 > $FF) || (((TNEW-$0600)&$FF)+TEXT_W > $FF)
        ERROR   "the words cross a 256"
        ENDIF
        IF      (ROOM_REC*MAX_ROOMS) > STATE_LEN
        ERROR   "the room list doesn't fit in ST"
        ENDIF
        IF      SRVTBL <> MYNAME+NAME_LEN+1
        ERROR   "AKLOAD: MYNAME and SRVTBL must be one run"
        ENDIF
