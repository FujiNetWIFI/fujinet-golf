; words.asm -- bank 11: the hole's two rows of words under the picture: rows
; 12 and 13 of the 36-column kernel's text. server/internal/vcs (words.go) has
; them as the reference draws them.
;
;   HOLE 12  PAR 5  WIND  >12        45   the hole, its par, the wind (an
;                                         arrow and its speed), the shot clock
;   1W 250Y   PIN 412Y          FAIRWAY   our shot: the club and its carry,
;                                         the way to the pin, the lie
;   PT 40FT   CUP 18FT        FALL >2.5   ...with the putter: the gauge's
;                                         length, the way to the cup, the fall
;   1W 250Y   POWER  85%                  the gauge up
;    THOM     PIN 142Y            ROUGH   another's shot, on the seat's colour
;            ON THE FAIRWAY 235Y          what the last shot did, on the seat's
;
; A row is composed into the cartridge's row buffer (TROW, a TCHR a letter,
; TEND with its ink) only while no transaction is out, one row a frame: a
; hop of the picture's overscan, after the sound and before the link.
        CPU     6502
        INCLUDE "vcs.inc"
        INCLUDE "fujinet.inc"
        INCLUDE "gdefs.inc"
        INCLUDE "tail.inc"
        INCLUDE "proto.inc"
        INCLUDE "gen.equ"
        INCLUDE "ktab.inc.equ"

; the ticks the overscan's timer must hold: what a thing takes, and the
; link's hop and the trip home after it
ROWT    EQU     21              ; a row of words (the second: its rest),
PREPT   EQU     14              ;   the second row's blits and beginning,
TALKT   EQU     13              ;   the commentary's blit
BLMIN   EQU     9               ; a wait for a blit ends with this left (net.asm's NDMIN)
ROW13   EQU     WORDROW+1       ; the second row of words
COL     EQU     KT2             ; a row of words: the next column
HV      EQU     KT3             ; scratch
NUML    EQU     BPTR            ; a number being written
NUMH    EQU     BPTR+1

        ORG     $1000
WENTRY: lda     MSCR
        cmp     #SN_HOLE
        bne     WEXIT
        jsr     HWORDS
WEXIT:  lda     #BKNET          ; (MENT is ENWORK still: the link's hop)
        jmp     MGOTO

HWORDS: lda     HUDD
        and     #$30            ; a row went to the cartridge: drawn yet?
        beq     HWA
        lda     HUDD
        asl     a               ; (bit 6: the count's top bit as it was)
        eor     FNBTXG
        bmi     HWB
        lda     HUDD            ; not yet: a frame more, three at most
        sec
        sbc     #$10
        sta     HUDD
        rts
HWB:    lda     HUDD
        and     #$CF
        sta     HUDD
HWA:    lda     HUDD
        and     #$0F
        beq     HW9
        lda     FNACKS          ; (the cartridge takes a row only between
        cmp     FNSEQ           ;   transactions)
        bne     HW9
        ldx     #4              ; X: what is due. The second row begun comes
        lda     HUDD            ;   first (4: the cartridge has one row in
        and     #$0A            ;   the making); then the first row (0), the
        cmp     #$0A            ;   second's beginning (2), the
        beq     HW0             ;   commentary (6)
        ldx     #0
        lda     HUDD
        lsr     a
        bcs     HW0
        ldx     #2
        lsr     a
        bcs     HW0
        ldx     #6
HW0:    lda     HFLAGS
        and     #HF_LOAD
        bne     HW1             ; (a blank picture: the timer is the picture's)
        TLEFT   HW9
        cmp     HWT,x
        bcc     HW9
HW1:    lda     HWJ+1,x
        pha
        lda     HWJ,x
        pha
HW9:    rts
; the commentary's letters, over the row that ROW1 left blank in its ink
HW3:    lda     HUDD
        and     #$FB
        sta     HUDD
        jsr     R1VAR
        cpy     #6              ; (it may have gone meanwhile)
        bne     HW9
        lda     #PB_TALK
        sta     FNRSEL+FH_PATHO
        lda     #TEXTW
        sta     CBC
        lda     #0
        tax
        ldy     #FB_PATH
        jsr     BLROW
        jmp     BLWAIT

; ---------------------------------------------------------------- blits
; A blit lands when the cartridge has done what was asked before it: a row
; of words changed is hundreds of cycles of its time. An overscan has none
; to wait in, so a wait ends with BLMIN ticks left, which is too few for
; the link and the decoder: neither can post another blit over it (the
; cartridge has one slot), and it lands before the next frame's.
;
; BLROW -- the blit posted (FBLIT's registers) to the second row of words;
; BLPOST -- to CBD.
BLROW:  sta     MTMP2
        lda     #ROW13
        sta     CBD
        lda     #0
        sta     CBD+1
        lda     MTMP2
BLPOST: sta     FNRSEL+FH_BSL
        stx     FNRSEL+FH_BSH
        lda     CBD
        sta     FNRSEL+FH_BDL
        lda     CBD+1
        sta     FNRSEL+FH_BDH
        lda     CBC
        sta     FNRSEL+FH_BCNT
        lda     FNBGEN
        sta     MTMP
        sty     FNRSEL+FH_BGO
        rts
; BLWAIT -- until it has landed (carry clear) or the time is out (set)
BLWAIT: lda     FNBGEN
        cmp     MTMP
        bne     BLW8
        TLEFT   BLW9
        cmp     #BLMIN
        bcs     BLWAIT
BLW9:   sec
        rts
BLW8:   clc
        rts

; ---------------------------------------------------------------- composing
; PUTC -- a letter; PUTS -- WTXT's string at X (0 ends it); PADTO -- spaces
; to column A.
PUTC:   sta     FNRSEL+FH_TCHR
        inc     COL
        rts
PUTS:   lda     WTXT,x
        beq     PS9
        sta     FNRSEL+FH_TCHR
        inc     COL
        inx
        bne     PUTS
PS9:    rts
PADTO:  sec
        sbc     COL
        beq     PS9
        bcc     PS9
        tax
        clc
        adc     COL
        sta     COL
        lda     #' '
PD1:    sta     FNRSEL+FH_TCHR
        dex
        bne     PD1
        rts
; DEC8 -- A in decimal, no leading zeros; DEC16 -- NUMH:NUML (under 10000).
; (Quick: a row of words is most of a vblank.)
DEC8:   ldy     #0              ; (Y: a digit has been written)
        cmp     #100
        bcc     D8T
        ldx     #'1'
        sbc     #100
        cmp     #100
        bcc     D8H
        sbc     #100
        inx
D8H:    stx     FNRSEL+FH_TCHR
        inc     COL
        iny
D8T:    ldx     #'0'-1          ; the tens
        sec
D8L:    inx
        sbc     #10
        bcs     D8L
        adc     #10             ; (carry clear) the units
        cpx     #'0'
        bne     D8P
        cpy     #0
        beq     D8U
D8P:    stx     FNRSEL+FH_TCHR
        inc     COL
D8U:    ora     #'0'
        sta     FNRSEL+FH_TCHR
        inc     COL
        rts
DEC16:  lda     NUMH
        bne     D16
        lda     NUML
        jmp     DEC8
D16:    ldy     #0
        ldx     #'0'-1          ; the thousands
D16A:   inx
        lda     NUML
        sec
        sbc     #1000&$FF
        sta     NUML
        lda     NUMH
        sbc     #1000>>8
        sta     NUMH
        bcs     D16A
        lda     NUML
        adc     #1000&$FF
        sta     NUML
        lda     NUMH
        adc     #1000>>8
        sta     NUMH
        cpx     #'0'
        beq     D16B
        stx     FNRSEL+FH_TCHR
        inc     COL
        iny
D16B:   ldx     #'0'-1          ; the hundreds
D16C:   inx
        lda     NUML
        sec
        sbc     #100
        sta     NUML
        lda     NUMH
        sbc     #0
        sta     NUMH
        bcs     D16C
        lda     NUML
        adc     #100            ; (carry clear) what is left: under 100
        cpx     #'0'
        bne     D16D
        cpy     #0
        beq     D8T
D16D:   stx     FNRSEL+FH_TCHR
        inc     COL
        iny
        bne     D8T             ; (always)
; DIGITS -- A = how many digits NUMH:NUML has
DIGITS: ldx     #3
DG1:    lda     NUML
        cmp     PW10L-1,x
        lda     NUMH
        sbc     PW10H-1,x
        bcs     DG2
        dex
        bne     DG1
DG2:    inx
        txa
        rts
; ARROW -- the arrow for a direction A in sixteenths of a turn, and the
; column it covers with the next
ARROW:  clc
        adc     #1
        lsr     a
        and     #7
        ora     #ARROW0
        jsr     PUTC
        lda     #' '
        jmp     PUTC
; ENDROW -- the row done in ink A. The cartridge has one row buffer and
; draws from it when its other work lets it: its rows' count (FNBTXG) turns
; its top bit when it has. No waiting here (an overscan has no time for
; it): HUDD keeps the bit as it was (bit 6) and three frames to wait at
; most (bits 4 and 5), and HWORDS starts nothing until the count has turned.
ENDROW: tax
        lda     HUDD
        and     #$8F
        ora     #$30
        bit     FNBTXG
        bpl     ER1
        ora     #$40
ER1:    sta     HUDD
        stx     FNRSEL+FH_TEND
        rts

; ---------------------------------------------------------------- the first row
ROW0:   lda     #WORDROW
        sta     FNRSEL+FH_TROW
        lda     #0
        sta     COL
        ldx     #T_HOLE-WTXT
        jsr     PUTS
        lda     HEAD+O_HOLE
        jsr     DEC8
        lda     #9
        jsr     PADTO
        ldx     #T_PAR-WTXT
        jsr     PUTS
        lda     HEAD+O_PAR
        jsr     DEC8
        lda     #16
        jsr     PADTO
        ldx     #T_WIND-WTXT
        jsr     PUTS
        lda     #22
        jsr     PADTO
        lda     HEAD+O_WIND_MPH
        bne     R0A
        ldx     #T_CALM-WTXT
        jsr     PUTS
        jmp     R0B
R0A:    lda     HEAD+O_WIND_DIR
        jsr     ARROW
        lda     HEAD+O_WIND_MPH
        jsr     DEC8
R0B:    lda     HEAD+O_CLOCK    ; the shot clock, at the row's end
        cmp     #$FF
        beq     R0D
        ldx     HEAD+O_SUB
        cpx     #SS_AIM
        bne     R0D
        ldx     #35
        cmp     #10
        bcc     R0C
        dex
        cmp     #100
        bcc     R0C
        dex
R0C:    txa
        jsr     PADTO
        lda     HEAD+O_CLOCK
        jsr     DEC8
R0D:    lda     #C_WHITE
        jsr     ENDROW
        lda     HUDD
        and     #$FE
        sta     HUDD
        rts

; ---------------------------------------------------------------- the second
; The row is more than an overscan has: it is made in two frames. The first
; (HUDD's bit 3: done): its colour behind and another seat's name, which are
; blits, then the row begun and its first ten columns (the club, or the
; name). The second: the rest. The cartridge keeps a row in the making
; across frames and transactions; anything that changes what the row says
; makes it due from its beginning (DUE1), and HWORDS starts no other row
; between the two.
ROW1:   jsr     R1VAR
        lda     HUDD
        and     #8
        beq     R1S
        jmp     R1D
R1S:    lda     HUDD
        and     #$7F
        sta     HUDD
        cpy     #4
        bne     R1C
; another's name: eight bytes of the names' store, read back (the first
; blit: nothing is before it but a row it may still be making)
        lda     #PB_STAGE
        sta     FNRSEL+FH_PATHO
        lda     BCNT
        asl     a
        asl     a
        asl     a
        clc
        adc     #NAMEBASE
        pha
        clc
        adc     #NAME_LEN
        cmp     FNPLNL
        beq     R1N
        bcc     R1N
        pla                     ; (the store is not that long yet: no name;
        lda     HUDD            ;   the row comes again when it is)
        ora     #$80
        sta     HUDD
        bne     R1C
R1N:    lda     #(NWIN-OWNOFF)&$FF
        sta     CBD
        lda     #(NWIN-OWNOFF)>>8
        sta     CBD+1
        lda     #NAME_LEN
        sta     CBC
        pla
        ldx     #0
        ldy     #FB_PPOKE
        jsr     BLPOST
        jsr     BLWAIT
        bcs     R1X             ; (not in time: from the beginning, next frame)
R1C:    lda     HUDD
        ora     #8
        sta     HUDD
        ldx     #C_BLACK        ; the colour behind: a seat's for a shot not
        ldy     HV              ;   ours, and for a message
        cpy     #4
        bcc     R1C1
        cpy     #6
        bcs     R1C1
        ldx     BCNT
        lda     SEATBK,x
        tax
R1C1:   stx     CBC
        lda     #0
        tax
        ldy     #FB_K36BG
        jsr     BLROW
        jsr     R1PRE           ; (the row's letters are no blit's business)
        jmp     BLWAIT
; the row begun: its first ten columns
R1PRE:  lda     #ROW13
        sta     FNRSEL+FH_TROW
        lda     #0
        sta     COL
        ldy     HV
        cpy     #2
        bcc     R1X             ; (nothing, or the map)
        cpy     #5
        bcs     R1X             ; (a message is centred: all of it next frame)
        cpy     #4
        beq     R1PN
        jsr     CLUBT
        jmp     R1PT
R1PN:   lda     #' '            ; another's shot: the name
        jsr     PUTC
        lda     HUDD            ; (no name yet)
        bmi     R1PT
        ldx     #0
R1K1:   lda     NWIN,x
        beq     R1PT
        sta     FNRSEL+FH_TCHR
        inc     COL
        inx
        cpx     #NAME_LEN
        bne     R1K1
R1PT:   lda     #10
        jmp     PADTO
R1X:    rts
; R1VAR -- what the row shows: Y (and HV): 0 nothing, 1 the map's words, 2
; the power, 3 our shot, 4 a seat's shot, 5 a message, 6 the commentary;
; BCNT: the seat whose colour is behind (4, 5).
R1VAR:  ldy     #0
        bit     VFLAGS
        bpl     R1GO            ; no picture: an empty row
        iny                     ; 1: the map
        lda     VFLAGS
        lsr     a
        bcs     R1GO
        lda     MODE
        cmp     #PM_UP
        bcs     R1P             ; the gauge: the power
        lda     TALKF           ; with words from the server: our aim keeps
        lsr     a               ;   the row, and they take the last shot's
        bcc     R1NT            ;   result's place, or a row with nothing
        lda     MODE
        cmp     #PM_AIM
        beq     R1A
        lda     MSGT
        bne     R1T
        lda     HEAD+O_SUBJECT
        cmp     #SEATS
        bcc     R1A
R1T:    ldy     #6
        bne     R1GO
R1NT:   lda     MSGT            ; a message showing
        beq     R1A
        lda     HEAD+O_MSG
        beq     R1A
        lda     HEAD+O_MSG_SEAT
        cmp     #SEATS
        bcs     R1A
        ldy     #5
        bne     R1GO
R1P:    ldy     #2
        bne     R1GO
R1A:    ldy     #3              ; ours to aim
        lda     MODE
        cmp     #PM_AIM
        beq     R1GO
        iny                     ; 4: someone's shot
        lda     HEAD+O_SUBJECT
        cmp     #SEATS
        bcc     R1GO
        ldy     #0
R1GO:   sty     HV
        lda     HEAD+O_SUBJECT
        cpy     #5
        bne     R1B
        lda     HEAD+O_MSG_SEAT
R1B:    and     #7
        sta     BCNT
        rts
R1D:    lda     #0              ; the rest: from column 10 where the first
        ldy     HV              ;   frame wrote ten
        cpy     #2
        bcc     R1D0
        cpy     #5
        bcs     R1D0
        lda     #10
R1D0:   sta     COL
        tya
        bne     R1E
R1WH:   lda     #C_WHITE        ; (an empty row)
R1END:  jsr     ENDROW
        lda     HUDD            ; the row is done
        and     #$75
        sta     HUDD
        rts
R1E:    cpy     #6
        bne     R1E1
        lda     #C_HEAD         ; the commentary: the row blank in its ink,
        jsr     ENDROW          ;   then its letters over it (HW3, when the
        lda     HUDD            ;   row has been taken)
        and     #$75
        ora     #4
        sta     HUDD
        rts
R1E1:   dey
        bne     R1F
        lda     #8              ; the map
        jsr     PADTO
        ldx     #T_MAP-WTXT
        jsr     PUTS
        jmp     R1WH
R1F:    dey
        bne     R1G
; the gauge is up: the club (written), the power. The whole row again for
; each number: the cartridge makes it when it can, and nothing waits
        ldx     #T_POWER-WTXT
        jsr     PUTS
        lda     #18
        ldx     LEVEL
        cpx     #10
        bcc     R1P1
        lda     #17
        cpx     #100
        bcc     R1P1
        lda     #16
R1P1:   jsr     PADTO
        lda     LEVEL
        jsr     DEC8
        lda     #'%'
        jsr     PUTC
        jmp     R1WH
R1G:    dey
        bne     R1K
; ours: the club (written); then the way to the pin and the lie, or with
; the putter the way to the cup and the green's fall
        lda     CLUB
        cmp     #PUTTER
        bne     R1H
        lda     HEAD+O_PUTT_FT
        beq     R1H
        ldx     #T_CUP-WTXT
        jsr     PUTS
        jsr     DIST
        lda     HEAD+O_FALL_PCT
        beq     R1WH
        lda     HEAD+O_UNIT
        beq     R1WH
        lda     #25
        jsr     PADTO
        ldx     #T_FALL-WTXT
        jsr     PUTS
        lda     #30
        jsr     PADTO
        lda     HEAD+O_FALL_DIR
        jsr     ARROW
        ldy     #'0'            ; tenths of a per cent: n.n
        lda     HEAD+O_FALL_PCT
R1F1:   cmp     #10
        bcc     R1F2
        sbc     #10
        iny
        bne     R1F1
R1F2:   pha
        tya
        jsr     PUTC
        lda     #'.'
        jsr     PUTC
        pla
        ora     #'0'
        jsr     PUTC
        jmp     R1WH
R1H:    ldx     #T_PIN-WTXT
        jsr     PUTS
        jsr     DIST
        lda     #36
        jsr     LIE
        jmp     R1WH
R1K:    dey
        bne     R1M
; another's shot: the name (written), the way to the pin, the lie
        ldx     #T_PIN-WTXT
        jsr     PUTS
        jsr     DIST
        lda     #35
        jsr     LIE
R1SE:   ldx     BCNT
        lda     SEATIK,x
        jmp     R1END
; a message: its words, and how far it went, in the row's middle
R1M:    ldx     HEAD+O_MSG
        cpx     #N_MESSAGES
        bcs     R1SE
        lda     MSGSO,x
        tax
        lda     MSGS,x          ; its length
        sta     HV
        ldy     #0              ; Y: yards to tell
        lda     HEAD+O_MSG
        cmp     #MSG_GIMME
        bcs     R1M1
        lda     HEAD+O_MSG_VAL
        sta     NUML
        lda     HEAD+O_MSG_VAL+1
        sta     NUMH
        ora     NUML
        beq     R1M1
        txa                     ; (DIGITS spends X)
        pha
        jsr     DIGITS
        clc
        adc     #2              ; a space before, the Y after
        adc     HV
        sta     HV
        pla
        tax
        ldy     #1
R1M1:   sty     MTMP2
        lda     #36
        sec
        sbc     HV
        lsr     a
        stx     HV              ; (PADTO spends X)
        jsr     PADTO
        ldx     HV
        lda     MSGS,x
        tay
R1M2:   inx
        lda     MSGS,x
        sta     FNRSEL+FH_TCHR
        inc     COL
        dey
        bne     R1M2
        lda     MTMP2
        beq     R1SE
        lda     #' '
        jsr     PUTC
        jsr     DEC16
        lda     #'Y'
        jsr     PUTC
        jmp     R1SE

; CLUBT -- the club in hand and how far it goes: "1W 250Y"; the putter:
; the gauge's length, "PT 40FT"
CLUBT:  lda     CLUB
        ldx     MODE
        bne     CT1
        lda     HEAD+O_CLUB
CT1:    cmp     #NCLUBS
        bcc     CT2
        lda     #0
CT2:    pha
        asl     a
        tax
        lda     CLUBNM,x
        jsr     PUTC
        lda     CLUBNM+1,x
        jsr     PUTC
        lda     #' '
        jsr     PUTC
        pla
        cmp     #PUTTER
        bne     CT3
        lda     HEAD+O_PUTT_FT
        beq     CT4
        jsr     DEC8
FEET:   lda     #'F'
        jsr     PUTC
        lda     #'T'
        jmp     PUTC
CT3:    tax
        lda     CLUBYD,x
        jsr     DEC8
        lda     #'Y'
        jmp     PUTC
CT4:    rts
; DIST -- the distance to the pin, and its unit
DIST:   lda     HEAD+O_DIST
        sta     NUML
        lda     HEAD+O_DIST+1
        sta     NUMH
        jsr     DEC16
        lda     HEAD+O_UNIT
        bne     FEET
        lda     #'Y'
        jmp     PUTC
; LIE -- the lie's name, ending at column A
LIE:    ldx     HEAD+O_LIE
        cpx     #N_LIES
        bcs     LI9
        ldy     LIESO,x
        sec
        sbc     LIES,y
        sty     HV
        jsr     PADTO
        ldx     HV
        ldy     LIES,x
LI1:    inx
        lda     LIES,x
        sta     FNRSEL+FH_TCHR
        inc     COL
        dey
        bne     LI1
LI9:    rts


DSTART:
; what is due (HWORDS's X): the ticks the timer must hold for it, and it
HWT:    DB      ROWT,0,PREPT,0,ROWT,0,TALKT,0
HWJ:    DW      ROW0-1,ROW1-1,ROW1-1,HW3-1
WTXT:
T_HOLE: DB      "HOLE ",0
T_PAR:  DB      "PAR ",0
T_WIND: DB      "WIND",0
T_CALM: DB      "CALM",0
T_PIN:  DB      "PIN ",0
T_CUP:  DB      "CUP ",0
T_POWER: DB     "POWER",0
T_FALL: DB      "FALL",0
T_MAP:  DB      "THE HOLE FROM ABOVE",0
PW10L:  DB      10,100,1000&$FF
PW10H:  DB      0,0,1000>>8
        INCLUDE "wtab.inc"
        END
