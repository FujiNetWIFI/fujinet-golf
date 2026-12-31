; net.asm -- bank 4: the link to golfd. FujiBarrage's link engine
; (FujiBlast's before it: its rules were paid for there), with golf's
; frames.
;
; A display bank's overscan hops here once a frame, and is sent on to the
; decoder. One hop does ONE thing: completes the transaction in flight (and
; posts the next), or nothing while the reply is still being decoded.
;
;   * Every transaction repaints the reply window: a READ's bytes are all
;     decoded before the next transaction is posted.
;   * SEQ is the cart's ACKSEQ + 1 (FNLNCH), never a RAM counter.
;   * No mailbox store while a transaction is out: Stella drops register
;     commits and TX bytes then, and the real cart runs a blit only after it.
;   * LF_HOLD: while a shot's script plays, or the gauge is up, nothing is
;     posted: every frame's blits and rows are then free to go (the server
;     sends little meanwhile, and its window holds it).
;   * CAP_EXACT: LCRED counts every byte the stream delivers, so the
;     server keeps its own count across an R or a D.
        CPU     6502
        INCLUDE "vcs.inc"
        INCLUDE "fujinet.inc"
        INCLUDE "gdefs.inc"
        INCLUDE "tail.inc"
        INCLUDE "proto.inc"
        INCLUDE "gen.equ"

RDMAX   EQU     255             ; a READ takes at most this (RLEFT is a byte)
TXPING  EQU     150             ; keepalive: 2-frame units (300 frames)
CREDIT  EQU     48
LTMOMAX EQU     240
WGATE   EQU     11              ; ticks a WRITE post needs besides a tick a byte
HELLOX  EQU     64              ; and a HELLO besides
WDEFER  EQU     8               ; frames one may wait (the HELLO never fits)
LKMIN   EQU     11              ; ticks a hop needs: its look at what there is to
                                ;   say (four), an answer taken and a STATUS or a
                                ;   READ posted, the trip home
NDMIN   EQU     9               ; the least the decode bank steps with (its DUMINH)
QUIETAT EQU     15              ; 4-frame units of silence: say so (a second)
DEADAT  EQU     225             ;   and the link is gone (15 seconds)

        ORG     $1000
NENTRY: jsr     LINK
        bit     TIMINT          ; on to the decode bank, which hands back;
        bmi     NHOME           ;   with no time for a step of its, home
        lda     INTIM           ;   from here (a row of words leaves little)
        cmp     #NDMIN
        bcc     NHOME
        lda     #ENWORK
        sta     MENT
        lda     #BKDEC
        jmp     MGOTO
NHOME:  lda     MRET            ; MRET = bank << 4 | entry
        and     #$0F
        sta     MENT
        lda     MRET
        lsr     a
        lsr     a
        lsr     a
        lsr     a
        jmp     MGOTO

; ---------------------------------------------------------------------------
; LINK -- one hop.
LINK:   bit     TIMINT          ; (little left on the timer: next frame)
        bmi     LKOUT
        lda     INTIM
        cmp     #LKMIN
        bcc     LKOUT
        lda     LREQ
        cmp     #$FF            ; held: no name or room chosen yet
        bne     LK00
LKOUT:  rts
LK00:   lda     LFLAGS
        and     #LF_LOST
        beq     LK0
        rts
LK0:    lda     LREQ
        bne     LKFLY
        jmp     LKIDLE
; ---- a transaction is out ----
LKFLY:  lda     FNACKS
        cmp     FNSEQ
        beq     LKDONE
        lda     LREQ            ; (opening the connection takes the FujiNet a
        cmp     #LQ_OPEN        ;   name and a far server: sixteen seconds
        bne     LKF1            ;   for it, four for the others)
        lda     MFRAME
        and     #3
        bne     LKRET
LKF1:   inc     LTMO
        lda     LTMO
        cmp     #LTMOMAX
        bcc     LKRET
LKFAIL: lda     LFLAGS
        ora     #LF_LOST
        sta     LFLAGS
        lda     #LQ_NONE
        sta     LREQ
LKRET:  rts
LKDONE: lda     FNERR
        bne     LKFAIL
        jsr     FNACK
        bne     LKFAIL
        sta     LTMO            ; (A = 0) idle: it counts a WRITE's waits now
        ldx     LREQ
        lda     #LQ_NONE
        sta     LREQ
        cpx     #LQ_OPEN
        bne     LKD1
        lda     LFLAGS          ; connected: say HELLO (or, choosing a room, ask
        ora     #LF_CONN        ;   for the list of them)
        ldx     MSCR
        cpx     #SN_ASK         ; (PLAY or WATCH not said yet: its HELLO
        beq     LKD0B           ;   waits)
        cpx     #SN_ROOMS
        bne     LKD0A
        ora     #LF_LIST
        bne     LKD0B
LKD0A:  ora     #LF_HELLO
LKD0B:  sta     LFLAGS
        jmp     LKIDLE
LKD1:   cpx     #LQ_STAT
        bne     LKD2
        lda     FNRPLY+NSDEVST  ; 1 = SUCCESS: anything else the socket is gone
        cmp     #1
        bne     LKFAIL
        lda     FNRPLY+NSAVHI
        bne     LKD1A
        lda     FNRPLY+NSAVLO
        beq     LKD1Z
        cmp     #RDMAX
        bcc     LKD1B
LKD1A:  lda     #RDMAX
LKD1B:  sta     KT0             ; READ this many
        jsr     HELD
        bcs     LKD1C
        jmp     POSTREAD
LKD1C:  lda     #0              ; (a screen is being set up: they wait, and a
        sta     LPOLL           ;   STATUS asks again after it)
        rts
LKD1Z:  lda     #2              ; nothing waiting: look again in 2 frames
        sta     LPOLL
        jmp     LKIDLE
LKD2:   cpx     #LQ_READ
        bne     LKIDLE          ; a WRITE: done
        lda     FNRXHI          ; the bytes the READ returned (we asked for
        bne     LKD2B           ;   255 at most: a high byte would be odd)
        lda     FNRXLO
        bne     LKD2A
LKD2B:  lda     #RDMAX
LKD2A:  sta     RLEFT
        lda     #0
        sta     RPOS
        sta     LQUIET          ; heard
        lda     #1              ; ask again soon: there may be more
        sta     LPOLL
        rts

; ---- idle: decode what is left, else post the next transaction ----
LKIDLE: lda     RLEFT           ; a reply is still being decoded: post nothing
        beq     LKPOST          ;   until it is whole
        rts
LKPOST: jsr     HELD            ; a screen is being set up: nothing new
        bcc     LKPS0
        rts
LKPS0:  lda     LFLAGS
        and     #LF_HOLD        ; a script plays, the gauge is up: nothing now
        beq     LKPST1
        rts
LKPST1: inc     LPING           ; the keepalive clock: 2-frame units
        lda     MFRAME
        lsr     a
        bcc     LKP0
        dec     LPING
        lsr     a               ; the silence: 4-frame units
        bcc     LKP0
        lda     LFLAGS
        and     #LF_GOT
        beq     LKP0
        inc     LQUIET
        lda     LQUIET
        cmp     #QUIETAT
        bne     LKQ1
        lda     LF2
        ora     #LF2_QUIET
        sta     LF2
LKQ1:   lda     LQUIET
        cmp     #DEADAT
        bcc     LKP0
        jmp     LKFAIL
LKP0:   lda     LFLAGS
        and     #LF_CONN
        bne     LKP1
        jmp     POSTOPEN        ; (first time only)
LKP1:   jsr     WANTW           ; anything to say? Z clear: yes
        beq     LKP2
LKPC:   lda     KT2             ; its cost: a tick a byte and WGATE (the
        clc                     ;   HELLO's generator more)
        adc     #WGATE
        sta     MTMP
        lda     KT3
        and     #WM_H
        beq     LKPC0
        lda     MTMP
        adc     #HELLOX         ; (carry clear: the sum above is small)
        sta     MTMP
LKPC0:  bit     TIMINT          ; (the latch before INTIM)
        bmi     LKPD
        lda     INTIM
        cmp     MTMP
        bcs     LKPW
        lda     #WM_C           ; too big for what is left: the credit waits
        ldx     #6
        jsr     WDROP
        beq     LKPC
        lda     LTMO            ; (idle: it counts the frames a WRITE waited)
        cmp     #WDEFER
        bcc     LKPD
        lda     MRET            ; (from a frame's overscan only: a new screen
        and     #$0F            ;   or a blank frame's own hop must come back
        cmp     #ENFRAME        ;   as it was)
        bne     LKPD
        lda     MRET            ; waited long enough (the HELLO never fits an
        and     #$F0            ;   overscan): a blank picture gives it the
        ora     #ENLINK         ;   picture's time
        sta     MRET
        rts
LKPD:   inc     LTMO            ; not in this overscan: next frame
        rts
; HELD -- carry set: the screens bank is setting a screen up (MRET names one
; of its blank frames next). The cartridge holds rows and blits while a
; transaction is out, so nothing is posted until the screen is there; the
; transaction that is out ends, the decoder decodes.
HELD:   lda     MRET
        cmp     #(BKSCR<<4)|ENENTER
        beq     HD8
        cmp     #(BKSCR<<4)|ENRESUME
        beq     HD8
        cmp     #(BKSCR<<4)|ENREDO
        beq     HD8
        clc
HD8:    rts                     ; (equal: carry set)
; WDROP -- take frame A (X bytes) out of the WRITE if it has others too.
; Z set: dropped.
WDROP:  stx     MTMP
        tax
        and     KT3
        beq     WD9             ; not in it
        cmp     KT3
        beq     WD9             ; all of it: keep (Z clear below)
        txa
        eor     KT3
        sta     KT3
        lda     KT2
        sec
        sbc     MTMP
        sta     KT2
        lda     #0
        rts
WD9:    lda     #1
        rts
LKPW:   jmp     POSTWRITE
LKP2:   lda     LPOLL
        beq     LKP3
        dec     LPOLL
        rts
LKP3:   jmp     POSTSTAT

; ---------------------------------------------------------------------------
; POSTOPEN -- N: OPEN "N:TCP://host:port/" (the host is in PB_HOST).
POSTOPEN:
        lda     #NETDEV
        sta     FNDEV
        lda     #NCOPEN
        sta     FNCMD
        lda     #2
        sta     FNNPR
        jsr     FNBEG
        lda     #NMRDWR
        jsr     FNPB
        lda     #NTRNONE
        jsr     FNPB
        ldx     #0
PO1:    lda     OPENPFX,x
        beq     PO2
        sta     FNTX
        inx
        bne     PO1
PO2:    lda     #PB_HOST
        sta     FNRSEL+FH_PATHO
        lda     #FP_TXRAW
        sta     FNRSEL+FH_PATHO
        lda     #LQ_OPEN
        jmp     LAUNCH

OPENPFX: DB     "N:TCP://",0

; LAUNCH -- A = the request kind: commit the transaction set up in the TX.
LAUNCH: sta     LREQ
        lda     #0
        sta     LTMO
        jmp     FNLNCH

; POSTSTAT -- N: STATUS.
POSTSTAT:
        lda     #NETDEV
        sta     FNDEV
        lda     #NCSTAT
        sta     FNCMD
        lda     #2
        sta     FNNPR
        jsr     FNBEG
        lda     #0
        jsr     FNPB
        lda     #0
        jsr     FNPB
        lda     #LQ_STAT
        jmp     LAUNCH

; POSTREAD -- N: READ KT0 bytes.
POSTREAD:
        lda     #NETDEV
        sta     FNDEV
        lda     #NCREAD
        sta     FNCMD
        lda     #1
        sta     FNNPR
        jsr     FNBEG
        lda     KT0
        ldx     #0
        jsr     FNPW
        lda     #LQ_READ
        jmp     LAUNCH

; ---------------------------------------------------------------------------
; WANTW -- Z clear if there is a frame to send: the choice in KT3 (WM_*),
; the encoded size (a frame's raw size + 4) in KT2.
WM_H    EQU     $01
WM_R    EQU     $02
WM_T    EQU     $04
WM_B    EQU     $08
WM_C    EQU     $10
WM_A    EQU     $20
WM_D    EQU     $40
WM_P    EQU     $80             ; a ping, or the course list's question

WANTW:  lda     #0
        sta     KT3
        sta     KT2
        lda     LFLAGS          ; connected but no state yet: the HELLO may have
        and     #LF_GOT|LF_LOST ;   been lost, so say it again every 64 frames
        bne     WW0
        lda     MSCR
        cmp     #SN_CONN
        bne     WW0
        lda     LPING
        cmp     #32
        bcc     WW0
        lda     LFLAGS
        ora     #LF_HELLO
        sta     LFLAGS
WW0:    lda     LFLAGS
        and     #LF_HELLO
        beq     WW1
        lda     #WM_H
        ldx     #HELLO_LEN_TXT+1+4
        jsr     WADD
WW1:    lda     LFLAGS
        and     #LF_RESYNC
        bne     WW1A
        lda     LF2
        and     #LF2_STATE
        beq     WW2
WW1A:   lda     #WM_R
        ldx     #5+4
        jsr     WADD
WW2:    lda     LFLAGS
        and     #LF_LIST
        beq     WW3
        lda     #WM_T
        ldx     #2+4
        jsr     WADD
WW3:    lda     LFLAGS
        and     #LF_BYE
        beq     WW4
        lda     #WM_B
        ldx     #1+4
        jsr     WADD
WW4:    lda     LF2             ; a credit: 48 bytes taken, or a second's silence
        and     #LF2_QUIET
        bne     WW4A
        lda     LCRED
        sec
        sbc     LCRSNT
        cmp     #CREDIT
        bcc     WW5
WW4A:   lda     #WM_C
        ldx     #3+4
        jsr     WADD
WW5:    lda     LACT
        beq     WW6
        ldx     #9+4            ; (ACTRAW's lengths: the swing's, the others')
        cmp     #ACT_SWING
        beq     WW5A
        ldx     #5+4
WW5A:   lda     #WM_A
        jsr     WADD
WW6:    lda     LF2
        and     #LF2_DONE
        beq     WW7
        lda     #WM_D
        ldx     #4+4+1          ; (and a 0 before it: the stream's resync)
        jsr     WADD
WW7:    lda     LF2             ; the course list's question, when nothing
        and     #LF2_CRS        ;   else goes
        beq     WW7A
        lda     KT3
        bne     WW8
        lda     #WM_P
        ldx     #3+4
        jsr     WADD
        bne     WW8
WW7A:   lda     KT3             ; a keepalive if nothing else is going and
        bne     WW8             ;   the link has been quiet
        lda     LPING
        cmp     #TXPING
        bcc     WW8
        lda     #WM_P
        ldx     #1+4
        jsr     WADD
WW8:    lda     KT3
        rts
WADD:   ora     KT3
        sta     KT3
        txa
        clc
        adc     KT2
        sta     KT2
        rts

; POSTWRITE -- N: WRITE the frames WANTW chose (KT3), total KT2 bytes.
POSTWRITE:
        lda     #NETDEV
        sta     FNDEV
        lda     #NCWRITE
        sta     FNCMD
        lda     #1
        sta     FNNPR
        jsr     FNBEG
        lda     KT2
        ldx     #0
        jsr     FNPW
        lda     KT3
        and     #WM_H
        beq     PW1
        jsr     ENCH            ; the HELLO, from its generator
        lda     LFLAGS
        and     #(~LF_HELLO)&$FF
        sta     LFLAGS
PW1:    lda     KT3
        and     #WM_R
        beq     PW2
        lda     #SC_RESYNC      ; R: taken, cat16 (the catalog is in the ROM:
        sta     RAW             ;   all of it), flags
        lda     LCRED
        sta     RAW+1
        sta     LCRSNT
        lda     #CATLEN&$FF
        sta     RAW+2
        lda     #CATLEN>>8
        sta     RAW+3
        ldy     #0              ; everything, if a frame was lost
        lda     LFLAGS
        and     #LF_RESYNC
        bne     PW1A
        ldy     #RESYNC_STATE
PW1A:   sty     RAW+4
        ldx     #5
        jsr     ENCODE
        lda     LFLAGS
        and     #(~LF_RESYNC)&$FF
        sta     LFLAGS
        lda     LF2
        and     #(~LF2_STATE)&$FF
        sta     LF2
PW2:    lda     KT3
        and     #WM_T
        beq     PW3
        lda     #SC_ROOMS
        sta     RAW
        lda     #DEVROOMS       ; (the rig lists the dev rooms too)
        sta     RAW+1
        ldx     #2
        jsr     ENCODE
        lda     LFLAGS
        and     #(~LF_LIST)&$FF
        sta     LFLAGS
PW3:    lda     KT3
        and     #WM_B
        beq     PW4
        lda     #SC_BYE
        sta     RAW
        ldx     #1
        jsr     ENCODE
        lda     LFLAGS
        and     #(~LF_BYE)&$FF
        sta     LFLAGS
PW4:    lda     KT3
        and     #WM_C
        beq     PW5
        lda     #SC_CREDIT
        sta     RAW
        lda     LCRED
        sta     RAW+1
        sta     LCRSNT
        ldy     #0
        lda     LF2
        and     #LF2_QUIET
        beq     PW4A
        eor     LF2
        sta     LF2
        ldy     #CREDIT_QUIET
PW4A:   sty     RAW+2
        ldx     #3
        jsr     ENCODE
PW5:    lda     KT3
        and     #WM_A
        beq     PW6
        jsr     ACTRAW          ; the action into RAW, X its length
        jsr     ENCODE
        lda     #0
        sta     LACT
PW6:    lda     KT3
        and     #WM_D
        beq     PW7
        lda     #0              ; (a 0: whatever the stream had, a frame starts)
        sta     FNTX
        lda     #SC_DONE
        sta     RAW
        lda     DSID
        sta     RAW+1
        lda     DSEG
        sta     RAW+2
        lda     LCRED
        sta     RAW+3
        sta     LCRSNT
        ldx     #4
        jsr     ENCODE
        lda     LF2
        and     #(~LF2_DONE)&$FF
        sta     LF2
PW7:    lda     KT3
        and     #WM_P
        beq     PW8
        lda     LF2
        and     #LF2_CRS
        beq     PW7A
        eor     LF2
        sta     LF2
        lda     #SC_COURSES     ; L: the list from the index wanted
        sta     RAW
        lda     LIDXL
        sta     RAW+1
        lda     LIDXH
        sta     RAW+2
        ldx     #3
        bne     PW7B
PW7A:   lda     #SC_PING
        sta     RAW
        ldx     #1
PW7B:   jsr     ENCODE
PW8:    lda     #0              ; anything sent counts as being heard
        sta     LPING
        lda     #LQ_WRITE
        jmp     LAUNCH

; ACTRAW -- the queued action into RAW (A, seq, act, args), X = its length.
ACTRAW: lda     #SC_ACT
        sta     RAW
        ldx     LASEQ           ; the seq: one more than the last, never 0
        inx
        bne     AR1
        inx
AR1:    stx     LASEQ
        stx     RAW+1
        lda     LACT
        sta     RAW+2
        cmp     #ACT_SWING      ; club, x16, power, snap, sv
        bne     AR2
        lda     CLUB
        sta     RAW+3
        lda     AIM
        sta     RAW+4
        lda     #0
        sta     RAW+5
        lda     LEVEL
        sta     RAW+6
        lda     SNAP
        sta     RAW+7
        lda     VSV
        sta     RAW+8
        ldx     #9
        rts
AR2:    lda     LARG            ; the others: two bytes at most (those that
        sta     RAW+3           ;   take fewer are sent them all the same)
        lda     LARG2
        sta     RAW+4
        ldx     #5
        rts

; ---------------------------------------------------------------------------
; ENCODE -- the frame in RAW[0..X-1]: append the Fletcher sums, COBS-encode,
; terminate with a zero, into the TX. (FujiBlast's.)
ENCODE: stx     KT0             ; n
        lda     #0
        sta     KT1             ; s1
        sta     KT2             ; s2
        ldy     #0
EN1:    lda     RAW,y
        clc
        adc     KT1
        bcs     EN1S
        cmp     #255
        bcc     EN1A
EN1S:   sbc     #255            ; carry is set on both paths here
EN1A:   sta     KT1
        clc
        adc     KT2
        bcs     EN2S
        cmp     #255
        bcc     EN2A
EN2S:   sbc     #255
EN2A:   sta     KT2
        iny
        cpy     KT0
        bne     EN1
        lda     KT1
        sta     RAW,y
        iny
        lda     KT2
        sta     RAW,y
        iny
        sty     KT0             ; m = n + 2: the encoded length
        ldy     #0
EC1:    sty     KT1             ; the block's start
        ldx     #0              ; its length
EC2:    cpy     KT0
        beq     EC3             ; end of data
        lda     RAW,y
        beq     EC3             ; a zero ends the block
        iny
        inx
        bne     EC2
EC3:    inx
        stx     FNTX            ; the code
        sty     MTMP            ; the block's end
        ldx     KT1
EC4:    cpx     MTMP
        beq     EC5
        lda     RAW,x
        sta     FNTX
        inx
        bne     EC4
EC5:    ldy     MTMP
        cpy     KT0
        beq     ECEND           ; the data ended here, not on a zero
        iny                     ; step over the zero
        jmp     EC1
ECEND:  lda     #0
        sta     FNTX
        rts

; ENCH -- the HELLO, from HGET (it does not fit in RAW): the sums, then COBS
; in two looks a block (scan to its zero, then emit it).
ENCH:   lda     #0
        sta     KT1
        sta     KT2
        tax
EH1:    jsr     HGET
        clc
        adc     KT1
        bcs     EH1S
        cmp     #255
        bcc     EH1A
EH1S:   sbc     #255
EH1A:   sta     KT1
        clc
        adc     KT2
        bcs     EH2S
        cmp     #255
        bcc     EH2A
EH2S:   sbc     #255
EH2A:   sta     KT2
        inx
        cpx     #HELLO_LEN_TXT+1
        bne     EH1
        ldx     #0              ; X = pos
EH3:    stx     KT0             ; the block's start
EH4:    cpx     #HELLO_LEN_TXT+3
        beq     EH5
        jsr     HGET
        beq     EH5
        inx
        bne     EH4
EH5:    stx     MTMP            ; its end
        txa
        sec
        sbc     KT0
        clc
        adc     #1
        sta     FNTX            ; the code
        ldx     KT0
EH6:    cpx     MTMP
        beq     EH7
        jsr     HGET
        sta     FNTX
        inx
        bne     EH6
EH7:    cpx     #HELLO_LEN_TXT+3
        beq     EH8
        inx                     ; step over the zero
        jmp     EH3
EH8:    lda     #0
        sta     FNTX
        rts
; HGET -- A = byte X of the raw HELLO frame (type, payload, sums). X kept.
HGET:   cpx     #3
        bcs     HG1
        cpx     #2              ; the flags: 1 watch only
        bne     HG0
        lda     WCH
        rts
HG0:    lda     HHEAD,x
        rts
HG1:    cpx     #11
        bcs     HG2
        lda     ROOMP-3,x
        rts
HG2:    cpx     #19
        bcs     HG3
        lda     NAMEP-11,x
        rts
HG3:    cpx     #HELLO_LEN_TXT+1
        bcs     HG4
        lda     HTAIL-19,x
        rts
HG4:    bne     HG5
        lda     KT1
        rts
HG5:    lda     KT2
        rts

DSTART:
HHEAD:  DB      SC_HELLO,PROTO_VERSION
; width16, height, the pixel's shape, hz, the family and its three numbers
; (two inks a row, on any row, eighty times), no foreground classes, the
; script buffer, the capabilities, the platform, two bytes we do not use,
; the letters of our row of words
HTAIL:  DB      40,0,80,218,HZ
        DB      FAM_LINE,2,1,80,0,0,SCRLEN&$FF,SCRLEN>>8,CAP_EXACT|CAP_PLAIN,PLAT_ATARI2600
        DB      0,0,TEXTN
        IF      (*-HTAIL)+19 <> HELLO_LEN_TXT+1
        ERROR   "the HELLO is not HELLO_LEN_TXT bytes"
        ENDIF
        END
