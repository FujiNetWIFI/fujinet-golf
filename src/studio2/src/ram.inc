; ram.inc -- the ledger. Console RAM ($0800-$09FF): $0800-$080F the
; runtime's (rt/s2macro.inc), then the variables laid by CVAR on page $08
; (reached through RA: VAR/GETV/PUTV), page $09's buffers, the stack from
; $09FF down. The cart's RAM: image pages, read directly and written by
; POKE, laid by RGN in three areas; only the pages used are in the image.
; Nothing overlaps by construction; each area's end is checked.

CPTR    SET     V_APP
CVAR    MACRO   name, size
name    EQU     CPTR
CPTR    SET     CPTR+(size)
        ENDM

RPTR    SET     0
RAREA   MACRO   start
RPTR    SET     start
        ENDM
RGN     MACRO   name, size
name    EQU     RPTR
RPTR    SET     RPTR+(size)
        ENDM
RPAGE   MACRO                   ; the next region page-aligned
RPTR    SET     (RPTR+0FFH)&0FF00H
        ENDM
RAEND   MACRO   lim, name
        IF      RPTR > lim
        ERROR   "cart RAM area overflows"
        ENDIF
name    EQU     (RPTR+0FFH)&0FF00H
        ENDM

; ---- console RAM: core --------------------------------------------------------
        CVAR    TESTHK, 4       ; the harness's hook (3C C3, 5A ..., A5)
        CVAR    JIFFY, 2        ; the game's clock (jiffies run), lo hi
        CVAR    LASTRE, 1       ; RE.0 when the last pass began
        CVAR    DT, 1           ; jiffies this pass runs (at most 8)
        CVAR    PASSES, 2       ; the main loop's passes (the rigs read it)
        CVAR    FLAGS, 1        ; FL_*
        CVAR    KHELD, 2        ; the keys held now: bit k key k (either pad)
        CVAR    KNEW, 2         ;  pressed since the last pass took them
        CVAR    KNOW, 2         ;  and those this pass has
        CVAR    KTMP, 1         ; the key number OUT 2 latches
        CVAR    T0, 1           ; scratch for one routine at a time
        CVAR    T1, 1
        CVAR    T2, 1
        CVAR    T3, 1
        CVAR    T4, 1
        CVAR    T5, 1
        CVAR    T6, 1
        CVAR    T7, 1
        CVAR    KEV, 1          ; a key pressed or repeating (NONE: taken)
        CVAR    KLAST, 1        ;  the lowest key held at the last scan
        CVAR    KREPT, 1        ;  JIFFY lo when it repeats next
        CVAR    TXM, 1          ; txt_*'s mode (TM_SET, + TM_SHORT)
        CVAR    HX, 1           ; HLINE's next column (ui.inc)
        CVAR    MSGID, 1        ; the message (b7: the room forgotten)
        CVAR    MRC, 1          ; a count for a loop around calls
        CVAR    MYNAME, NAME_LEN+1 ; ASCII, NUL-padded
        CVAR    SRVTBL, ROOM_LEN+1 ; the room's id, NUL-padded ("": none)
        CVAR    SHOWS, 1        ; S_*: the screen up
        CVAR    LEAVET, 1       ; jiffies a second 0 leaves the round
        CVAR    SHPH, 1         ;  the state's phase when it was entered
        CVAR    MYSEAT, 1       ; our seat (NONE: watching)
        CVAR    TSTEP, 1        ; a test scene's steps done
        CVAR    TESTEV, 1       ; a test scene's link events (the rig pokes)
        CVAR    WATCHING, 1     ; 1: we asked to watch (HELLO's flag)
        CVAR    ASKED, 1        ; PLAY or WATCH asked for this room
FL_TEST EQU     01H             ; FLAGS: an offline test scene: the link is quiet
FL_MUTE EQU     02H

; ---- console RAM: the link (net.inc) ------------------------------------------------
        CVAR    NSEQ, 1         ; the SEQ ACKSEQ echoes when it is done
        CVAR    NKIND, 1        ; NK_*: the transaction out (0 none)
        CVAR    NWAIT, 1        ; passes it has been out
        CVAR    NLINK, 1        ; NL_*
        CVAR    NZERO, 0        ; (ninit zeroes NZERO up to NZEND)
        CVAR    NEVT, 1         ; EV_*: what this pass's step brought
        CVAR    NERR, 1         ; an E frame's code
        CVAR    NBW, 2          ; bytes a STATUS said are waiting, not read
        CVAR    TXF, 1          ; TX_*: frames waiting to be sent
        CVAR    ASEQ, 1         ; the action: seq, kind, args (its payload)
        CVAR    AK, 1
        CVAR    AARGS, 6
        CVAR    ANARG, 1        ;  how many args
        CVAR    TAKEN, 1        ; bytes taken from the link (mod 256)
        CVAR    CREDITED, 1     ;  and told the server
        CVAR    QUIET, 2        ; jiffies since a good frame
        CVAR    QPING, 2        ;  the same, to the next PING
        CVAR    QASK, 1         ;  and to the next HELLO,
        CVAR    QSAY, 1         ;  the next quiet credit
        CVAR    DOWED, 1        ; our D is unanswered: jiffies to its next
        CVAR    QDONE, 1
        CVAR    RHOLD, 1        ; b0-6 passes to the next RESYNC, b7 one owed
        CVAR    DLEFT, 1        ; the READ's bytes not yet decoded
        CVAR    DRPOS, 1        ; the reply's offset of the next one
        CVAR    DCODE, 1        ; the COBS block's data bytes left
        CVAR    FBN, 1          ; FBUF's bytes
        CVAR    DFLAG, 1        ; DF_*
        CVAR    TBLN, 1         ; T frames: the count (FF: none yet)
        CVAR    TBLHAVE, 1      ;  and the records in (a bit each)
        CVAR    SEGSID, 1       ; the segment in SCRIPT: its script, number,
        CVAR    SEGNO, 1        ;  flags, length so far; whole (SEGRDY)
        CVAR    SEGFLG, 1
        CVAR    SEGLEN, 2
        CVAR    SEGRDY, 1
        CVAR    SCNSV, 1        ; the scene in SCN: its sv, its bytes so far,
        CVAR    SCNLEN, 2       ;  whole
        CVAR    SCNWH, 1
        CVAR    CCNT, 1         ; the courses' page: its records (NONE: asked for)
        CVAR    CATN, 2         ; the catalog's bytes held whole
        CVAR    CATOK, 1        ;  and indexed (cat.inc)
        CVAR    NZEND, 0
        CVAR    NBAD, 1         ; frames that failed their sums (the rigs)
        CVAR    JOINT, 2        ; jiffies waiting for the first state
        CVAR    RAWN, 1         ; the frame being built: its length
        CVAR    BK, 1           ;  its TXF bit's number
        CVAR    SGAP, 1         ; jiffies before the next STATUS
        CVAR    DSV1, 1         ; decode's place across frend: the reply's
        CVAR    DSV2, 1         ;  pointer (low), the chunk's bytes left
        CVAR    DSID, 1         ; our D: the segment played
        CVAR    DSEG, 1
        CVAR    NRSYN, 1        ; resyncs asked for (the rigs)
        CVAR    CFIRST, 2       ; the courses' page: its first's place in the list
        CVAR    CTOT, 2         ;  and the list's length

; ---- console RAM: the picture (view.inc) -------------------------------------------
        CVAR    DRAWB, 1        ; the band being drawn (NONE: none)
        CVAR    PLACED, 1       ; the scene that stands on the screen (its sv)
        CVAR    IMGSV, 1        ;  and the one the cart's images hold
        CVAR    REDRW, 1        ; the picture was covered: put it back
        CVAR    SRB, 2          ; the decoder's place across a pass
        CVAR    SROW, 1         ;  the picture's row
        CVAR    SBROW, 1        ;  the band's
        CVAR    SRPT, 1         ;  repeats left of the row above
        CVAR    SBACK, 1        ;  then on from SNEXT
        CVAR    SPREV, 2        ;  that row
        CVAR    SNEXT, 2
        CVAR    SBID, 1         ;  the next image, its line
        CVAR    SBY, 1
        CVAR    POSED, 1        ; the golfer's pose as shown (NONE: not there)
        CVAR    GTOP, 1         ; the gauge's fill as drawn: its top row (0: no gauge)

; ---- console RAM: the hole (play.inc, script.inc) ------------------------------------
        CVAR    MODE, 1         ; P_*
        CVAR    CARDUP, 1       ; the scorecard is over the hole
        CVAR    WMAP, 1         ; the map was asked for
        CVAR    CLUB, 1         ; in hand
        CVAR    SHKEY, 1        ; the shot last begun (a turn is a stroke on a hole)
        CVAR    WAITSV, 1       ; no swing in this scene: another is coming
        CVAR    AIM, 2          ; quarter dots
        CVAR    AIMSNT, 2       ;  as the server last had it
        CVAR    AIMT, 1         ;  jiffies since
        CVAR    HELD, 1         ; jiffies a way has been held,
        CVAR    TURNT, 1        ;  at the edge
        CVAR    LEVEL, 1        ; the power, per cent
        CVAR    BSTEP, 1        ; the gauge's height, steps
        CVAR    BDIR, 1         ;  rising (1)
        CVAR    BROWS, 1        ;  its height, rows
        CVAR    FALLT, 1        ; the mark's fall: jiffies so far,
        CVAR    FALLN, 1        ;  to the line
        CVAR    MSGN, 1         ; the message last shown
        CVAR    MSGT, 1         ;  jiffies it stays over our help
        CVAR    MSGH, 1         ;  which half of it shows
        CVAR    PLAYING, 1      ; a shot is being played
        CVAR    PPC, 2          ;  its next op (the cart's address)
        CVAR    NFLY, 1         ;  frames left of a flight,
        CVAR    NSTILL, 1       ;  of a wait,
        CVAR    SWT, 1          ;  of the golfer's swing
        CVAR    PSTEPS, 1       ;  frames this pass runs
        CVAR    BSIZE, 1        ; the ball: its size (b7: no shadow),
        CVAR    BX, 3           ;  x 16.8,
        CVAR    BY, 2           ;  y and the shadow's y 8.8,
        CVAR    SY, 2
        CVAR    VX, 2           ;  their speeds
        CVAR    VY, 2
        CVAR    VS, 2

; ---- console RAM: a screen of words (room.inc, card.inc) ----------------------------------
        CVAR    WPAGE, 1        ; the waiting room's page; the scorecard's nine
        CVAR    WCUR, 1         ; the host's line
        CVAR    CSEL, 1         ; the course chosen, in the page
        CVAR    CPEND, 1        ; a page asked for: 1 its first, 2 its last is ours
        CVAR    CSHOW, 1        ; ours shows, not yet the room's
        CVAR    CPICKT, 1       ;  jiffies until it is asked for
        CVAR    WSTART, 1       ; the round is to start, once no action waits
        CVAR    WROW, 1         ; the row being drawn
        CVAR    SEATX, 1        ;  the column its score starts at
        CVAR    WDONE, 1        ; we have seen the scorecard
        CVAR    SNDID, 1        ; the sound playing (sound.inc)
        CVAR    SNDPH, 1        ;  its next pair (0: none)
        CVAR    SNDPL, 1
        CVAR    SNDT, 1         ;  JIFFY's low byte when it's due

PHEND   EQU     CPTR
        IF      PHEND > 0900H
        ERROR   "RAM ledger runs off page $08"
        ENDIF

; ---- page $09: BAND, or the frame and the row being built; the stack ----------------------
; Nothing on this page outlives the routine that builds it.
BAND    EQU     0900H           ; 192: a strip of the picture, column by column
RAWBUF  EQU     0900H           ; 40: a frame being built (HELLO is the longest)
NUMB    EQU     RAWBUF+40       ; 6: num_s's digits, NUL-ended
HLINE   EQU     NUMB+6          ; 17: a row of words being built
STKLOW  EQU     09C0H           ; the stack grows down from $09FF to here

; ---- the cart's RAM -----------------------------------------------------------
        RAREA   0A400H
        RGN     ST, STATE_LEN   ; the state, patched in place (Q frames): its seats on
                                ;  one page
        RGN     CATBUF, CAT_MAX ; the catalog (K frames)
        RGN     TBLS, MAX_ROOMS*ROOM_REC ; the room list (T frames)
        RGN     CRS, CPAGE_N*COURSE_REC ; a page of the courses (L frames)
        RGN     FBUF, MAX_FRAME+4 ; a frame being decoded
        RGN     CR_URL, 66      ; the socket's spec, "N:TCP://host:port/"
        RGN     CATIDX, 10      ; the catalog's lists (cat.inc)
        RGN     TXT, 2*TXTW     ; the server's words: the commentary, who watches
        RAEND   0B000H, CRAM1E
CRAM1   EQU     0A400H

        RAREA   0B400H
        RGN     SCN, SCN_MAX    ; the scene (V frames)
        RAEND   0C000H, CRAM2E
CRAM2   EQU     0B400H

        RAREA   0C400H
        RGN     SCRIPT, SCRIPT_BUF ; a held segment (S frames)
        RAEND   0D000H, CRAM3E
CRAM3   EQU     0C400H
        IF      HI(ST+O_SEATS) <> HI(ST+O_SEATS+SEATS*SEAT_REC-1)
        ERROR   "the seats cross a page (seat_rec)"
        ENDIF
