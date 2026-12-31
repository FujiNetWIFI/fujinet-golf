; scr.asm -- bank 7: the screens of words (the title, the name keyboard,
; the room list, joining, a message, the waiting room, its settings, the
; scorecard), on the cartridge's 36-column kernel: 14 rows of 36, an ink a
; row. FujiBarrage's screens bank.
;
; The kernel is Omegamatrix's "36 Character Kernel (redux)" (AtariAge, 2021),
; used with his permission. Its glyphs are the immediate operands of unrolled
; code, so the CARTRIDGE writes that code from the text it is sent (firmware
; vcs_k36.c) and serves it as banks K36BK0 up; this bank does his bank 0's
; set-up, jumps in through KGO, and gets the frame back at $17FD (the last
; thing in this bank).
;
; A new screen: the kernel off and on (it starts blank, with no glyphs of
; ours: the arrows are loaded again), its rows from scr.inc, and the STATE
; asked for again (the decoder writes names, numbers and the card into the
; screen showing as they come). That happens in BLANK frames, as many as
; the cartridge needs (the link posts nothing meanwhile: net.asm HELD), and only
; while no transaction is out: the cartridge holds text rows and blits until
; a transaction is back, and it has one row buffer and one blit slot.
;
; The picture's kernel (kern.asm) shows this text's last two rows under
; the picture, so the kernel stays on there.
        CPU     6502
        INCLUDE "vcs.inc"
        INCLUDE "fujinet.inc"
        INCLUDE "gdefs.inc"
        INCLUDE "tail.inc"
        INCLUDE "proto.inc"
        INCLUDE "gen.equ"
        INCLUDE "scrpos.inc"
        INCLUDE "bootsyms.inc"
        INCLUDE "snddefs.inc"

K36P1X  EQU     64              ; his P1_POSITION
K36MX   EQU     143             ; his M0_POS; the odd frame's missiles are 4 on
SBMINV  EQU     4               ; ticks a wait for the cartridge leaves: the
                                ;   vblank (its set-up waits the timer out)
SBMINB  EQU     40              ;   a blank frame (the link's hop follows)
ROWMIN  EQU     14              ; ticks a row (36 stores and its wait) wants
STEPMIN EQU     80              ; ticks a step of the set-up begins with: a row,
                                ;   1600 cycles of the cartridge's, and SBMINB

; pool cells (this bank's own time: no hop is running)
LSTP    EQU     BPTR            ; 2: the screen's row list
KRW     EQU     KT0             ; a wanted row
KINK    EQU     KT1             ; a row's ink
KMIN    EQU     KT2             ; the ticks a wait leaves (SBMINV, SBMINB)

        ORG     $1000
SENTRY: lda     MENT
        cmp     #ENFRAME
        bne     SE0
        jmp     SFR
SE0:    cmp     #ENVB
        bne     SE1
SVHOME: jmp     SFV             ; (the vblank's hops come home here: the rigs' probe)
SE1:    cmp     #ENLINK
        beq     SLK
        cmp     #ENBLANK
        beq     SE2
        cmp     #ENREDO
        beq     SE2
        cmp     #ENRESUME
        beq     SEN
        lda     #SU_OFF         ; a new screen: from the start
        sta     HUDD
        bne     SEN
SE2:    jmp     SRST

; ---------------------------------------------------------------- blank frames
; A new screen: its first frame is blank, its rows are composed while the
; picture's time goes by (every frame stays 262 lines), and the link has a
; turn there too. What did not fit goes on in the next frame (ENRESUME).
SEN:    jsr     SBLANK
        jsr     SETUP
        lda     #(BKSCR<<4)|ENBLANK
        bcc     SHOP
        lda     #(BKSCR<<4)|ENREDO
        bne     SHOP
; A blank frame for a WRITE too big for an overscan (the HELLO): the screen is
; kept, only its picture's time is the link's.
SLK:    jsr     SBLANK
        lda     #(BKSCR<<4)|ENBLANK
SHOP:   sta     MRET
        lda     #ENWORK
        sta     MENT
        lda     #BKNET
        jmp     MGOTO

; SBLANK -- VSYNC, the vblank, then the picture's time with VBLANK still on.
SBLANK: lda     #BLVB
        jsr     SVSYNC
SBL1:   bit     TIMINT
        bpl     SBL1
        sta     WSYNC
        lda     #VITIM
        sta     TIM64T
        rts

; SRST -- the rest of a blank frame: the picture's time out, the overscan's
; hop, then the screen's frames (ENREDO: on with its set-up).
SRST:   bit     TIMINT
        bpl     SRST
        sta     WSYNC
        lda     #K36OS
        sta     TIM64T
        lda     #(BKSCR<<4)|ENFRAME
        ldx     MENT
        cpx     #ENBLANK
        beq     SRS1
        lda     #(BKSCR<<4)|ENRESUME
SRS1:   jmp     SOS2

; SVSYNC -- the overscan's end, VSYNC, then the vblank's timer: A ticks.
SVSYNC: bit     TIMINT
        bpl     SVSYNC
        sta     WSYNC
        ldx     #2
        stx     VSYNC
        sta     WSYNC
        sta     WSYNC
        sta     WSYNC
        ldx     #0
        stx     VSYNC
        ldx     #2
        stx     VBLANK
        sta     TIM64T
        inc     MFRAME
        rts

; ---------------------------------------------------------------- one frame
; VSYNC; the keyboard's rows, and the waiting room's, the settings' and the
; scorecard's, are composed in the vblank's hop to their banks, which hand
; back to SFV; the other screens' redraws are this bank's.
SFR:    lda     #K36VB
        jsr     SVSYNC
        lda     #(BKSCR<<4)|ENVB
        sta     MRET
        lda     #ENVB
        sta     MENT
        lda     MSCR
        ldx     #BKKEYS
        cmp     #SN_NAME
        beq     SFH
        ldx     #BKCARD
        cmp     #SN_WAIT
        beq     SFH
        cmp     #SN_SET
        beq     SFH
        cmp     #SN_CARD
        beq     SFH
        jsr     SVBL
        lda     #BKDEC          ; then what the decoder has time for
SFH0:   jmp     MGOTO
SFH:    txa
        bne     SFH0

; His VBLANK set-up, in the time the mark keeps: P1, then the missiles by
; parity (the frame counter's bit 0), then the motions every kernel line's
; HMOVE applies. Four lines.
SFV:
SF1:    bit     TIMINT
        bpl     SF1
        lda     #K36KP
        sta     TIM64T
        lda     #K36P1X
        ldx     #1
        jsr     KPOS
        lda     MFRAME
        and     #1
        asl     a
        asl     a               ; 0 or 4 (carry clear)
        adc     #K36MX
        tay
        inx
        jsr     KPOS            ; M0
        tya
        inx
        jsr     KPOS            ; M1
        sta     WSYNC
        sta     HMOVE
        lda     #$60            ; HMP0: LEFT74_14
        sta     HMP0
        lda     #$C0            ; HMM0, HMM1: LEFT74_4
        sta     HMM0
        sta     HMM1
        asl     a               ; HMP1: RIGHT_8
        sta     HMP1
SF2:    bit     TIMINT
        bpl     SF2
        sta     WSYNC
        lda     #0
        sta     VBLANK

; The picture. S is the kernel's: its PHA/PHP clear the missiles through it,
; and both frames' first push is ENAM1's. Nothing here returns through the
; stack: DLBACK starts it again, as a bank switch does.
        sta     WSYNC
        ldx     #ENAM1
        txs
        lda     MFRAME
        lsr     a
        lda     #K36BK0
        bcc     SF3
        lda     #K36BK0+K36NBK
SF3:    jmp     KGO             ; the kernel comes back at $17FD

; DLBACK -- the bottom edge, into the overscan, and its hop.
DLBACK: sta     WSYNC
        lda     #2
        sta     VBLANK
        lda     #K36OS
        sta     TIM64T
        lda     #0
        sta     COLUBK
        ldx     #$FF
        txs
SOS:    lda     #(BKSCR<<4)|ENFRAME
SOS2:   sta     MRET
        lda     #ENWORK
        sta     MENT
        lda     #BKPLAY
        jmp     MGOTO

; ---------------- KPOS: put object X (1 P1, 2 M0, 3 M1) at pixel A ----------------
; His Positioning. The divide loop must not cross a page, and the HMxx store
; must be the absolute,X form for its fifth cycle.
        IF      ((*+3)&$FF)>=$FC
        DS      4
        ENDIF
KPOS:   sec
        sta     WSYNC
KPOS1:  sbc     #15
        bcs     KPOS1
        IF      (KPOS1>>8)<>((KPOS1+3)>>8)
        ERROR   "KPOS's divide loop crosses a page"
        ENDIF
        eor     #7
        asl     a
        asl     a
        asl     a
        asl     a
        DB      $9D,HMP0,$00    ; sta HMP0,x, absolute
        sta     RESP0,x
        rts

; ---------------------------------------------------------------- set-up
; SETUP -- MSCR is the new screen: the kernel on and blank, our glyphs, its
; strip's and bar's colours, then its rows, as far as this frame goes. HUDD
; (the picture's rows due: free while a screen of words shows) is how far:
; a step of OPS, then the offset of the next row in the screen's list. Carry
; set: not done, the next frame goes on from there. The real cartridge takes
; milliseconds to turn the kernel on and its time over every row: all of it
; in one frame, or from the start again, was a black screen for ever.
SU_OFF  EQU     $FB             ; the kernel off,
SU_ON   EQU     $FC             ;   on; the glyphs, the strip, the bar; then 0
SETUP:  lda     #SBMINB
        sta     KMIN
        lda     #STEPMIN        ; the link idle, with time left for a step
        jsr     TXWAIT
        bcs     SU0
        jsr     DINIT
SUA:    ldx     HUDD            ; a step before the rows: one blit, from OPS
        cpx     #SU_OFF
        bcc     SU0A
        jsr     TLEFT
        cmp     #STEPMIN
        bcc     SU0S            ; (not enough time: carry set)
        lda     OPDL-SU_OFF,x
        sta     CBD
        lda     OPDH-SU_OFF,x
        sta     CBD+1
        lda     OPCNT-SU_OFF,x
        sta     CBC
        ldy     OPXF-SU_OFF,x
        lda     OPSL-SU_OFF,x
        pha
        lda     OPSH-SU_OFF,x
        tax
        pla
        jsr     SBLIT
        bcs     SU0
        inc     HUDD            ; (after the last: 0, the first row)
        lda     HUDD
        cmp     #SU_ON          ; on takes the cartridge longest: a frame of
        bne     SUA             ;   its own (carry set)
SU0S:   sec
SU0:    rts
SU0A:   ldx     MSCR
        lda     SCRL-1,x
        clc
        adc     HUDD
        sta     LSTP
        lda     SCRH-1,x
        adc     #0
        sta     LSTP+1
SU1:    ldy     #0
        lda     (LSTP),y        ; the row ($FF: no more)
        bmi     SU8
        pha
        jsr     TLEFT
        cmp     #STEPMIN
        pla
        bcc     SU9             ; (carry clear: not enough time is a failure)
        jsr     FNROWA
        iny
        lda     (LSTP),y        ; its column
        beq     SU2
        jsr     FNSPC
SU2:    iny
        lda     (LSTP),y        ; its ink (bit 7: a seat's)
        bpl     SU3
        and     #15
        tax
        lda     SEATTX,x
SU3:    sta     KINK
SU4:    iny
        lda     (LSTP),y
        beq     SU5
        sta     FNRSEL+FH_TCHR
        bne     SU4
SU5:    lda     KINK
        jsr     ENDROW          ; (keeps Y)
        bcs     SU0
        tya                     ; drawn: on after it (carry clear, and one more
        sec                     ;   for its 0)
        adc     HUDD
        sta     HUDD
        jmp     SU0A
SU8:    lda     #$FF            ; nothing drawn yet: the screen's own rows
        sta     MSHOW           ;   are all due
        sta     HB              ; (PLAY or WATCH: the row with the '>')
        lda     MSCR            ; the title: its tune, both voices from their
        cmp     #SN_TITLE       ;   first notes
        bne     SU8T
        lda     #MUS_TITLE
        sta     SNDT
        lda     #BAS_TITLE
        sta     LEVEL
        lda     #1
        sta     SNDC
        sta     SNAP
SU8T:
        lda     LFLAGS          ; the screen is ready for the names: ask for
        and     #LF_GOT         ;   the whole STATE again (what came before
        beq     SU8A            ;   it went to the last screen)
        lda     LF2
        ora     #LF2_STATE
        sta     LF2
SU8A:   clc
        rts
SU9:    sec
        rts

; DINIT -- the TIA set-up every frame of the kernel shares: three close
; copies of each player, no vertical delay, and PF0 as a black border down
; both edges -- over the left one, where the kernel's HMOVE on every line
; combs. The picture's kernel leaves its own registers set, so everything
; it touches is put back here.
DINIT:  lda     #0
        sta     VDELP0
        sta     VDELP1
        sta     GRP0
        sta     GRP1
        sta     PF1
        sta     PF2
        sta     COLUPF
        sta     COLUBK
        sta     ENAM0
        sta     ENAM1
        sta     ENABL
        sta     RESMP0
        sta     RESMP1
        sta     REFP0
        sta     REFP1
        sta     HMCLR
        lda     #$30
        sta     PF0
        lda     #$03
        sta     NUSIZ0
        sta     NUSIZ1
        lda     #$05            ; ball 1 clock, playfield in front, reflected
        sta     CTRLPF
        rts

; ---------------------------------------------------------------- the cart
; TLEFT -- A = the timer's ticks left; 0 once it has run out. The latch is
; tested first: INTIM read after the underflow clears it.
TLEFT:  bit     TIMINT
        bmi     TL0
        lda     INTIM
        cmp     #$F0            ; underflowed between the BIT and the read:
        bcc     TL9             ;   put the latch back
        lda     #1
        sta     TIM64T
TL0:    lda     #0
TL9:    rts

; ENDROW -- render the row being composed in ink A (0: as it was), then wait
; for the cartridge to take it (FNBTXG's bit 7 flips): it has one row
; buffer. Carry clear: taken.
ENDROW: ldx     FNBTXG
        stx     MTMP
        sta     FNRSEL+FH_TEND
ER1:    lda     FNBTXG
        eor     MTMP
        bmi     ER8
        jsr     TLEFT
        cmp     KMIN
        bcs     ER1
        sec                     ; not in time
        rts
ER8:    clc
        rts

; SBLIT -- one blit: A = source low, X = source high, Y = the transform,
; CBD/CBD+1 the destination, CBC the count (FBLIT's); then wait for it to
; land (FNBGEN moves: one slot, no queue) while the timer has more than KMIN
; ticks. Carry clear: it landed.
SBLIT:  sta     FNRSEL+FH_BSL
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
SB1:    lda     FNBGEN
        cmp     MTMP
        bne     SB8
        jsr     TLEFT
        cmp     KMIN
        bcs     SB1
        sec                     ; not in time
        rts
SB8:    clc
        rts

; SCELL -- character A at row X, column Y.
SCELL:  pha
        tya
        clc
        adc     T36L,x
        sta     CBD
        lda     T36H,x
        adc     #0
        sta     CBD+1
        lda     #0
        sta     CBC
        pla
        ldx     #0
        ldy     #FB_TCELL
        jmp     SBLIT

; ---------------------------------------------------------------- the vblank
; SVBL -- the screen's own redraws, while no transaction is out (a cell sent
; then would wait in the cartridge's one slot). Each does a little and marks
; what it finished, so one the time ran out on is done again next frame.
SVBL:   lda     #SBMINV
        sta     KMIN
        lda     FNACKS
        cmp     FNSEQ
        bne     SV9
        lda     MSCR
        cmp     #SN_ROOMS
        beq     RVBL
        cmp     #SN_CONN
        beq     CVBL
        cmp     #SN_ASK
        bne     SV8
        jmp     AVBL
SV8:    cmp     #SN_MSG
        bne     SV9
        jmp     MVBL
SV9:    rts

; RVBL -- the room list: '>' (the cartridge's bar) on the cursor's row.
; MSHOW: the row it is drawn on ($FF: none).
RVBL:   lda     MSEL
        cmp     MSHOW
        beq     SV9
        lda     MSHOW
        cmp     #ROOMMAX
        bcs     RV1
        adc     #ROOMR0         ; (carry clear) off the old row first
        tax
        ldy     #0
        lda     #' '
        jsr     SCELL
        bcs     SV9
        lda     #$FF
        sta     MSHOW
RV1:    lda     MSEL
        cmp     #ROOMMAX
        bcs     SV9
        adc     #ROOMR0
        tax
        ldy     #0
        lda     #'>'
        jsr     SCELL
        bcs     SV9
        lda     MSEL
        sta     MSHOW
        rts

; CVBL -- joining: the room's id, a letter a frame (MSHOW: $FF, then the
; letters done).
CVBL:   ldx     MSHOW
        cpx     #$FF
        bne     CV1
        ldx     #0
        stx     MSHOW
CV1:    cpx     #ROOM_LEN
        bcs     SV9
        lda     ROOMP,x
        beq     CV9
        pha
        txa
        clc
        adc     #CONNC
        tay
        ldx     #CONNR
        pla
        jsr     SCELL
        bcs     SV9
        inc     MSHOW
        rts
CV9:    lda     #ROOM_LEN
        sta     MSHOW
        rts

; MVBL -- a message: its two rows (MSEL: which; MSHOW: $FF both due, 1 the
; second, 0 none).
MVBL:   lda     MSHOW
        beq     SV9
        jsr     TLEFT
        cmp     #ROWMIN
        bcc     SV9
        lda     MSEL
        asl     a
        tax
        lda     MSHOW
        cmp     #$FF
        beq     MV1
        inx
MV1:    lda     MSGTL,x
        sta     LSTP
        lda     MSGTH,x
        sta     LSTP+1
        lda     #MSGR1
        ldx     MSHOW
        cpx     #$FF
        beq     MV2
        lda     #MSGR2
MV2:    jsr     FNROWA
        ldy     #0
        lda     (LSTP),y        ; its column
        jsr     FNSPC
        ldy     #1
MV3:    lda     (LSTP),y
        beq     MV4
        sta     FNRSEL+FH_TCHR
        iny
        bne     MV3
MV4:    lda     #C_TEXT
        jsr     ENDROW
        bcs     MV9
        ldx     #0
        lda     MSHOW
        cmp     #$FF
        bne     MV5
        inx
MV5:    stx     MSHOW
MV9:    rts

; AVBL -- PLAY or WATCH: '>' on the choice (HB: the one it is on, $FF
; none), then the room's id as when joining.
AVBL:   lda     MSEL
        cmp     HB
        bne     AV1
        jmp     CVBL
AV1:    eor     #1
        clc
        adc     #ASKR
        tax
        ldy     #0
        lda     #' '
        jsr     SCELL
        bcs     AV9
        lda     MSEL
        clc
        adc     #ASKR
        tax
        ldy     #0
        lda     #'>'
        jsr     SCELL
        bcs     AV9
        lda     MSEL
        sta     HB
AV9:    rts

        INCLUDE "blit.inc"

DSTART:
; SETUP's steps: off and on again (on starts it blank, whatever screen or
; console RESET came before), no band; the client's glyphs, from the boot
; bank (the eight arrows, the scorecard's thin 1); the title's strip; the
; bar, the cursor's (our seat's in the room)
OPSL:   DB      0,1,ARROWS&$FF,0,0
OPSH:   DB      $FF,$FF,ARROWS>>8,0,0
OPXF:   DB      FB_K36,FB_K36,FB_K36GL,FB_K36BG,FB_K36BG
OPDL:   DB      0,0,ARROW0,0,K36BAR
OPDH:   DB      0,0,BKBOOT,0,0
OPCNT:  DB      0,0,NGLYPHS,C_STRIP,C_BAR
T36L:   DB      0,36,72,108,144,180,216,252,288&$FF,324&$FF,360&$FF,396&$FF,432&$FF,468&$FF
T36H:   DB      0,0,0,0,0,0,0,0,1,1,1,1,1,1
        INCLUDE "scrtab.inc"
        INCLUDE "scr.inc"
        IF      (R_NAME-R_TITLE > SU_OFF) || (R_SET-R_WAIT > SU_OFF)
        ERROR   "a screen's list reaches SETUP's steps"
        ENDIF

; the kernel's way back into this bank: its last bank selects this one back
; from $17FA, so the next fetch is $17FD of this bank
        IF      * > K36BACK
        ERROR   "the bank runs into $17FD, where the kernel comes back"
        ENDIF
        ORG     K36BACK
        jmp     DLBACK
        END
