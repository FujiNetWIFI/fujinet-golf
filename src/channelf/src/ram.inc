; ---------------------------------------------------------------------------
; ram.inc -- the cart's RAM ($8000-$EFFF used; $F000 on is left alone: a DC0
; run there reaches the mailbox), directly read and written.
;
; It survives a console RESET (the cart has no reset line), so START sets
; every byte it relies on (it zeroes VARS..RAMEND).
;
; The regions are laid down one after another by RGN (no two can overlap);
; tools/chf/checksize.py prints them and fails the build past RAMTOP.
; ---------------------------------------------------------------------------

RAMTOP  EQU 0F000H

RAMPTR  SET 08000H
RGN     MACRO name, size
name    EQU RAMPTR
RAMPTR  SET RAMPTR+(size)
        ENDM

; PIC: the picture, a byte a pixel, pixel (x, y) at PIC + 128y + x (x 0-101,
; y 0-45; view.inc): bits 7-6 what shows there (a port-1 code), 5-4 what is
; there under the aim mark, the ball and the gauge (the same code), 3-0 the
; class of the ground.
        RGN PIC, 128*FH
        RGN DATA, 0800H         ; page DATA (the sounds), copied at START
        RGN ST, STATE_LEN       ; the last whole STATE
        RGN STAGE, STATE_LEN    ; the one being built (Q frames)
        RGN CATBUF, CAT_MAX     ; the CATALOG (K frames)
        RGN SCRIPT, SCRIPT_BUF  ; a held segment (S frames)
        RGN ROOMS, MAX_ROOMS*ROOM_REC ; the room list (T frames)
        RGN CRSES, COURSE_PAGE*COURSE_REC ; a page of the course list (L frames)
        RGN TXS, NTROWS*TCOLS*2 ; the words' shadow: code, ink a cell
        RGN PALS, 64            ; each screen row's palette shown (0-3)
        RGN PICPAL, FH          ; each picture row's palette
        RGN RUNBUF, 2*FW        ; a scene's row: class * 8, length a run
        RGN GUND, GOLF_W*GOLF_H ; what is under the golfer (a port-1 code >> 2)
        RGN FBUF, MAX_FRAME+4   ; a frame being decoded
        RGN RAWBUF, 48          ; a frame being built (HELLO is the longest)

; --- globals: VARS..RAMEND zeroed at START ---------------------------------
        RGN VARS, 0
VAR     MACRO name, size
name    EQU RAMPTR
RAMPTR  SET RAMPTR+(size)
        ENDM

; core: the clock and the pages
        VAR FRAMES, 2           ; the cart's tick when the loop last woke
        VAR CURPG, 1            ; page mapped at $4800
        VAR PGSP, 1             ; page stack depth (CURPG, PGSP, PGSTK in order)
        VAR PGSTK, 4            ; pages under a FAR call
        VAR JIFFY, 2            ; the game's clock (jiffies run)
        VAR DT, 1               ; jiffies this pass runs (FRAME; at most 8)
        VAR SNDB, 1             ; the tone bits now out on port 5 (7-6)
        VAR PASSES, 2           ; the main loop's passes (the rigs read it)
        VAR FLAGS, 1            ; FL_*
        VAR RCOUNT, 1           ; a count for a loop around calls
        VAR T2, 1

; the picture (view.inc)
        VAR VHDR, SCENE_HDR     ; the scene's header
        VAR VSV, 1              ; its number
        VAR VWHOLE, 1           ; 1: every row is here
        VAR VHN, 1              ; header bytes so far
        VAR VROW, 1             ; the row being read
        VAR VCOL, 1             ;  its pixels so far
        VAR VRUNN, 1            ;  its runs so far
        VAR VRUNK, 1            ; the runs of the last whole row (RUNBUF)
        VAR VBIG, 1             ; a long run's class waiting for its length (FF: none)
        VAR VOFF, 2             ; the scene's bytes so far (LE)
        VAR VPTR, 2             ; VFEED: its bytes (big-endian), how many left
        VAR VLEFT, 1

; the words and the palettes (disp.inc)
        VAR VMODE, 1            ; VM_*: what the picture's part of the screen shows
        VAR TXX, 1              ; the next letter's column (0-23)
        VAR TXY, 1              ;   its row (0-10)
        VAR TXINK, 1            ;   the ink code
        VAR TXPTR, 2            ;   a string being drawn
        VAR DS0, 16             ; disp scratch (never across a call)

; input and sound (input.inc, sound.inc)
        VAR INPDIR, 1           ; held directions (IN_*)
        VAR INPRS, 1            ; directions newly held this pass
        VAR INPBTN, 1           ; the button held
        VAR EVBTN, 1            ; the button was pushed this pass
        VAR EVKEY, 1            ; a key this pass (KEY_*)
        VAR INTWS, 1            ; the twist held (bits 4, 5)
        VAR INPREV, 1           ; last scan: the controller
        VAR INPREV0, 1          ; last scan: the console's buttons
        VAR SNDID, 1            ; playing (255 none)
        VAR SNDT, 1             ; jiffies left in this step
        VAR SNDN, 1
        VAR SNDMUTE, 1
        VAR SNDTONE, 1          ; tone bits held (port 5 bits 7-6)
        VAR SNDAGE, 1           ; jiffies into the step
        VAR SNDMODE, 1          ; its strike rule
        VAR SNDPTR, 2           ; the next step

; who and where (p_boot.inc)
        VAR MYSEAT, 1           ; our seat (FF: watching)
        VAR MYNAME, NAME_LEN+1  ; ASCII, NUL-padded
        VAR SRVTBL, ROOM_LEN+1  ; the room's id, NUL-padded
        VAR WATCHF, 1           ; we mean to watch, not play (HELLO's flag)
        VAR ASKPL, 1            ; asked already for this room
        VAR ASKUP, 1            ; the question is up (the rigs)
        VAR TALK, TCOLS+1       ; the server's words: the commentary,
        VAR WATCHT, TCOLS+1     ;  who is watching ("": none)
        VAR TALKJ, 1            ; jiffies left of the commentary's time
        VAR MSGID, 1            ; the boot page's message
        VAR FAILRM, 1           ;  and E_FAIL's: the room forgotten too

; the link (net.inc): NINIT zeroes NZERO up to NZEND
        VAR NSEQ, 1             ; the SEQ the cart echoes when it is done
        VAR NKIND, 1            ; NK_*: the transaction out (0 none)
        VAR NWAIT, 1            ; passes it has been out
        VAR NLINK, 1            ; NL_*
        VAR NBAD, 1             ; frames that failed their sums (the rigs)
        VAR NRESY, 1            ; RESYNCs sent (the rigs)
        VAR NWHY, 3             ;  and why: sums, a scene's piece, a script's
        VAR ASEQ, 1             ; the last action's seq (never 0)
        VAR NZERO, 0            ; NINIT zeroes NZERO..NZEND
        VAR NEVT, 1             ; EV_*: what this pass's step brought
        VAR NERR, 1             ; an E frame's code
        VAR NACKED, 1           ; the last action the server says it has
        VAR NBW, 2              ; bytes a STATUS said are waiting, not yet read
        VAR TXF, 1              ; TX_*: frames waiting to be sent
        VAR AQN, 1              ; actions waiting
        VAR AQB, AQ_MAX*AQ_REC  ;  each: args' count, seq, kind, args
        VAR AARGS, 6            ; ACTQ's args
        VAR TAKEN, 1            ; bytes taken from the link (mod 256)
        VAR CREDITED, 1         ;  and told the server
        VAR CQUIET, 1           ; the next credit is a quiet one
        VAR QUIET, 2            ; jiffies since a good frame
        VAR QPING, 2            ;  the same, to the next PING
        VAR QASK, 1             ;  and to the next HELLO, or D again
        VAR QSAID, 1            ; a quiet credit went since the last frame
        VAR RHOLD, 1            ; jiffies to the next RESYNC
        VAR ROWED, 1            ;  one owed
        VAR DOWED, 1            ; a D sent and nothing heard since
        VAR DLEFT, 1            ; the READ's bytes not yet decoded
        VAR DRPOS, 1            ; the reply's offset of the next one
        VAR DCODE, 1            ; (DCODE, FBN, DFLAG in this order: DECODE)
        VAR FBN, 1              ; FBUF's bytes
        VAR DFLAG, 1
        VAR ROOMN, 1            ; T frames: the count (FF: none yet)
        VAR ROOMHV, 1           ;  and the records in (a bit each)
        VAR CRSN, 1             ; L frames: records in the page (FF: asked)
        VAR CRSAT, 2            ;  the page's first place in the list
        VAR CRSTOT, 2           ;  how many courses there are
        VAR SEGRDY, 1           ; a segment whole in SCRIPT, not yet played
        VAR SEGLEN, 2           ;  its bytes so far
        VAR SEGSID, 1           ;  its shot, number, flags (in order)
        VAR SEGNO, 1
        VAR SEGFLG, 1
        VAR DSID, 1             ; the D owed: sid, seg
        VAR DSEG, 1
        VAR CATN, 2             ; the catalog's bytes held
        VAR CATOK, 1            ;  whole, its sums right, its lists found
        VAR NZEND, 0
        VAR JOINT, 2            ; jiffies waiting for the first state
        VAR DRP2, 3             ; DECODE's place across FREND
        VAR RAWN, 1             ; the frame being built: its length
        VAR BK, 1               ;  its TXF bit's number
        VAR ATCLUB, 2           ; the catalog's lists (big-endian addresses)
        VAR ATLIES, 2
        VAR ATTIER, 2
        VAR ATSETS, 2
        VAR ATMSGS, 2

; the screens (main.inc)
        VAR SHOWN, 1            ; S_*: the screen up
        VAR SHPHASE, 1          ;  and the phase it was drawn for
        VAR CARDUP, 1           ; the scorecard over the hole

; a hole (p_hole.inc): the rigs read UIBLK whole (server/cmd/chfcheck)
        VAR UIBLK, 0
        VAR MODE, 1             ; P_*
        VAR CLUB, 1             ; the club in our hand
        VAR AIM, 2              ; our aim, quarter pixels (LE)
        VAR POSED, 1            ; the golfer as drawn: his pose (FF: nobody)
        VAR POSEST, 1           ;  whose clothes
        VAR AIMON, 1            ; the aim mark as drawn: 1, its place
        VAR AIMX, 1             ;  left column, the row of its foot, its step (1 or FF)
        VAR AIMY, 1
        VAR AIMSTP, 1
        VAR BALLSZ, 1           ; the ball as drawn: size (0: none), column, foot's row,
        VAR BALLX, 1            ;  shadow's row (FF: none)
        VAR BALLY, 1
        VAR BALLSH, 1
        VAR GAUGON, 1           ; the gauge as drawn: 1, its rows, its mark's row (FF none)
        VAR GAUGLV, 1
        VAR GAUGMK, 1
        VAR WORDSW, 1           ; the second row's words (W_*)
        VAR POWER, 1            ; the power taken or rising, per cent
        VAR UIEND, 0
        VAR PLACED, 1           ; the scene whose things are on it
        VAR RESTST, 1           ;  and whose shot it was then
        VAR WANTMP, 1           ; the map asked for
        VAR WAITSV, 1           ; the scene we asked to change
        VAR SHOTKY, 1           ; the stroke our aim was begun for
        VAR NEWKEY, 1           ;  and the state's
        VAR HELDJ, 1            ; jiffies the stick has been held
        VAR EDGEJ, 1            ;  and at the picture's edge
        VAR TWISTJ, 1           ; jiffies the knob has been twisted
        VAR AIMSNT, 2           ; the aim the server was last told
        VAR AIMTJ, 1            ;  and jiffies since
        VAR BARDIR, 1           ; the gauge: 1 rising
        VAR BARP, 2             ;  its height, rows 8.8 (LE)
        VAR BARAT, 1            ; JIFFY when it last moved
        VAR FALLT, 1            ; the mark's jiffies falling
        VAR FALLN, 1            ;  and to the line
        VAR MSGSN, 1            ; the last message's number
        VAR MSGJ, 1             ; jiffies left of its time on the screen
        VAR PLAYNG, 1           ; a script is playing
        VAR PC0, 2              ;  its next op (big-endian)
        VAR NFLY, 1             ;  jiffies left of a flight's leg, of a wait, of the swing
        VAR NWAITJ, 1
        VAR SWINGT, 1
        VAR BSIZE, 1            ;  the ball's size (and SIZE_NO_SHADOW)
        VAR BXF, 1              ;  its column 16.8, its row and its shadow's 8.8 (LE)
        VAR BXI, 2
        VAR BYF, 2
        VAR SYF, 2
        VAR VXF, 2              ;  their speeds
        VAR VYF, 2
        VAR VSF, 2
        VAR GOLFNP, 1           ; the golfer being drawn: his pose
        VAR GOLFNS, 1           ;  and his seat
        VAR BLNEW, 16           ; the ball's pixels: a count, then column, row, value each
        VAR BLOLD, 16           ;  and as drawn
        VAR ANL, 1              ; the aim mark's rows being drawn: their left column
        VAR ANW, 1              ;  how wide
        VAR ANO, 1              ;  where in them the mark is (FF: nowhere)
        VAR ANR, 1              ;  the row
        VAR ANS, 1              ;  and the way to the next (1 or FF)
        VAR ANUP, 1             ;  how many from its tip
        VAR ANX, 1              ; the aim mark asked for: its left column
        VAR ANY, 1              ;  its tip's row
        VAR GGN, 1              ; the gauge's rows being drawn: the first, how many
        VAR GGNEND, 1
        VAR GGNMK, 1            ;  its mark's row asked for
        VAR HTMP, 16            ; the things' scratch
        VAR CWORD, 40           ; a word of the catalog's (and a number)
        VAR LINEB, 32           ; a row of words being put together

; the waiting room and the scorecard (p_room.inc)
        VAR CUR, 1              ; the waiting room's cursor
        VAR ASKED, 1            ;  the course list asked for
        VAR PEND, 1             ;  a page of it stepped onto (1 its first, 2 its last)
        VAR CPAGE, 1            ; the scorecard's page of holes
        VAR CSENT, 1            ;  we have said we have seen it
        VAR CSEATS, 1           ;  seats in use
        VAR CBEST, 1            ;  the best score against par
        VAR CFULL, 1            ;  the most holes anyone has played
        VAR CBLINK, 1           ;  passes to the corner's other word
        VAR CTURN, 1            ;  1: it is the help's turn there
        VAR RINK, TCOLS         ; a row's inks, a letter each
        VAR RROW, 1             ; the row, the seat, the hole being drawn
        VAR RROW2, 1
        VAR RSEAT, 1
        VAR RCOL, 1
        VAR RHOLE, 1

; scratch for the logic (any routine; never across a call)
        VAR GT, 32
; the rigs' (flags.inc TEST)
        VAR TESTHK, 4           ; the test hook (p_boot.inc)
        VAR TESTEV, 1           ; an offline scene: the next pass's NEVT
        VAR FIXLEN, 2           ;  a scene in FIXBUF: its length (LE)
        VAR FIXRDY, 1           ;  1: feed it to the picture (0 again when done)
        VAR TCMD, 1             ;  a thing to draw (p_hole.inc HTEST), r0 to r3
        VAR TREGS, 4
        IF TEST
        RGN FIXBUF, 0400H
        ENDIF
RAMEND  EQU RAMPTR
        IF RAMEND > RAMTOP
        ERROR "RAM past RAMTOP"
        ENDIF
