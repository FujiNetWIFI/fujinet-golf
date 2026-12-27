; boot.asm -- bank 0: cold start. Checks the cartridge, closes a socket a
; RESET left open, empties the path buffers, zeroes the client's bytes in
; the planes, reads the lobby's appkeys (the name: key 0; the server and
; room: key 0x14, "tcp://host:port/?table=id"), then hands the first screen
; to the screens bank. And, asked later (ENSAVE): writes a key (the name
; that was typed; the room that was picked; no room, on leaving one).
; FujiBarrage's boot (FujiBlast's before it).
;
; The arrows the words use (the wind's, the green's fall) are here too:
; the 36-column kernel reads a client's glyphs out of its image, from the
; bank and address a blit names.
        CPU     6502
        INCLUDE "vcs.inc"
        INCLUDE "fujinet.inc"
        INCLUDE "gdefs.inc"
        INCLUDE "tail.inc"
        INCLUDE "proto.inc"
        INCLUDE "gen.equ"

; Boot waits on the cartridge (the socket CLOSE, the appkeys) for as long as
; the FujiNet takes; BPOLL keeps blank 262-line frames going meanwhile. A
; frame: VSYNC (3 lines), a long timer (T1024T) that ends some lines before
; the frame does, then a second one for the rest. The long one's end is
; seen whenever the next look comes, up to 250 cycles late: a timer that
; has run out counts on a cycle at a time, so the look reads how late it is
; and the second timer is that much shorter. It ends on cycles 11 to 18 of
; the frame's last line (261; PAL 311) however late the look was.
;   NTSC  T1024T 18 from cycle 11 of line 3: out on cycle 52 of line 245
;   PAL   T1024T 22: out on cycle 44 of line 299
; From the look's read of INTIM (255 less the cycles late) to the second
; timer's end: 15 cycles and 8 a tick: ticks = INTIM / 8 + BPADD.
        IF      PAL
BPLONG  EQU     22
BPADD   EQU     77
        ELSE
BPLONG  EQU     18
BPADD   EQU     114
        ENDIF
FBLPOLL EQU     1               ; (blit.inc: a blit's wait keeps the frames too)
BGTMO   EQU     5               ; ~9 s at ~33 cycles a poll
AKNAMEK EQU     0
BFLAG   EQU     KT1             ; bit 0: a name; bit 1: a room; bit 2: a server
BRLEN   EQU     KT2             ; the URL's length
BRI     EQU     KT3             ; the room id's bytes so far
BPORT   EQU     BCNT            ; the host had a port
BWHY    EQU     BPTR+1          ; the entry's code
SV_NAME EQU     1               ; ENSAVE's (in MTIME): the name,
SV_ROOM EQU     2               ;   the room,
SV_NONE EQU     3               ;   no room

        ORG     $1000
COLD:   sei
        cld
        ldx     #$FF
        txs
        lda     MENT
        cmp     #ENSAVE
        bne     COLD1
        jmp     SAVE
; The frame that was running first: its end, and a VSYNC (switched on, no
; frame is running: now). The RAM is cleared in the new frame's time: the
; loop is fourteen lines long, and an overscan may not have them.
COLD1:  tay                     ; (ENRESET: the room is forgotten)
        lda     #0
        sta     AUDV0
        sta     AUDV1
        lda     #2              ; blank until the first screen
        sta     VBLANK
        cpy     #ENCOLD
        bne     BW0
        sta     TIM64T
BW0:    bit     TIMINT          ; (nothing between the timer's end and the
        bpl     BW0             ;   WSYNC: a screen's frame ends here, and its
        sta     WSYNC           ;   timer ends late in its line)
        jsr     BVS
        lda     #0
        ldx     #0
CLR:    sta     $80,x
        inx
        cpx     #STKLOW-$80     ; the stack is left alone
        bne     CLR
        sty     BWHY
        jsr     FNARM
        jsr     FNCHK
        beq     COLD0
NOCART: lda     #$44            ; no cartridge answering: a red screen
        sta     COLUBK
        jmp     NOCART
; the socket survives a console RESET too: close it (none open is fine)
COLD0:  jsr     BSAFE
        lda     #NETDEV
        sta     FNDEV
        lda     #NCCLOSE
        sta     FNCMD
        lda     #0
        sta     FNNPR
        jsr     FNBEG
        jsr     BGO
; the path buffers survive a console RESET: empty all four
        jsr     BSAFE
        ldx     #FP_SEL0
COLD2:  txa
        sta     FNRSEL+FH_PATHO
        lda     #FP_RST
        sta     FNRSEL+FH_PATHO
        inx
        cpx     #FP_SEL3+1
        bne     COLD2
; the 36-column kernel off: the screens bank turns it on, blank, for each
; screen of words
        jsr     BSAFE
        lda     #0
        sta     CBD
        sta     CBD+1
        sta     CBC
        ldx     #$FF            ; (no band)
        ldy     #FB_K36
        jsr     FBLIT
; the client's own bytes in the planes: zeros (64 of them through a path
; buffer, to each of the two pages), then what is not zero
        lda     #PB_STAGE
        sta     FNRSEL+FH_PATHO
        ldx     #64
COLD3:  lda     #0
        sta     FNRSEL+FH_PATHC
        txa
        lsr     a
        bcs     COLD3A
        jsr     BPOLL           ; (the frames go on)
COLD3A: dex
        bne     COLD3
        jsr     BSAFE
        lda     #0
        sta     CBD
        sta     CBD+1
        lda     #64
        sta     CBC
        lda     #0
        tax
        ldy     #FB_PPOKE
        jsr     FBLIT
        jsr     BSAFE
        lda     #(HEAD-OWNOFF)&$FF
        sta     CBD
        lda     #(HEAD-OWNOFF)>>8
        sta     CBD+1
        lda     #WCH-HEAD       ; (our choice, to play or watch, stays)
        sta     CBC
        lda     #0
        tax
        ldy     #FB_PPOKE
        jsr     FBLIT
        lda     #PB_STAGE
        sta     FNRSEL+FH_PATHO
        lda     #FP_RST
        sta     FNRSEL+FH_PATHO
        lda     #(LIDXL-OWNOFF)&$FF ; the room's course's place in the list: not known
        jsr     POKEFF
        lda     #(LIDXH-OWNOFF)&$FF
        jsr     POKEFF

; identity: the player's name (appkey 0) and the server and room (0x14)
        lda     #0
        sta     BFLAG
        lda     #AKNAMEK
        jsr     AKNAME
        lda     BWHY            ; RESET: the room is forgotten, in the
        cmp     #ENRESET        ;   lobby's key too (a value of nothing)
        bne     IDK
        lda     #GOLF_APPKEY
        ldx     #AKMWR
        jsr     AKOPEN
        bne     ID0
        jsr     WRBEG
        jsr     AKGO
        jsr     AKCLOSE
        jmp     ID0
IDK:    lda     #GOLF_APPKEY
        jsr     AKURL
ID0:    lda     BFLAG           ; no server from the key: the default
        and     #4
        bne     ID2
        jsr     BSAFE
        lda     #PB_HOST
        sta     FNRSEL+FH_PATHO
        lda     #FP_RST
        sta     FNRSEL+FH_PATHO
        ldx     #0
ID1:    lda     DEFHOST,x
        beq     ID2
        sta     FNRSEL+FH_PATHC
        inx
        bne     ID1
ID2:    lda     #$7F            ; (whatever is held now is no new press)
        sta     INPREV
        lda     #$FF
        sta     MYSEAT
        sta     PINTOP
        sta     DOTY
        sta     SHOTKEY
        lda     #$FE
        sta     POSE
        lda     #$80
        sta     GMARKH
        lda     BFLAG           ; a name and a room: straight to the room
        and     #3
        cmp     #3
        beq     BN2
        lda     #$FF            ; (the link waits until there is a name)
        sta     LREQ
        lda     #SN_TITLE
        bne     BN4
BN2:    lda     #SN_ASK         ; PLAY or WATCH first; a link that dropped
        ldx     BWHY            ;   comes back as it was
        cpx     #ENAGAIN
        bne     BN4
        lda     #SN_CONN
BN4:    sta     MSCR
        jmp     BHAND

; POKEFF -- the client's byte at plane offset A (the first page) = $FF
POKEFF: sta     CBD
        jsr     BSAFE
        lda     #0
        sta     CBD+1
        lda     #$FF
        ldx     #0
        ldy     #FB_POKE
        jmp     FBLIT

        INCLUDE "blit.inc"

; BGO -- FNGO with the frames kept: launch, then wait for the cart's answer.
BGO:    jsr     FNLNCH
        lda     #BGTMO
        sta     FNCNT
BG2:    ldy     #0
BG3:    ldx     #0
BG4:    lda     FNACKS          ; published last: a match means all is there
        cmp     FNSEQ
        beq     BG5
        jsr     BPOLL
        dex
        bne     BG4
        dey
        bne     BG3
        dec     FNCNT
        bne     BG2
        lda     #FNEWAIT
        rts
BG5:    lda     FNERR
        rts

; BSAFE -- wait until the frame has a thousand cycles and more before its
; clock next wants a look: what follows may then take that long with no
; BPOLL in it (a transaction's set-up, a blit) and the frame keeps its
; lines. (A only.)
BSAFE:  jsr     BPOLL
        bit     TIMINT
        bmi     BSAFE
        lda     INTIM
        beq     BSAFE           ; (the long timer's last thousand cycles: out)
        cmp     #BPLONG+1       ; (it ran out between the BIT and the read,
        bcc     BSF9            ;   which took the latch: put it back)
        lda     #1
        sta     TIM1T
        bne     BSAFE
BSF9:   rts

; BPOLL -- the blank frames' clock (A only). A look that finds the long
; timer out stays for the rest of the frame (sixteen lines; PAL thirteen)
; and its VSYNC.
BPOLL:  bit     TIMINT
        bpl     BPR
        jsr     BLAST
BPW:    bit     TIMINT
        bpl     BPW
        sta     WSYNC
BVS:    lda     #2              ; (BVS: the VSYNC from a line's start)
        sta     VSYNC
        sta     WSYNC
        sta     WSYNC
        sta     WSYNC
        lda     #0
        sta     VSYNC
        lda     #BPLONG
        sta     T1024T
BPR:    rts

; BLAST -- the long timer is out, some cycles ago: the timer for the rest
; of the frame, which ends in its last line whenever this is called.
BLAST:  lda     INTIM           ; 255 less the cycles since
        lsr     a
        lsr     a
        lsr     a
        clc
        adc     #BPADD
        sta     TIM8T
        rts

; BHAND -- the frame to the screens bank: its VSYNC waits for a timer that
; ends in the frame's last line.
BHAND:  jsr     BSAFE
BHA1:   bit     TIMINT
        bpl     BHA1
        jsr     BLAST
        lda     #ENENTER
        sta     MENT
        lda     #BKSCR
        jmp     MGOTO

; ---------------------------------------------------------------- appkeys
; From FujiBlast's appkey.inc (the OPEN payload's sixth, reserved byte is
; mandatory). Soft: a missing key leaves the default.
; AKOPEN -- key A, mode X (AKMRD, AKMWR). Z set: open.
AKOPEN: sta     MTMP2           ; the key
        stx     MTMP
        jsr     BSAFE
        lda     #FNDEVF
        sta     FNDEV
        lda     #FCAKOPN
        sta     FNCMD
        lda     #0
        sta     FNNPR
        jsr     FNBEG
        lda     #AKCREAT
        sta     FNTX
        lda     #0
        sta     FNTX
        lda     #AKAPP
        sta     FNTX
        lda     MTMP2
        sta     FNTX
        lda     MTMP
        sta     FNTX
        lda     #0
        sta     FNTX
        jmp     AKGO
AKREAD: jsr     BSAFE
        lda     #FNDEVF
        sta     FNDEV
        lda     #FCAKRD
        sta     FNCMD
        lda     #0
        sta     FNNPR
        jsr     FNBEG
        jmp     AKGO
AKCLOSE: jsr    BSAFE
        lda     #FNDEVF
        sta     FNDEV
        lda     #FCAKCLS
        sta     FNCMD
        lda     #0
        sta     FNNPR
        jsr     FNBEG
        jsr     AKGO
        lda     #0
        rts
AKGO:   jsr     BGO
        cmp     #FNEOK
        bne     AKG9
        jsr     FNACK
AKG9:   rts

; AKNAME -- key A is the player's name: its letters and digits, capitals,
; the first 8, into NAME (POKEs).
AKNAME: ldx     #AKMRD
        jsr     AKOPEN
        bne     AKN9
        jsr     AKREAD
        bne     AKN8
        lda     FNRPLY+1
        bne     AKN8
        lda     FNRPLY
        beq     AKN8
        sta     BRLEN
        lda     #0
        sta     BRI
        ldx     #0
AKN1:   cpx     BRLEN
        bcs     AKN7
        lda     BRI
        cmp     #NAME_LEN
        bcs     AKN7
        lda     FNRPLY+2,x
        beq     AKN7
        jsr     ALNUM
        bcs     AKN2
        ldy     #(NAMEP-OWNOFF)&$FF
        jsr     IDPOKE
AKN2:   inx
        bne     AKN1
AKN7:   lda     BRI
        beq     AKN8
        lda     BFLAG
        ora     #1
        sta     BFLAG
AKN8:   jsr     AKCLOSE
AKN9:   rts

; ALNUM -- A a letter (made a capital) or a digit: carry clear. Keeps X.
ALNUM:  cmp     #'a'
        bcc     AL1
        cmp     #'z'+1
        bcs     AL8
        and     #$DF
AL1:    cmp     #'0'
        bcc     AL8
        cmp     #'9'+1
        bcc     AL9
        cmp     #'A'
        bcc     AL8
        cmp     #'Z'+1
        bcc     AL9
AL8:    sec
        rts
AL9:    clc
        rts

; IDPOKE -- byte A to plane offset Y + BRI (the first page), and BRI on.
; Keeps X.
IDPOKE: stx     BPTR
        pha
        jsr     BSAFE
        tya
        clc
        adc     BRI
        sta     CBD
        lda     #0
        sta     CBD+1
        pla
        ldx     #0
        ldy     #FB_POKE
        jsr     FBLIT
        ldx     BPTR
        inc     BRI
        rts

; AKURL -- key A is "tcp://host[:port]/?table=id" (the scheme optional): the
; host into PB_HOST (the default port when it names none, "/" after it),
; the id into ROOM.
AKURL:  ldx     #AKMRD
        jsr     AKOPEN
        beq     AKUR
        rts
AKUR:   jsr     AKREAD
        bne     AKU8J
        lda     FNRPLY+1
        bne     AKU8J
        lda     FNRPLY
        cmp     #5              ; (a key cleared, or too short to be one)
        bcs     AKU0
AKU8J:  jmp     AKU8
AKU0:   sta     BRLEN
        lda     #PB_HOST
        sta     FNRSEL+FH_PATHO
        lda     #FP_RST
        sta     FNRSEL+FH_PATHO
        lda     #0
        sta     BPORT
        ldx     #0
AKU1:   jsr     BPOLL           ; (the frames go on: every letter looks)
        cpx     BRLEN           ; find "://"
        bcs     AKU2
        lda     FNRPLY+2,x
        cmp     #':'
        bne     AKU1N
        lda     FNRPLY+3,x
        cmp     #'/'
        bne     AKU1N
        lda     FNRPLY+4,x
        cmp     #'/'
        bne     AKU1N
        inx
        inx
        inx
        jmp     AKU3
AKU1N:  inx
        bne     AKU1
AKU2:   ldx     #0              ; no scheme: the value starts with the host
AKU3:   jsr     BPOLL
        cpx     BRLEN
        bcs     AKU4
        lda     FNRPLY+2,x
        beq     AKU4
        cmp     #'/'
        beq     AKU4
        cmp     #'?'
        beq     AKU4
        cmp     #':'
        bne     AKU3A
        inc     BPORT
AKU3A:  sta     FNRSEL+FH_PATHC
        inx
        bne     AKU3
AKU4:   txa                     ; the host ended (X there): a port, then "/"
        pha
        lda     BPORT
        bne     AKU4B
        ldy     #0
AKU4A:  lda     DEFPORT,y
        beq     AKU4B
        sta     FNRSEL+FH_PATHC
        iny
        bne     AKU4A
AKU4B:  lda     #'/'
        sta     FNRSEL+FH_PATHC
        lda     BFLAG
        ora     #4
        sta     BFLAG
        pla
        tax
AKU5:   jsr     BPOLL
        cpx     BRLEN           ; the query: its first '=' starts the room id
        bcs     AKU8
        lda     FNRPLY+2,x
        inx
        cmp     #'='
        bne     AKU5
        lda     #0
        sta     BRI
AKU6:   cpx     BRLEN
        bcs     AKU7
        lda     BRI
        cmp     #ROOM_LEN
        bcs     AKU7
        lda     FNRPLY+2,x
        jsr     ALNUM
        bcs     AKU7
        ldy     #(ROOMP-OWNOFF)&$FF
        jsr     IDPOKE
        inx
        bne     AKU6
AKU7:   lda     BRI
        beq     AKU8
        lda     BFLAG
        ora     #2
        sta     BFLAG
AKU8:   jsr     AKCLOSE
AKU9:   rts

; ---------------------------------------------------------------- a key written
; SAVE -- from the menus' bank, in an overscan, the link idle: MTIME says
; which key. Blank frames while the FujiNet writes it, then the screen
; (MSCR) is set up as a new one. A key's value is the write's payload, all
; of it and nothing else (a read's reply has a length before it).
SAVE:
SVW:    bit     TIMINT          ; the frame that was running: its end, as
        bpl     SVW             ;   its own bank would take it
        sta     WSYNC
        jsr     BVS
        lda     MTIME
        cmp     #SV_NAME
        bne     SV2
        lda     #AKNAMEK        ; the name: its letters
        ldx     #AKMWR
        jsr     AKOPEN
        beq     SV0
        jmp     SV9
SV0:    jsr     WRBEG
        ldx     #0
SV1:    lda     NAMEP,x
        beq     SV8
        sta     FNTX
        inx
        cpx     #NAME_LEN
        bne     SV1
        beq     SV8
SV2:    lda     #GOLF_APPKEY
        ldx     #AKMWR
        jsr     AKOPEN
        beq     SV2A
        jmp     SV9
SV2A:   jsr     WRBEG
        lda     MTIME           ; (no room: a value of nothing)
        cmp     #SV_ROOM
        bne     SV8
; the room: "tcp://" + the host as opened ("host:port/") + "?table=" + its id
        ldx     #0
SV4:    lda     URLA,x
        sta     FNTX
        inx
        cpx     #URLA_E-URLA
        bne     SV4
        lda     #PB_HOST
        sta     FNRSEL+FH_PATHO
        lda     #FP_TXRAW
        sta     FNRSEL+FH_PATHO
        ldx     #0
SV5:    lda     URLB,x
        sta     FNTX
        inx
        cpx     #URLB_E-URLB
        bne     SV5
        ldx     #0
SV6:    lda     ROOMP,x
        beq     SV8
        sta     FNTX
        inx
        cpx     #ROOM_LEN
        bne     SV6
SV8:    jsr     AKGO
        jsr     AKCLOSE
SV9:    lda     #0
        sta     MTIME
        jmp     BHAND
; WRBEG -- begin an appkey's WRITE
WRBEG:  jsr     BSAFE
        lda     #FNDEVF
        sta     FNDEV
        lda     #FCAKWR
        sta     FNCMD
        lda     #0
        sta     FNNPR
        jmp     FNBEG

DSTART:
URLA:   DB      "tcp://"
URLA_E:
URLB:   DB      "?table="
URLB_E:
DEFPORT: DB     ":9914",0
        INCLUDE "endpoint.inc"
        INCLUDE "glyphs.inc"
        END
