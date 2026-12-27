; card.inc -- the scorecard (src/room.c), small letters: the course and the
; hole on line 0, the holes' numbers on 6, their pars on 12, then a player
; every 12 lines from 19: the name and the score against par, the nine
; scores under it. Seven dots a hole: a ten is a one a dot wide, then its
; digit. The leader has an arrow. 4 6 the other nine; 5 goes on; 2 8 play or
; watch (card_text).
;
; WPAGE the nine (0, 1); WDONE: we have said we have seen it.

CARDY   EQU     19

        RFIT    110
card_enter:
        SETV    WDONE, 0
        GETS    O_ROUND_AT              ; the nine being played
        SMI     9
        LDI     0
        SHLC
        PUTV    WPAGE
        GETS    O_PHASE
        XRI     PH_OVER
        BNZ     card_draw
        SND     UI_TURN
card_draw:
        HOLD1
        FCALL   scr_wipe
        FCALL   cd_head
        FCALL   cd_lead
        SETV    T4, 0
cdd1:   FCALL   in_poll                 ; (this is long: the keys meanwhile)
        FCALL   cd_seat
        INCV    T4
        XRI     SEATS
        BNZ     cdd1
        FCALL   card_text
        HOLD0
        FRET

; card_text: the commentary where the last empty seat would be; at the foot,
;   whether we play (2 8 changes it), or that the room is full.
        RFIT    98
card_text:
        FCALL   free_seat
        XRI     NONE
        BZ      ctx0
        LDI     0
        FCALL   tx_row
        GETV    T3                      ; 12 lines a seat
        SHL
        SHL
        STR     R2
        SHL
        ADD
        ADI     CARDY
        FCALL   hl_small
ctx0:   LDI     1                       ; "THE ROOM IS FULL"
        FCALL   tx_ptr
        LDN     R8
        XRI     'T'
        BNZ     ctx2
        LDI     1
        FCALL   tx_row
        BR      ctx3
ctx2:   FCALL   hl_new
        LDR     R8, s_cardw
        GETV    MYSEAT
        XRI     NONE
        BZ      ctx1
        LDR     R8, s_cardp
ctx1:   FCALL   hl_str
ctx3:   LDI     CARD_YOU
        FJMP    hl_small
s_cardp: DB     "YOU: PLAYING 28", 0
s_cardw: DB     "YOU: WATCHING 28", 0

; cd_head: what it is after, how to go on, by turns (WROW: 0 the first); the
;   holes' numbers, the pars.
        RFIT    112
cd_head:
        FCALL   cd_title
        SETV    T5, 6                   ; the numbers
        SETV    T2, 0
cdh1:   FCALL   cd_hole
        BNF     cdh2
        GLO     R9
        ADI     1
        FCALL   cd_num
cdh2:   INCV    T2
        XRI     9
        BNZ     cdh1
        SETV    T5, 12                  ; the pars
        SETV    T2, 0
cdh3:   FCALL   cd_hole
        BNF     cdh4
        GLO     R9
        ADI     LO(ST+O_CARD_PAR)
        PLO     RB
        LDI     HI(ST+O_CARD_PAR)
        ADCI    0
        PHI     RB
        LDN     RB
        FCALL   cd_num
cdh4:   INCV    T2
        XRI     9
        BNZ     cdh3
        PARS                            ; a line under them
        P       0
        P       17
        P       64
        P       1
        P       TM_SET
        GOP     TOP_RECT
        FRET

; cd_hole: R9.0 = the hole at place T2 of the nine; DF = 0 past the last.
        RFIT    31
cd_hole:
        GETV    WPAGE
        BZ      cde1
        LDI     9
cde1:   STR     R2
        GETV    T2
        ADD
        PLO     R9
        STR     R2
        GETS    O_ROUND_OF
        SD                              ; hole - holes: DF = 1 past the last
        LDI     0
        SHLC
        XRI     1
        SHR
        FRET

; cd_num: the number D (1-19) at place T2 on line T5.
        RFIT    107
cd_num: PUTV    T6
        SMI     10
        BNF     cdn1
        PUTV    T6
        PARS                            ; the ten: a stroke
        FCALL   cd_x
        SMI     2
        PD
        GETV    T5
        PD
        P       1
        P       5
        P       TM_SET
        GOP     TOP_RECT
cdn1:   PARS
        FCALL   cd_x
        PD
        GETV    T5
        PD
        P       TM_SET+TM_SHORT
        GETV    T6
        ADI     '0'
        PD
        GOP     TOP_PTEXT
        FRET
cd_x:   GETV    T2                      ; D = 7 T2 + 4
        SHL
        SHL
        SHL
        STR     R2
        GETV    T2
        SD
        ADI     4
        FRET

; cd_title: line 0.
        RFIT    216
cd_title:
        FCALL   hl_new
        GETV    WROW
        BNZ     cdt5
        GETS    O_PHASE
        XRI     PH_OVER
        BNZ     cdt1
        LDR     R8, s_final
        FCALL   hl_str
        BR      cdt9
cdt1:   LDR     R8, s_after             ; AFTER 3 OF 9
        FCALL   hl_str
        GETS    O_ROUND_AT
        PLO     R9
        GETS    O_PHASE
        XRI     PH_CARD
        BNZ     cdt2
        INC     R9
cdt2:   GLO     R9
        FCALL   hl_byte
        LDR     R8, s_of
        FCALL   hl_str
        GETS    O_ROUND_OF
        FCALL   hl_byte
        BR      cdt9
cdt5:   GETS    O_PHASE                 ; the keys
        XRI     PH_PLAY
        BNZ     cdt6
        LDR     R8, s_back9
        BR      cdt8
cdt6:   GETV    WDONE
        BNZ     cdt7
        GETV    MYSEAT
        XRI     NONE
        BZ      cdt7
        LDR     R8, s_goon
        BR      cdt8
cdt7:   LDR     R8, s_others
        FCALL   hl_str
        BR      cdt9
cdt8:   FCALL   hl_str
        GETS    O_ROUND_OF
        SMI     10
        BNF     cdt9
        LDR     R8, s_nine
        FCALL   hl_str
cdt9:   LDI     0
        PHI     R9
        PLO     R9
        FJMP    hl_at
s_final: DB     "FINAL SCORES", 0
s_after: DB     "AFTER ", 0
s_of:   DB      " OF ", 0
s_goon: DB      "5 GO ON", 0
s_nine: DB      " 6 NINE", 0
s_others: DB    "FOR THE OTHERS", 0

; cd_lead: T0 = the most holes anybody has played, T1 the least against par
;   (+ 80H) of those who have.
        RFIT    91
cd_lead:
        SETV    T0, 0
        SETV    T1, 0FFH
        SETV    T2, 0
cdl1:   GETV    T2
        FCALL   seat_rec
        GLO     RB
        ADI     S_FLAGS
        PLO     RB
        LDN     RB
        ANI     SF_USED
        BZ      cdl4
        GLO     RB
        ADI     S_TO_PAR-S_FLAGS
        PLO     RB
        LDA     RB
        XRI     80H
        PLO     R9                      ; against par
        LDN     RB
        PHI     R9                      ; holes played
        STR     R2
        GETV    T0
        SM                              ; T0 - thru
        BZ      cdl2
        BDF     cdl4
        GHI     R9                      ; further than any before
        PUTV    T0
        BR      cdl3
cdl2:   GLO     R9
        STR     R2
        GETV    T1
        SM                              ; T1 - ours
        BNF     cdl4
cdl3:   GLO     R9
        PUTV    T1
cdl4:   INCV    T2
        XRI     SEATS
        BNZ     cdl1
        FRET

; cd_seat: seat T4's lines. (T3 its record.)
        RFIT    127
cd_seat:
        GETV    T4
        FCALL   seat_rec
        GLO     R8
        PUTV    T3
        ADI     S_FLAGS
        PLO     R8
        LDN     R8
        ANI     SF_USED
        BNZ     cds1
        FRET
cds1:   FCALL   hl_new
        GETV    T4
        FCALL   hl_seat
        GETV    HX
        PUTV    SEATX
        FCALL   cd_topar
        GETV    T3                      ; the leader: an arrow
        ADI     S_TO_PAR
        PLO     RB
        LDI     HI(ST+O_SEATS)
        PHI     RB
        LDA     RB
        XRI     80H
        STR     R2
        GETV    T1
        XOR
        BNZ     cds2
        LDN     RB
        BZ      cds2
        STR     R2
        GETV    T0
        XOR
        BNZ     cds2
        LDR     R9, HLINE+1
        LDI     '>'
        STR     R9
cds2:   GETV    T4                      ; line 22 + 12 seat
        SHL
        SHL
        STR     R2
        SHL
        ADD
        ADI     CARDY
        PUTV    T5
        PHI     R9
        LDI     0
        PLO     R9
        FCALL   hl_at
        GETV    T5
        ADI     6
        STR     RA
        SETV    T2, 0
        FJMP    cd_scores

; cd_scores: seat T4's nine on line T5: a dot for a hole not played.
        RFIT    86
cd_scores:
        FCALL   cd_hole
        BNF     cdc3
        GETV    T4                      ; O_CARD + 18 seat + hole
        SHL
        STR     R2
        SHL
        SHL
        SHL
        ADD
        STR     R2
        GLO     R9
        ADD
        ADI     LO(ST+O_CARD)
        PLO     RB
        LDI     HI(ST+O_CARD)
        ADCI    0
        PHI     RB
        LDN     RB
        BZ      cdc1
        FCALL   cd_num
        BR      cdc3
cdc1:   PARS
        FCALL   cd_x
        ADI     1
        PD
        GETV    T5
        ADI     4
        PD
        P       1
        P       1
        P       TM_SET
        GOP     TOP_RECT
cdc3:   INCV    T2
        XRI     9
        BNZ     cd_scores
        FRET

; cd_topar: seat T3's score against par at the row's right: E, +3, -2.
        RFIT    49
cd_topar:
        GETV    T3
        ADI     S_TO_PAR
        PLO     RB
        LDI     HI(ST+O_SEATS)
        PHI     RB
        LDN     RB
        PLO     RC
        BNZ     cdp1
        LDI     'E'
        FCALL   hl_ch
        BR      cdp3
cdp1:   ANI     80H
        BZ      cdp2
        GLO     RC
        SDI     0
        PLO     RC
        LDI     '-'
        BR      cdp2a
cdp2:   LDI     '+'
cdp2a:  FCALL   hl_ch
        GLO     RC
        FCALL   hl_byte
cdp3:   GETV    SEATX
        FJMP    hl_right

; ---------------------------------------------------------------------------
; card_pass -- a pass of the scorecard.
; ---------------------------------------------------------------------------
        RFIT    149
card_pass:
        KEYP    2                       ; play, or watch
        BNZ     cdqc
        KEYP    8
        BZ      cdq0
cdqc:   FJMP    seat_chg
cdq0:   KEYP    4
        BNZ     cdq1
        KEYP    6
        BZ      cdq2
cdq1:   GETS    O_ROUND_OF
        SMI     10
        BNF     cdq2
        GETV    WPAGE
        XRI     1
        STR     RA
        SND     UI_TICK
        FJMP    card_draw
cdq2:   KEYP    5
        BZ      cdq3
        GETS    O_PHASE
        XRI     PH_PLAY
        BZ      cdq3
        GETV    MYSEAT
        XRI     NONE
        BZ      cdq3
        GETV    WDONE
        BNZ     cdq3
        SETV    WDONE, 1
        SETV    ANARG, 0
        LDI     ACT_DONE
        FCALL   act_q
        SND     UI_SELECT
        SETV    WROW, 1
        FJMP    cd_title
cdq3:   GETV    JIFFY                   ; the title and the keys, by turns
        ANI     80H
        SHL
        LDI     0
        SHLC
        STR     R2
        GETV    WROW
        XOR
        BZ      cdq9
        LDN     R2
        STR     RA
        FJMP    cd_title
cdq9:   FRET
