; dcore.inc -- the frame decoder's core, in each of the two banks that
; decode (dec.asm: the state, the rooms, the courses; scn.asm: the scene,
; the script). A hop steps it while the reply has bytes and the timer has
; DMIN ticks left, then hands the frame home (MRET).
;
; A frame is COBS(type, payload, sum1, sum2) then 0. The decoder keeps its
; place across hops and across READs (a frame split by TCP is common): the
; COBS block's count (DCNTP), the sums, and the two newest bytes HELD BACK
; (DH1/DH2) -- a frame's last two are its sums, so a byte is acted on only
; once two newer ones have come. Its type says which bank goes on with it
; (DOWNER): the other hands it over.
;
; The including bank gives: DMYBANK (its number); DUMINT and DUMINH; DPRE (a macro: work due
; before the next byte; it may `jmp DC1`); EMITB (a payload byte: A, its
; index in Y, from 1); FGOODB, FBADB (a frame ended, its sums right or
; wrong: A = its type).
; DUMINT, DUMINH: the ticks a step may take with the trip home, on a screen
; of words (a step may write cells) and on the hole.
DOWNER  EQU     DX3             ; the bank the frame in hand is for
SETUPT  EQU     16              ; ticks the picture's set-up takes after its vblank's hops

DENTRY: ldx     #DUMINT
        lda     MSCR
        and     #$10
        beq     DE1
        ldx     #DUMINH
        lda     MENT            ; the hole's vblank: the picture's set-up is
        cmp     #ENVB           ;   still to come
        bne     DE1
        lda     HFLAGS
        and     #HF_LOAD
        bne     DE1
        ldx     #DUMINH+SETUPT
DE1:    stx     DMIN
DC1:    lda     DOWNER          ; the other bank's frame: over to it
        IF      DMYBANK = BKSCN
        cmp     #BKSCN
        beq     DC2
        lda     #BKDEC
        jmp     MGOTO
        ELSE
        cmp     #BKSCN          ; (anything else is this bank's)
        bne     DC2
        jmp     MGOTO
        ENDIF
DC2:    bit     TIMINT          ; (the latch first: INTIM past zero clears it)
        bmi     DC9
        lda     INTIM
        cmp     DMIN
        bcc     DC9
        DPRE
        lda     RLEFT
        beq     DC9
        jsr     STEP
        jmp     DC1
DC9:    lda     MRET            ; home: MRET = bank << 4 | entry
        and     #$0F
        sta     MENT
        lda     MRET
        lsr     a
        lsr     a
        lsr     a
        lsr     a
        jmp     MGOTO

; STEP -- one reply byte: a code, or a block's data byte.
STEP:   ldy     RPOS
        lda     FNRPLY,y
        inc     RPOS
        dec     RLEFT
        inc     LCRED
        ldx     DST
        bne     ST2
; a frame starts: its first code
        tax
        beq     ST9             ; (a stray 0: frames start after it)
        dex
        stx     DCNTP
        lda     #0
        sta     DS1P
        sta     DS2P
        sta     DHB
        sta     DHN
        lda     #1
        sta     DST
ST9:    rts
ST2:    ldx     DCNTP
        bne     ST5
; a block ended: the next code, or the frame's end
        tax
        bne     ST3
        jmp     FEND
ST3:    dex
        stx     DCNTP
        lda     #0              ; the block before had an implied 0 (a frame
        beq     FEED            ;   is too short for a 254-byte block)
ST5:    dec     DCNTP
        IFDEF   DCATSKIP
        ldx     DTYP            ; a catalog frame past its type: the rest of
        cpx     #CS_CATALOG     ;   the block at once (it is in the ROM)
        bne     FEED
        ldx     DHN
        beq     FEED
        lda     DCNTP
        cmp     RLEFT
        bcc     ST6
        lda     RLEFT
ST6:    sta     MTMP
        clc
        adc     RPOS
        sta     RPOS
        lda     RLEFT
        sec
        sbc     MTMP
        sta     RLEFT
        lda     DCNTP
        sec
        sbc     MTMP
        sta     DCNTP
        lda     LCRED
        clc
        adc     MTMP
        sta     LCRED
        rts
        ENDIF
; FEED -- a decoded byte A into the hold-back; the oldest one out.
FEED:   ldx     DHB
        cpx     #2
        bcs     FD2
        sta     DH1,x
        inc     DHB
        rts
FD2:    tax
        lda     DH1
        ldy     DH2
        sty     DH1
        stx     DH2
; the frame's next byte (in order): summed, then to its handler
        tax
        clc
        adc     DS1P
        adc     #0
        sta     DS1P
        adc     DS2P
        adc     #0
        sta     DS2P
        txa
        ldy     DHN
        bne     EM1
        sta     DTYP            ; its type: whose it is
        inc     DHN
        ldx     #BKDEC
        cmp     #CS_SCENE
        beq     EM0
        cmp     #CS_SCRIPT
        bne     EM0A
EM0:    ldx     #BKSCN
EM0A:   stx     DOWNER
        lda     #0
        sta     DQLEN
        sta     DX0
        sta     DX1
        sta     DX2
        rts
EM1:    cpy     #255
        beq     EM2
        inc     DHN
EM2:    jmp     EMITB

; FEND -- the frame's 0: the held bytes are its sums.
FEND:   lda     #0
        sta     DST
        ldx     #BKDEC          ; (between frames the state's bank has it)
        stx     DOWNER
        lda     DHB
        cmp     #2
        bcc     FE9             ; too short: nothing was acted on
        lda     DHN
        beq     FE9
        lda     DTYP
        cmp     #CS_CATALOG
        beq     FE9             ; (skipped, not summed)
        lda     DS1P            ; end-around carry leaves 255 for 0
        cmp     #$FF
        bne     FE1
        lda     #0
FE1:    cmp     DH1
        bne     FE8
        lda     DS2P
        cmp     #$FF
        bne     FE2
        lda     #0
FE2:    cmp     DH2
        bne     FE8
        lda     DTYP
        jmp     FGOODB
FE8:    lda     DTYP
        jmp     FBADB
FE9:    rts
