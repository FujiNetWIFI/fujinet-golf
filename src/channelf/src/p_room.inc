; ---------------------------------------------------------------------------
; p_room.inc -- the waiting room and the scorecard (src/room.c). Page ROOM.
;
; The waiting room is two screens under one cursor (CUR): the course, who
; is here; then the host's eight settings. Forward and back move it, right
; and left change what it is on, a push starts the round. Who is not the
; host only looks.
;
;       FUJINET GOLF: MAIN             >HOLES       ALL
;      > 12 CARTRIDGE CREEK             PLAY        IN TURN
;        BY THOM                        BOTS        1
;        18 HOLES, PAR 72                ...
;       1>THOM      5
;       2 BOT PAR   6
;       3           7
;       4           8
;       PUSH:PLAY  STICK:CHANGE        PUSH:PLAY  STICK:CHANGE
;
; The scorecard has six holes across, two letters each, the holes by turns
; blue and red; a score is red under its hole's par, blue on it, green
; over it. The row that leads is on light blue. Eight players leave no room
; for the pars, seven or eight none for the help: the top left corner says
; it by turns.
;
;       HOLE     1 2 3 4 5 6 1/3
;       PAR      4 4 3 5 4 4
;       THOM     4 5 3 . . .  +1
; ---------------------------------------------------------------------------

CARDPER EQU 6                   ; holes a page of the scorecard
CARDCOL EQU 8                   ;  from this column
NLINES  EQU 1+N_SETTINGS        ; CUR: the course, then the settings
INKBLU  EQU CV1
INKRED  EQU CV2
INKGRN  EQU CV3

RENTER: ENTER
        CLR
        LR 0,A
        PI DCLS
        LDB CARDUP
        NI 0FFH
        BNZ RENC
        LDB SHOWN
        CI S_WAIT
        BZ RENW
RENC:   LDB ST+O_ROUND_AT       ; the scorecard, from the page the round is at
        LR 1,A
        CLR
        LR 2,A
REN1:   LR A,1
        CI CARDPER-1
        BC REN2
        AI -CARDPER
        LR 1,A
        LR A,2
        INC
        LR 2,A
        BR REN1
REN2:   LR A,2
        STB CPAGE
        CLR
        STB CSENT
        STB CTURN
        LI 90
        STB CBLINK
        PI CDRAW
        LDB ST+O_PHASE
        CI PH_OVER
        BNZ REN3
        SND UI_TURN
REN3:   LEAVE
RENW:   CLR
        STB CUR
        STB ASKED
        STB PEND
        PI WDRAW
        LEAVE

RSTATE: ENTER
        PI ONCARD
        BNZ RST1
        PI WDRAW
        LEAVE
RST1:   PI CDRAW
        LEAVE

RTICK:  ENTER
        PI ONCARD
        BNZ RTK1
        PI WPASS
        CLR
        LR 0,A
        LEAVE
RTK1:   PI CPASS                ; (r0: over the hole, and to go)
        LEAVE

; ONCARD -- Z if the waiting room is up.  Leaf.  Clobbers A, DC0.
ONCARD: LDB CARDUP
        NI 0FFH
        BNZ ONCX
        LDB SHOWN
        CI S_WAIT
ONCX:   POP

; ---------------------------------------------------------------------------
; Rows of words with an ink a letter: LINEB the letters, RINK the inks.
;
; RNEW -- both cleared: spaces in ink r2; DC0 = LINEB + r1.
; INKS -- r3 letters from column r1 in ink r2.  Leaf.  Clobbers A, r3, DC0.
; RSHOW -- the row r1 drawn on palette r2.
; RBLANK -- the row r1 blank, black.
; ---------------------------------------------------------------------------
RNEW:   ENTER
        LR A,1
        LR 4,A
        CLR
        LR 1,A
        LI TCOLS
        LR 3,A
        PI INKS
        LR A,4
        LR 1,A
        PI LNEW
        LEAVE

INKS:   DCI RINK
        LR A,1
        ADC
IKS1:   LR A,2
        ST
        DS 3
        BNZ IKS1
        POP

RSHOW:  ENTER
        LR A,1
        STB TXY
        PI BAND                 ; (it spends r1)
        CLR
        STB TXX
RSH1:   LDB TXX
        LR 1,A
        DCI RINK
        ADC
        LM
        STB TXINK
        LR A,1
        DCI LINEB
        ADC
        LM
        LR 0,A
        PI TXCH
        LDB TXX
        CI TCOLS
        BNZ RSH1
        LEAVE

RBLANK: ENTER
        LR A,1
        STB RROW2
        CLR
        LR 1,A
        LI INKBLU
        LR 2,A
        PI RNEW
        LDB RROW2
        LR 1,A
        LIS PALW
        LR 2,A
        PI RSHOW
        LEAVE

; SEATFL -- r1 = seat r3's flags; DC0 after them.  Leaf.  Clobbers A.
SEATFL: LR A,3
        SL 4
        DCI ST+O_SEATS+S_FLAGS
        ADC
        LM
        LR 1,A
        POP

; SEATNM -- seat r3's name at DC0.  Clobbers A, r2, DCs.
SEATNM: LR A,3
        SL 4
        XDC
        DCI ST+O_SEATS+S_NAME
        ADC
        XDC
        LIS NAME_LEN
        LR 2,A
        JMP PUTF

; HOSTME -- Z if we are the host.  Leaf.  Clobbers A, r0, DC0.
HOSTME: LDB MYSEAT
        LR 0,A
        LDB ST+O_HOST
        XS 0
        BNZ HSMX
        LR A,0
        NI 080H                 ; (watching: FF)
HSMX:   POP

; ---------------------------------------------------------------------------
; WDRAW -- the waiting room, the screen CUR is on.
; ---------------------------------------------------------------------------
WDRAW:  ENTER
        LDB CUR
        NI 0FFH
        BZ WDR1
        JMP WDSETS
WDR1:   LIS 1                   ; the room
        LR 1,A
        LI INKBLU
        LR 2,A
        PI RNEW
        PSTR TXROOM
        XDC
        DCI SRVTBL
        XDC
        LIS ROOM_LEN
        LR 2,A
        PI PUTF
        CLR
        LR 1,A
        LIS PALW
        LR 2,A
        PI RSHOW
        LIS 1                   ; the course: its number, its name
        LR 1,A
        LI INKBLU
        LR 2,A
        PI RNEW
        LDW 0, 1, ST+O_COURSE
        ATCOL 1
        PI NUM16
        LIS 1
        ADC
        XDC
        DCI ST+O_CNAME
        XDC
        LI COURSE_NAME
        LR 2,A
        PI PUTF
        LIS 1
        LR 1,A
        PI CURROW
        LIS 1                   ; whose it is
        LR 1,A
        LI INKBLU
        LR 2,A
        PI RNEW
        PSTR TXBY
        XDC
        DCI ST+O_CAUTHOR
        XDC
        LIS AUTHOR_LEN
        LR 2,A
        PI PUTF
        LIS 2
        LR 1,A
        LIS PALGREY
        LR 2,A
        PI RSHOW
        LIS 1                   ; how long
        LR 1,A
        LI INKBLU
        LR 2,A
        PI RNEW
        LDR 1, ST+O_CHOLES
        ATCOL 1
        PI DIG2S
        PSTR TXHPAR
        XDC
        LDB ST+O_CPAR
        LR 1,A
        XDC
        PI DIG2S
        LIS 3
        LR 1,A
        LIS PALGREY
        LR 2,A
        PI RSHOW
        CLR                     ; the seats, two a row
        STB RSEAT
WDR3:   CLR
        LR 1,A
        LI INKBLU
        LR 2,A
        PI RNEW
        PI WSEAT
        LDB RSEAT
        AI 4
        STB RSEAT
        PI WSEAT
        LDB RSEAT               ; (row 4 + seat)
        LR 1,A
        LIS PALGREY
        LR 2,A
        PI RSHOW
        LDB RSEAT
        AI -3
        STB RSEAT
        CI 4
        BNZ WDR3
WDRHLP: PI HOSTME               ; what we can do
        BNZ WDH1
        LIS 1
        LR 1,A
        LI INKBLU
        LR 2,A
        PI RNEW
        PSTR TXHOST
        BR WDH3
WDH1:   CLR
        LR 1,A
        LI INKBLU
        LR 2,A
        PI RNEW
        LDB MYSEAT
        CI NO_SEAT
        BNZ WDH2
        ATCOL 0
        PSTR TXWTCH
        BR WDH3
WDH2:   ATCOL 0                 ; "WAITING FOR THOM"
        PSTR TXWAIT
        LDB ST+O_HOST
        LR 3,A
        CI SEATS-1
        ATCOL 12
        BNC WDH2A
        PI SEATNM
        BR WDH3
WDH2A:  PSTR TXHOS2
WDH3:   LIS 8
        LR 1,A
        LIS PALW
        LR 2,A
        PI RSHOW
        LEAVE

; WSEAT -- seat RSEAT in its half of the row: its number, ours pointed at,
;   its name in its golfer's colour.
WSEAT:  ENTER
        LDB RSEAT
        LR 3,A
        CI 3
        CLR
        BC WST1
        LIS 12
WST1:   STB RCOL
        LR 1,A
        PI LCOL
        LR A,3
        AI '1'
        ST
        LDB MYSEAT
        XS 3
        LI '>'
        BZ WST2
        LI ' '
WST2:   LR 0,A
        LDB RCOL
        INC
        LR 1,A
        PI LCOL
        LR A,0
        ST
        PI SEATFL
        LR A,1
        NI SF_USED
        BNZ WST3
        LEAVE
WST3:   LDB RCOL
        AI 2
        LR 1,A
        PI LCOL
        PI SEATNM
        LR A,3                  ; (internal/chf SeatInk)
        DCI SEATIK
        ADC
        LM
        LR 2,A
        LDB RCOL
        LR 1,A
        LIS 12
        LR 3,A
        PI INKS
        LEAVE

SEATIK: DB CV2, CV1, CV2, CV1, CV2, CV2, CV1, CV2

; CURROW -- the row r1 put together: white on black with a mark before it
;   if the cursor (the host's) is on it, else on light grey. The cursor's
;   row: 1 the course, 0 to 7 the settings.
CURROW: ENTER
        LR A,1
        STB RROW2
        PI HOSTME
        BNZ CRW1
        LDB CUR
        LR 1,A
        AI -1                   ; the setting's row is CUR - 1, the course's 1
        BC CRW0
        LIS 1
CRW0:   LR 1,A
        LDB RROW2
        XS 1
        BNZ CRW1
        LI '>'
        STB LINEB
        LIS PALW
        BR CRW2
CRW1:   LIS PALGREY
CRW2:   LR 2,A
        LDB RROW2
        LR 1,A
        PI RSHOW
        LEAVE

; WDSETS -- the settings.
WDSETS: CLR
        STB RSEAT
WDS1:   PI WSET
        INCB RSEAT
        CI N_SETTINGS
        BNZ WDS1
        JMP WDRHLP

; WSET -- setting RSEAT's row: label and choice.
WSET:   ENTER
        CLR
        LR 1,A
        LI INKBLU
        LR 2,A
        PI RNEW
        LDR 1, RSEAT
        ATCOL 1
        PI SETNM
        LDB RSEAT
        LR 1,A
        DCI ST+O_SET
        ADC
        LM
        LR 3,A
        ATCOL 13
        PI SETVAL
        LDR 1, RSEAT
        PI CURROW
        LEAVE

TXROOM: DB "FUJINET GOLF: ",0
TXBY:   DB "BY ",0
TXHPAR: DB " HOLES, PAR ",0
TXHOST: DB "PUSH:PLAY STICK:CHANGE",0
TXWTCH: DB "WATCHING     MODE:LEAVE",0
TXWAIT: DB "WAITING FOR ",0
TXHOS2: DB "THE HOST",0

; ---------------------------------------------------------------------------
; WPASS -- a pass of the waiting room (wait_frame).
; ---------------------------------------------------------------------------
WPASS:  ENTER
        PI HOSTME
        BZ WPS1
        LDB INPRS               ; only looking: the two screens
        NI IN_UP+IN_DOWN
        BZ WPS0
        NI IN_DOWN
        BZ WPS0A
        LIS 1
WPS0A:  LR 1,A
        LDB CUR
        XS 1
        BZ WPS0
        LR A,1
        STB CUR
        PI WDRAW
WPS0:   LEAVE
WPS1:   LDB ASKED               ; the host wants the list of courses
        NI 0FFH
        BNZ WPS2
        LIS 1
        STB ASKED
        CLR
        STB CRSAT
        STB CRSAT+1
        PI NCRSES
WPS2:   LDB PEND                ; the page we stepped onto came?
        NI 0FFH
        BZ WPS5
        LDB CRSN
        CI 0FFH
        BZ WPS5
        LR 1,A
        LDB PEND
        LR 2,A
        CLR
        STB PEND
        LR A,1
        NI 0FFH
        BZ WPS5
        LR A,2
        CI 1
        CLR
        BZ WPS3
        LR A,1                  ; stepped back: its last
        AI -1
WPS3:   LR 1,A
        PI CRSNUM
        PI PICK
WPS5:   LDB EVBTN               ; a push: play
        NI 0FFH
        BZ WPS6
        LIS ACT_START
        LR 1,A
        CLR
        LR 2,A
        PI ACTQ
        SND UI_GO
        LEAVE
WPS6:   LDB INPRS
        NI IN_UP
        BZ WPS7
        LDB CUR
        NI 0FFH
        BZ WPS9
        AI -1
        BR WPS8
WPS7:   LDB INPRS
        NI IN_DOWN
        BZ WPS9
        LDB CUR
        CI NLINES-1
        BZ WPS9
        INC
WPS8:   LR 1,A
        LDB CUR
        STB RSEAT
        LR A,1
        STB CUR
        SND UI_TICK
        LDB RSEAT               ; from a setting to a setting: their two rows
        AI -1
        BNC WPS8A
        STB RSEAT
        LDB CUR
        NI 0FFH
        BZ WPS8A
        PI WSET
        LDB CUR
        AI -1
        STB RSEAT
        PI WSET
        LEAVE
WPS8A:  PI WDRAW
        LEAVE
WPS9:   LDB INPRS
        NI IN_LEFT+IN_RIGHT
        BNZ WPS10
        LEAVE
WPS10:  LDB CUR
        NI 0FFH
        BNZ WPS11
        PI NEIGHB               ; the next course of the list, or the one before
        PI PICK
        LEAVE
WPS11:  AI -1                   ; the setting's next choice, or the one before
        STB AARGS
        LR 1,A
        PI SETCNT               ; r0: how many it has
        LDB AARGS
        DCI ST+O_SET
        ADC
        LM
        LR 1,A
        LDB INPRS
        NI IN_RIGHT
        BZ WPS13
        LR A,1
        INC
        LR 1,A
        XS 0
        BNZ WPS14
        LR 1,A                  ; (round to the first: 0)
        BR WPS14
WPS13:  LR A,1
        NI 0FFH
        BNZ WPS13A
        LR A,0
WPS13A: AI -1
        LR 1,A
WPS14:  LR A,1
        STB AARGS+1
        LIS ACT_SET
        LR 1,A
        LIS 2
        LR 2,A
        PI ACTQ
        SND UI_TICK
        LEAVE

; CRSNUM -- r1:r0 = the number of course r1 of the page held.  Leaf.
;   Clobbers A, r2, DC0.
CRSNUM: DCI CRSES
        LR A,1
        LR 2,A
        NI 0FFH
        BZ CRN2
CRN1:   LI COURSE_REC
        ADC
        DS 2
        BNZ CRN1
CRN2:   LM
        LR 0,A
        LM
        LR 1,A
        POP

; PICK -- course r1:r0 asked for (0: nothing).
PICK:   ENTER
        LR A,0
        STB AARGS
        LR A,1
        STB AARGS+1
        NI 0FFH
        BNZ PCK1
        LR A,0
        NI 0FFH
        BZ PCK9
PCK1:   LIS ACT_COURSE
        LR 1,A
        LIS 2
        LR 2,A
        PI ACTQ
        SND UI_TICK
PCK9:   LEAVE

; NEIGHB -- r1:r0 = the course next to ours in the list, the way the stick
;   went; 0: not known yet (its page is asked for: PEND).
NEIGHB: ENTER
        LDB CRSN
        LR 6,A
        NI 0FFH
        BZ NGBNO
        CI 0FFH
        BNZ NGB0
NGBNO:  CLR
        LR 0,A
        LR 1,A
        LEAVE
NGB0:   LDW 4, 5, ST+O_COURSE   ; ours: which of the page is it: r3
        CLR
        LR 3,A
NGB1:   LR A,3
        LR 1,A
        PI CRSNUM
        LR A,0
        XS 4
        BNZ NGB2
        LR A,1
        XS 5
        BZ NGB3
NGB2:   LR A,3
        INC
        LR 3,A
        XS 6
        BNZ NGB1
        CLR                     ; not on it: its first
        BR NGBAT
NGB3:   LDB INPRS
        NI IN_RIGHT
        BZ NGB5
        LR A,3                  ; the next one
        INC
        LR 1,A
        XS 6
        LR A,1
        BNZ NGBAT
        LDB CRSAT               ; ... is on the next page, if there is one
        AS 6
        LR 0,A
        LDB CRSAT+1
        LNK
        LR 1,A
        LDB CRSTOT              ; (CRSAT + CRSN < CRSTOT: it is not their number)
        XS 0
        BNZ NGB4
        LDB CRSTOT+1
        XS 1
        BZ NGBNO
NGB4:   LDB CRSAT
        AI COURSE_PAGE
        STB CRSAT
        LDB CRSAT+1
        LNK
        STB CRSAT+1
        LIS 1
        BR NGB7
NGB5:   LR A,3                  ; the one before
        NI 0FFH
        BZ NGB6
        AI -1
NGBAT:  LR 1,A
        PI CRSNUM
        LEAVE
NGB6:   LDB CRSAT               ; ... is on the page before
        NI 0FFH
        BNZ NGB6A
        LDB CRSAT+1
        NI 0FFH
        JZ NGBNO
NGB6A:  LDB CRSAT
        AI -COURSE_PAGE
        STB CRSAT
        LDB CRSAT+1
        LNK
        AI 0FFH
        STB CRSAT+1
        LIS 2
NGB7:   STB PEND
        PI NCRSES
        JMP NGBNO

; ---------------------------------------------------------------------------
; CDRAW -- the scorecard: page CPAGE of the holes (card_draw).
; ---------------------------------------------------------------------------
CDRAW:  ENTER
        CLR                     ; how many play, the most holes any has played,
        STB CSEATS              ;  the best score of those who have
        STB CFULL
        LI 0FFH
        STB CBEST
        CLR
        LR 3,A
CDR1:   PI SEATFL
        LR A,1
        NI SF_USED
        BZ CDR4
        LM                      ; (S_STROKES)
        LM
        AI 080H                 ; its score, so that less is less
        LR 4,A
        LM
        LR 5,A                  ; its holes
        INCB CSEATS
        LDB CFULL
        LR 0,A
        XS 5
        BZ CDR2
        LR A,5                  ; more than any: the first of them
        COM
        AS 0                    ; full > its carries
        BC CDR4
        LR A,5
        STB CFULL
        BR CDR3
CDR2:   LDB CBEST
        COM
        AS 4                    ; its > best carries
        BC CDR4
CDR3:   LR A,4
        STB CBEST
CDR4:   LR A,3
        INC
        LR 3,A
        CI SEATS
        BNZ CDR1
        PI CHEAD                ; row 0: the holes
        CLR
        STB RROW
        LDB CSEATS
        CI SEATS-1
        BNC CDR5
        PI CPARS                ; row 1: their pars
        LIS 1
        STB RROW
CDR5:   CLR                     ; who plays
        STB RSEAT
CDR6:   LDB RSEAT
        LR 3,A
        PI SEATFL
        LR A,1
        NI SF_USED
        BZ CDR7
        INCB RROW
        PI CSEAT
CDR7:   INCB RSEAT
        CI SEATS
        BNZ CDR6
CDR8:   LDB RROW                ; the rows left are blank, the last the help
        CI 7
        BC CDR9
        LEAVE
CDR9:   INCB RROW
        CI 8
        BZ CDR10
        LR 1,A
        PI RBLANK
        BR CDR8
CDR10:  PI CHELP
        LEAVE

; CNEW -- a row of it begun: blue spaces.
CNEW:   CLR
        LR 1,A
        LI INKBLU
        LR 2,A
        JMP RNEW

; CTWO -- the number r1 (0-99) of hole RHOLE (0 to 5 on the page) in ink r2.
;   Clobbers A, r0-r3, DC0.
CTWO:   ENTER
        LR A,1
        LR 4,A
        LDB RHOLE
        SL 1
        AI CARDCOL
        LR 1,A
        LIS 2
        LR 3,A
        PI INKS
        PI LCOL
        LR A,4
        LR 1,A
        CI 9
        BNC CTW1
        LI ' '
        ST
CTW1:   PI DIG2S
        LEAVE

; CHOLE -- r1 = the round's hole that is hole RHOLE of the page; Z if there
;   is none.  Leaf.  Clobbers A, r2, DC0.
CHOLE:  LDB CPAGE               ; 6 * page
        SL 1
        LR 1,A
        SL 1
        AS 1
        LR 1,A
        LDB RHOLE
        AS 1
        LR 1,A
        LDB ST+O_ROUND_OF
        LR 2,A
        LR A,1
        COM
        AS 2                    ; of > it carries
        CLR
        LNK
        POP

; CHEAD -- "HOLE     1 2 3 4 5 6 1/3".
CHEAD:  ENTER
        PI CNEW
        LDB CTURN               ; the corner: the help's turn?
        NI 0FFH
        BZ CHD1
        ATCOL 0
        PSTR TXPUSH
        BR CHD3
CHD1:   LDB ST+O_PHASE
        CI PH_OVER
        BNZ CHD2
        ATCOL 0
        PSTR TXFINL
        BR CHD3
CHD2:   ATCOL 0
        PSTR TXHLES
CHD3:   CLR
        STB RHOLE
CHD4:   PI CHOLE
        BZ CHD6
        LR A,1
        INC
        LR 1,A
        LDB RHOLE
        NI 1
        LI INKBLU
        BZ CHD5
        LI INKRED
CHD5:   LR 2,A
        PI CTWO
CHD6:   INCB RHOLE
        CI CARDPER
        BNZ CHD4
        LDB ST+O_ROUND_OF       ; the pages, if there are more than one
        CI CARDPER
        BC CHD9
        LR 1,A
        CLR
        LR 2,A
CHD7:   LR A,2
        INC
        LR 2,A
        LR A,1
        AI -CARDPER
        LR 1,A
        BZ CHD8
        BC CHD7
CHD8:   LDB CPAGE
        LR 1,A
        ATCOL 21
        LR A,1
        AI '1'
        ST
        LI '/'
        ST
        LR A,2
        AI '0'
        ST
CHD9:   CLR
        LR 1,A
        LIS PALGREY
        LR 2,A
        PI RSHOW
        LEAVE

; CPARS -- the holes' pars.
CPARS:  ENTER
        PI CNEW
        ATCOL 0
        PSTR TXPARS
        CLR
        STB RHOLE
CPR1:   PI CHOLE
        BZ CPR2
        LR A,1
        DCI ST+O_CARD_PAR
        ADC
        LM
        LR 1,A
        LI INKBLU
        LR 2,A
        PI CTWO
CPR2:   INCB RHOLE
        CI CARDPER
        BNZ CPR1
        LIS 1
        LR 1,A
        LIS PALGREY
        LR 2,A
        PI RSHOW
        LEAVE

; CSEAT -- seat RSEAT's scores in row RROW.
CSEAT:  ENTER
        PI CNEW
        LDB RSEAT
        LR 3,A
        ATCOL 0
        PI SEATNM
        LDB MYSEAT              ; ours in red
        XS 3
        BNZ CST1
        CLR
        LR 1,A
        LI INKRED
        LR 2,A
        LIS NAME_LEN
        LR 3,A
        PI INKS
CST1:   CLR
        STB RHOLE
CST2:   PI CHOLE
        BZ CST7
        LR A,1                  ; its par
        DCI ST+O_CARD_PAR
        ADC
        LM
        LR 5,A
        LDB RSEAT               ; the strokes: ST+O_CARD + 18 seat + hole
        SL 1
        LR 3,A
        SL 1
        SL 1
        SL 1
        AS 3
        AS 1
        DCI ST+O_CARD
        ADCU
        LM
        LR 1,A
        NI 0FFH
        BNZ CST3
        LDB RHOLE               ; not played
        SL 1
        AI CARDCOL+1
        LR 1,A
        PI LCOL
        LI '.'
        ST
        BR CST7
CST3:   XS 5                    ; on its par blue, under it red, over it green
        LI INKBLU
        BZ CST5
        LR A,1
        COM
        AS 5                    ; par > strokes carries
        LI INKRED
        BC CST5
        LI INKGRN
CST5:   LR 2,A
        PI CTWO
CST7:   INCB RHOLE
        CI CARDPER
        BNZ CST2
        LDB RSEAT               ; against par: "  E", " +3", "-12"
        LR 3,A
        PI SEATFL
        LM
        LM
        LR 6,A
        LM
        LR 5,A                  ; (its holes)
        LR A,6
        NI 0FFH
        BNZ CST8
        ATCOL 23
        LI 'E'
        ST
        BR CST12
CST8:   LR 4,A
        NI 080H
        LI '+'
        LR 0,A
        LI INKGRN
        BZ CST9
        LR A,4
        COM
        INC
        LR 4,A
        LI '-'
        LR 0,A
        LI INKRED
CST9:   LR 2,A
        LI 20
        LR 1,A
        LIS 4
        LR 3,A
        PI INKS
        LR A,4                  ; the sign's place by its digits
        CI 99
        BC CST9A
        ATCOL 20                ; (every hole given up: +100 and more)
        LR A,0
        ST
        LR A,4
        LR 0,A
        CLR
        LR 1,A
        PI NUM16
        BR CST12
CST9A:  CI 9
        ATCOL 22
        BC CST10
        ATCOL 21
CST10:  LR A,0
        ST
        LR A,4
        LR 1,A
        PI DIG2S
CST12:  LIS PALGREY             ; the best of those who have played the most
        LR 4,A
        LDB CFULL
        NI 0FFH
        BZ CST14
        XS 5
        BNZ CST14
        LDB CBEST
        AI 080H
        XS 6
        BNZ CST14
        LIS PALSKY
        LR 4,A
CST14:  LDB RROW
        LR 1,A
        LR A,4
        LR 2,A
        PI RSHOW
        LEAVE

; CHELP -- row 8: what a push and the stick do.
CHELP:  ENTER
        PI CNEW
        LDB ST+O_PHASE
        CI PH_PLAY
        BNZ CHP2
        LDB ST+O_ROUND_OF
        CI CARDPER
        BC CHP1
        ATCOL 0
        PSTR TXMORB
        BR CHP9
CHP1:   ATCOL 0
        PSTR TXBACK
        BR CHP9
CHP2:   LDB MYSEAT
        CI NO_SEAT
        BZ CHP3
        LDB CSENT
        NI 0FFH
        BZ CHP4
CHP3:   ATCOL 0
        PSTR TXOTHR
        BR CHP9
CHP4:   LDB ST+O_ROUND_OF
        CI CARDPER
        BC CHP5
        ATCOL 0
        PSTR TXGOMO
        BR CHP9
CHP5:   ATCOL 0
        PSTR TXGOON
CHP9:   LIS 8
        LR 1,A
        LIS PALW
        LR 2,A
        PI RSHOW
        LEAVE

TXHLES: DB "HOLE",0
TXFINL: DB "FINAL",0
TXPUSH: DB "PUSH:GO",0
TXPARS: DB "PAR",0
TXMORB: DB "STICK:MORE  START:BACK",0
TXBACK: DB "START:BACK TO THE HOLE",0
TXOTHR: DB "WAITING FOR THE OTHERS",0
TXGOMO: DB "PUSH:GO ON  STICK:MORE",0
TXGOON: DB "PUSH:GO ON",0

; ---------------------------------------------------------------------------
; CPASS -- a pass of the scorecard (card_frame, play_frame): r0 = 1: over the
;   hole, and START or a push takes it off.
; ---------------------------------------------------------------------------
CPASS:  ENTER
        LDB CARDUP
        NI 0FFH
        BZ CPS1
        LDB EVBTN
        NI 0FFH
        BNZ CPS0
        LDB EVKEY
        CI KEY_CARD
        BNZ CPS1
CPS0:   LIS 1
        LR 0,A
        LEAVE
CPS1:
        IF TEST
        LDB TESTHK+3            ; (the rigs: passed for us)
        CI 2
        BNZ CPS1A
        LDB ST+O_PHASE
        CI PH_PLAY
        BZ CPS1A
        LIS 1
        STB EVBTN
CPS1A:
        ENDIF
        LDB INPRS               ; the stick: the other pages
        NI IN_LEFT+IN_RIGHT
        BZ CPS5
        LDB ST+O_ROUND_OF
        CI CARDPER
        BC CPS5
        LDB INPRS
        NI IN_RIGHT
        BNZ CPS2
        LDB CPAGE
        NI 0FFH
        BZ CPS5
        AI -1
        BR CPS4
CPS2:   INCB CPAGE              ; past the last: the first again
        CLR
        STB RHOLE
        PI CHOLE
        CLR
        BZ CPS4
        LDB CPAGE
CPS4:   STB CPAGE
        PI CDRAW
CPS5:   LDB EVBTN               ; a push: seen
        NI 0FFH
        BZ CPS7
        LDB CARDUP
        NI 0FFH
        BNZ CPS7
        LDB ST+O_PHASE
        CI PH_PLAY
        BZ CPS7
        LDB MYSEAT
        CI NO_SEAT
        BZ CPS7
        LDB CSENT
        NI 0FFH
        BNZ CPS7
        LIS 1
        STB CSENT
        LIS ACT_DONE
        LR 1,A
        CLR
        LR 2,A
        STB CTURN
        PI ACTQ
        SND UI_SELECT
        PI CDRAW
CPS7:   LDB CSEATS              ; no row for the help: the corner by turns
        CI SEATS-2
        BC CPS9
        LDB CBLINK
        AI -1
        STB CBLINK
        NI 0FFH
        BNZ CPS9
        LI 90
        STB CBLINK
        LDB CTURN
        INC
        NI 1
        LR 1,A
        LDB CSENT
        NI 0FFH
        BNZ CPS8
        LDB CARDUP
        NI 0FFH
        BNZ CPS8
        LR A,1
        STB CTURN
        PI CHEAD
        BR CPS9
CPS8:   CLR
        STB CTURN
CPS9:   CLR
        LR 0,A
        LEAVE
