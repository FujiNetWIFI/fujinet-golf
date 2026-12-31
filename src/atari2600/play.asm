; play.asm -- bank 8: the input scan, which screen shows, and the menus'
; logic (the title, the room list, joining, a message, the waiting room,
; the settings, the scorecard). Hopped to every frame in the overscan,
; before the link. FujiBarrage's play bank (FujiBlast's).
;
; The STATE's phase says the screen in a room; a switch is a change of
; where the frame's last hop hands back to (MRET): the new screen's bank,
; ENENTER.
        CPU     6502
        INCLUDE "vcs.inc"
        INCLUDE "fujinet.inc"
        INCLUDE "gdefs.inc"
        INCLUDE "tail.inc"
        INCLUDE "proto.inc"
        INCLUDE "gen.equ"
        INCLUDE "snddefs.inc"

SV_NAME EQU     1               ; boot's ENSAVE (MTIME): the name, the room
SV_ROOM EQU     2
JOINING EQU     $80             ; MSEL on the room list: the button was pressed
SENT    EQU     $80             ; MSEL on the scorecard: we said we have seen it
PT      EQU     KT0             ; the keys pressed this frame

        ORG     $1000
PENTRY: jsr     INPUT
        lda     INPREV          ; pressed this frame
        eor     #$FF
        and     INCUR
        sta     PT
        and     #IN_RESET       ; the RESET switch: leave, and start over
        beq     PE_A
        lda     MSCR
        cmp     #SN_BYE
        beq     PE_A
        jmp     LEAVE
PE_A:   lda     FNACKS          ; a transaction out: no screen logic now (its
        cmp     FNSEQ           ;   stores would be lost). The input waits:
        beq     PE_A1           ;   INPREV is kept, and what is pressed
        lda     INCUR           ;   meanwhile stays pressed until the logic
        ora     #IN_HELD        ;   has seen it
        sta     INCUR
        bne     PE_R
; A list (the rooms, the settings and their courses): the stick held goes
; on by itself, after four tenths of a second seven and a half times a
; second. REPC counts the frames.
PE_A1:  lda     MSCR
        cmp     #SN_ROOMS
        beq     PE_H0
        cmp     #SN_SET
        bne     PE_H9
PE_H0:  lda     INCUR
        and     #IN_STICK
        beq     PE_H1           ; let go,
        and     PT
        beq     PE_H2
        lda     #0              ;   or just pushed: from nothing
        beq     PE_H1
PE_H2:  inc     REPC
        lda     REPC
        cmp     #REPT1
        bcc     PE_H9
        lda     INCUR
        and     #IN_STICK
        ora     PT
        sta     PT
        lda     #REPT1-REPT2
PE_H1:  sta     REPC
PE_H9:  jsr     DIRECT
        jsr     MENU
        lda     MSCR
        and     #$10
        bne     PE_R            ; (the hole's bank keeps INPREV)
        lda     MSCR
        cmp     #SN_NAME
        beq     PE_R            ; (the keyboard's too)
        lda     INCUR
        sta     INPREV
PE_R:   lda     MSCR
        cmp     #SN_NAME
        bne     PE_R1
        lda     #ENWORK
        sta     MENT
        lda     #BKKEYS
        jmp     MGOTO
PE_R1:  and     #$10            ; a blank picture: the hole's logic is in
        beq     PE_R2           ;   this chain too
        lda     MRET
        and     #$0F
        cmp     #ENVB
        bne     PE_R3
        lda     #ENVB
        sta     MENT
        lda     #BKHOLE
        jmp     MGOTO
PE_R3:  lda     #ENWORK         ; a picture's overscan: the rows of words (its
        sta     MENT            ;   sound was the vblank's), then the link
        lda     #BKWORDS
        jmp     MGOTO
PE_R2:  lda     #ENWORK
        sta     MENT
        lda     #BKSND
        jmp     MGOTO

; LEAVE -- RESET: give the seat up (a room we sit in), then start over at
; the title. The frames go on as they are until the link has said so.
LEAVE:  lda     LFLAGS
        and     #LF_GOT|LF_LOST
        cmp     #LF_GOT
        bne     RESTART
        lda     #ACT_LEAVE
        sta     LACT
        lda     LFLAGS
        and     #(~LF_HOLD)&$FF
        ora     #LF_BYE
        sta     LFLAGS
        lda     #SN_BYE
        sta     MSCR
        lda     #0
        sta     MTIME
        lda     INCUR
        sta     INPREV
        jmp     PE_R
RESTART: lda    #0
        sta     AUDV0
        sta     AUDV1
        lda     #ENRESET
        sta     MENT
        lda     #BKBOOT
        jmp     MGOTO

; ---------------------------------------------------------------- input
INPUT:  lda     SWCHA
        eor     #$FF
        lsr     a
        lsr     a
        lsr     a
        lsr     a               ; bit0 up, 1 down, 2 left, 3 right
        sta     MTMP
        lda     INPT4
        bmi     IN1
        lda     MTMP
        ora     #IN_FIRE
        sta     MTMP
IN1:    lda     SWCHB
        eor     #$FF
        and     #3
        asl     a
        asl     a
        asl     a
        asl     a
        asl     a
        ora     MTMP
        bit     INCUR           ; (the last frame's logic did not run: what
        bpl     IN2             ;   was pressed then counts still)
        ora     INCUR
        and     #$7F
IN2:    sta     INCUR
        rts

; ---------------------------------------------------------------- the director
; GOSCR -- screen A next. From an overscan the frame's last hop goes to its
; bank; from a blank picture's hops the frame bank sees to it.
GOSCR:  sta     MSCR
        ldx     INCUR           ; (what is pressed now was this screen's: the
        stx     INPREV          ;   next one begins with nothing pressed)
        ldx     #0
        stx     MTIME
        stx     MSEL
        cmp     #SN_HOLE
        bne     GS1
        lda     #3              ; the picture: both rows of words are due
        sta     HUDD
        lda     HFLAGS
        and     #HF_CARD        ; back from the card: the hole is as it was
        bne     GS0
        stx     MODE
        stx     PLACED
        stx     WAITSV
        stx     MSGT
        stx     KMODE
        stx     HFLAGS
        dex
        stx     SHOTKEY
        inx
        lda     LFLAGS
        and     #(~LF_HOLD)&$FF
        sta     LFLAGS
GS0:    lda     HFLAGS
        and     #(~HF_CARD)&$FF
        sta     HFLAGS
        stx     HA              ; (the card's rows used the aim's counters)
        stx     HB
        stx     HC
        lda     AIM
        sta     HD
        lda     #(BKFRAME<<4)|ENENTER
        bne     GS2
GS1:    lda     MRET            ; (a blank picture's hops: the frame bank's)
        and     #$0F
        cmp     #ENRESUME       ; (a screen half set up: the new one's from
        beq     GS1A            ;   its start)
        cmp     #ENFRAME
        bne     GS9
GS1A:   lda     #(BKSCR<<4)|ENENTER
GS2:    sta     MRET
GS9:    rts

DIRECT: lda     MSCR
        cmp     #SN_BYE
        bne     DR0
; leaving: once the link has said so (or two seconds), start over
        inc     MTIME
        lda     MTIME
        cmp     #120
        bcs     DRBYE
        lda     LACT
        bne     DR9
        lda     LFLAGS
        and     #LF_BYE
        bne     DR9
        lda     LREQ
        bne     DR9
DRBYE:  jmp     RESTART
DR0:    cmp     #SN_MSG
        beq     DR9
        lda     LFLAGS          ; the link is gone: say so (in a room, and
        and     #LF_LOST        ;   try again; before one, no answer)
        beq     DR1
        ldx     #MS_NOANS
        lda     LFLAGS
        and     #LF_GOT
        beq     DRMSG
        ldx     #MS_LOST
        beq     DRMSG           ; (always: MS_LOST is 0)
DR1:    lda     RFLAGS          ; the server said no
        and     #RF_ERROR
        beq     DR2
        eor     RFLAGS
        sta     RFLAGS
        ldx     EERR
        cpx     #ERR_CAPS+1
        bcc     DR1A
        ldx     #ERR_NO_ROOM
DR1A:   lda     ERRMS-1,x
        tax
        bne     DRMSG
DR2:    lda     LF2             ; its words are not this image's
        and     #LF2_CAT
        beq     DR3
        ldx     #MS_OLD
DRMSG:  txa                     ; (GOSCR spends X)
        pha
        lda     #SN_MSG
        jsr     GOSCR
        pla
        sta     MSEL
DR9:    rts
        IF      MS_LOST <> 0
        ERROR   "DIRECT branches on MS_LOST being 0"
        ENDIF
; in a room: the phase says the screen. The card may be up over the hole
; (SELECT there: HF_CARD), and the settings are the waiting room's.
DR3:    lda     LFLAGS
        and     #LF_GOT
        beq     DR9
        ldx     PHASE
        cpx     #PH_PLAY
        beq     DR4
        lda     HFLAGS          ; (a card the phase brings is no overlay)
        and     #(~HF_CARD)&$FF
        sta     HFLAGS
DR4:    lda     PHSCR,x
        ldx     MSCR
        cpx     #SN_HOLE
        bne     DR5
        cmp     #SN_HOLE
        bne     DR7
        lda     HFLAGS          ; the hole asks for the card
        and     #HF_CARD
        beq     DR9
        lda     #SN_CARD
        bne     DR7
DR5:    cmp     MSCR
        beq     DR9
        cpx     #SN_SET
        bne     DR6
        cmp     #SN_WAIT
        beq     DR9
DR6:    cpx     #SN_CARD
        bne     DR7
        tay
        lda     HFLAGS
        and     #HF_CARD
        bne     DR9
        tya
DR7:    jmp     GOSCR

; ---------------------------------------------------------------- the menus
MENU:   lda     MSCR
        cmp     #SN_HOLE        ; (first: a picture's overscan is short, and
        beq     MN9             ;   the hole's logic is its own bank's)
        cmp     #SN_TITLE
        bne     MN1
; the title: the button goes on
        lda     PT
        and     #IN_FIRE
        beq     MN9
        lda     #0              ; (its tune ends)
        sta     SNDT
        sta     AUDV1
        lda     #SFX_GO
        sta     SNDE
        lda     #SN_NAME
        ldx     NAMEP
        beq     MN0
        lda     #0              ; a name: the link may begin
        sta     LREQ
        lda     #SN_ROOMS
MN0:    jmp     GOSCR
MN9:    rts
MN1:    cmp     #SN_ASK
        bne     MN1A
        jmp     ASK
MN1A:   cmp     #SN_NAME
        bne     MN2
        lda     MSEL            ; the keyboard is done: keep the name, then
        cmp     #KDONE          ;   the rooms
        bne     MN9
        lda     #SV_NAME
SAVEGO: sta     MTIME
        lda     #0
        sta     LREQ
        sta     MSEL
        lda     #SN_ROOMS
        ldx     MTIME
        cpx     #SV_NAME
        beq     SG1
        lda     LFLAGS
        ora     #LF_HELLO
        sta     LFLAGS
        lda     #SN_CONN
SG1:    sta     MSCR
        lda     #ENSAVE
        sta     MENT
        lda     #BKBOOT
        jmp     MGOTO
MN2:    cmp     #SN_ROOMS
        bne     MN3
        jmp     ROOMS
MN3:    cmp     #SN_CONN
        bne     MN4
; joining: no state in fifteen seconds is no answer
        lda     MFRAME
        and     #3
        bne     MN9
        inc     MTIME
        lda     MTIME
        cmp     #225
        bcc     MN9
        ldx     #MS_NOANS
        jmp     DRMSG
MN4:    cmp     #SN_MSG
        bne     MN5
        jmp     MESSAGE
MN5:    cmp     #SN_WAIT
        bne     MN6
        lda     PT              ; the waiting room: SELECT its settings; the
        and     #IN_SELECT      ;   host's button starts the round
        beq     MN5A
        lda     #SN_SET
        jmp     GOSCR
MN5A:   lda     PT              ; sideways: play or watch
        and     #IN_LEFT|IN_RIGHT
        beq     MN5B
        jmp     CHANGE
MN5B:   jmp     START
MN6:    cmp     #SN_SET
        bne     MN7
        jmp     SETTINGS
MN7:    cmp     #SN_CARD
        bne     MN8
        jmp     CARD
MN8:    rts

; START -- the host's button: the round begins
START:  lda     PT
        and     #IN_FIRE
        beq     ST9
        jsr     HOSTQ
        bne     ST9
        lda     LACT
        bne     ST9
        lda     #ACT_START
        sta     LACT
        lda     #SFX_GO
        sta     SNDE
ST9:    rts
; HOSTQ -- Z set if we are the host
HOSTQ:  lda     MYSEAT
        cmp     #$FF
        beq     HQ1
        cmp     HEAD+O_HOST
        rts
HQ1:    lda     #1
        rts

; ROOMS -- the room list: the stick's row, the button sits down there. The
; cursor's row's id is in ROOM once its record has come again (the decoder
; keeps the cursor's); a move asks for the list again.
ROOMS:  lda     MTIME           ; (a new screen: ask, if the socket is open)
        bne     RM0
        inc     MTIME
        lda     LFLAGS
        and     #LF_CONN
        beq     RM0
        lda     LFLAGS
        ora     #LF_LIST
        sta     LFLAGS
RM0:    lda     ROOMN
        bne     RM1
        lda     MFRAME          ; no rooms yet: ten seconds is no answer
        and     #3
        bne     RM9
        inc     MTIME
        lda     MTIME
        cmp     #150
        bcc     RM9
        ldx     #MS_NOANS
        jmp     DRMSG
RM1:    lda     MSEL
        bmi     RMJOIN
        lda     PT
        lsr     a
        bcc     RM2
        lda     MSEL            ; up
        beq     RM9
        dec     MSEL
        bpl     RMMOVE
RM2:    lsr     a
        bcc     RM3
        ldx     MSEL            ; down
        inx
        cpx     ROOMN
        bcs     RM9
        cpx     #8
        bcs     RM9
        stx     MSEL
RMMOVE: lda     #(ROOMP-OWNOFF)&$FF ; the id is the old row's: none until the
        sta     CBD             ;   list comes again
        lda     #0
        sta     CBD+1
        tax
        ldy     #FB_POKE
        jsr     FBLIT
        lda     LFLAGS
        ora     #LF_LIST
        sta     LFLAGS
        lda     #SFX_TICK
        sta     SNDE
RM9:    rts
RM3:    lda     PT
        and     #IN_FIRE
        beq     RM9
        lda     MSEL
        ora     #JOINING
        sta     MSEL
        lda     #SFX_GO
        sta     SNDE
        rts
RMJOIN: lda     ROOMP           ; sit down, once the id is here and the link
        beq     RM9             ;   has nothing out
        lda     LREQ
        ora     RLEFT
        bne     RM9
        lda     #SN_ASK
        jmp     GOSCR

; ASK -- going into a room: PLAY (first) or WATCH. The stick picks, the
; button goes in; SELECT: back to the rooms.
ASK:    lda     PT
        and     #IN_SELECT
        beq     AK1
        lda     #(ROOMP-OWNOFF)&$FF ; (the id is this room's: none until the
        sta     CBD             ;   list's cursor gives it one)
        lda     #0
        sta     CBD+1
        tax
        ldy     #FB_POKE
        jsr     FBLIT
        lda     #SN_ROOMS
        jmp     GOSCR
AK1:    ldx     MSEL
        lda     PT
        and     #IN_UP|IN_LEFT
        beq     AK2
        ldx     #0
AK2:    lda     PT
        and     #IN_DOWN|IN_RIGHT
        beq     AK3
        ldx     #1
AK3:    cpx     MSEL
        beq     AK4
        stx     MSEL
        lda     #SFX_TICK
        sta     SNDE
AK4:    lda     PT
        and     #IN_FIRE
        beq     AK9
        lda     MSEL
        jsr     POKWCH
        lda     #SFX_GO
        sta     SNDE
        lda     ROOMN           ; a room picked from the list is remembered;
        beq     AK5             ;   the lobby's own is in its key already
        lda     #SV_ROOM
        jmp     SAVEGO
AK5:    lda     LFLAGS
        ora     #LF_HELLO
        sta     LFLAGS
        lda     #SN_CONN
        jmp     GOSCR
AK9:    rts
; CHANGE -- stand up and watch, or sit down. The next STATE says if there
; was a seat; the choice is kept for a HELLO after a lost link.
CHANGE: lda     LACT
        bne     AK9
        ldx     #ACT_SIT
        lda     MYSEAT
        cmp     #$FF
        beq     CH1
        ldx     #ACT_LEAVE
CH1:    stx     LACT
        lda     #SFX_TICK
        sta     SNDE
        lda     #0
        cpx     #ACT_LEAVE
        bne     POKWCH
        lda     #1
; POKWCH -- the choice (A: 1 watch)
POKWCH: ldy     #(WCH-OWNOFF)&$FF
        sty     CBD
        ldy     #OWNHI
        sty     CBD+1
        ldx     #0
        ldy     #FB_POKE
        jmp     FBLIT

; MESSAGE -- the link dropped: two seconds, then the room again. Anything
; else: the button starts over.
MESSAGE: lda    MSEL
        bne     MS1
        lda     MFRAME
        and     #3
        bne     MS9
        inc     MTIME
        lda     MTIME
        cmp     #30
        bcc     MS9
        lda     #ENAGAIN        ; from the start: the socket closed, the
        sta     MENT            ;   lobby's keys (the room is in them), the
        lda     #BKBOOT         ;   room again
        jmp     MGOTO
MS1:    lda     PT
        and     #IN_FIRE
        beq     MS9
        jmp     RESTART
MS9:    rts

; SETTINGS -- SELECT: the room again. The host: the stick picks a line and
; changes it (the course: the list's next or the one before; a setting: its
; next value or the one before), the button starts the round.
SETTINGS:
        lda     PT
        and     #IN_SELECT
        beq     SE1
        lda     #SN_WAIT
        jmp     GOSCR
SE1:    jsr     HOSTQ
        bne     MS9
        lda     MTIME           ; (a new screen: where the course is in the list)
        bne     SE2
        inc     MTIME
        ldx     #0
        txa
        jsr     LIDXPUT
        lda     #LW_FIND
        jsr     LWPUT
SE2:    lda     PT
        lsr     a
        bcc     SE3
        lda     MSEL            ; up
        beq     MS9
        dec     MSEL
        bpl     SETICK
SE3:    lsr     a
        bcc     SE4
        lda     MSEL            ; down
        cmp     #N_SETTINGS
        bcs     MS9
        inc     MSEL
SETICK: lda     #SFX_TICK
        sta     SNDE
        rts
SE4:    and     #3              ; left (1), right (2)
        bne     SE5
        jmp     START
SE5:    sta     MTMP2
        lda     LACT
        bne     MS9
        ldx     MSEL
        bne     SE8
; the course: the list's place before or after the room's
        lda     LWANT
        bne     MS9
        lda     LTOTL
        ora     LTOTH
        beq     MS9
        lda     MTMP2
        lsr     a
        bcc     SE6
        lda     LIDXL           ; the one before (from the first: the last)
        ora     LIDXH
        bne     SE5A
        lda     LTOTL
        ldx     LTOTH
        jmp     SE5B
SE5A:   lda     LIDXL
        ldx     LIDXH
SE5B:   sec
        sbc     #1
        bcs     SE7
        dex
        bcc     SE7
SE6:    lda     LIDXL           ; the next (from the last: the first)
        clc
        adc     #1
        tay
        lda     LIDXH
        adc     #0
        tax
        tya
        cpx     LTOTH
        bne     SE7
        cmp     LTOTL
        bne     SE7
        lda     #0
        tax
SE7:    jsr     LIDXPUT
        lda     #LW_STEP
        jsr     LWPUT
        jmp     SETICK
; a setting: its next value, or the one before
SE8:    dex
        stx     LARG
        lda     HEAD+O_SET,x
        ldy     MTMP2
        cpy     #2
        beq     SE8A
        sec                     ; the one before (from the first: the last)
        sbc     #1
        bcs     SE9
        lda     SETCNT,x
        sbc     #0              ; (carry clear: one less)
        jmp     SE9
SE8A:   clc
        adc     #1
        cmp     SETCNT,x
        bcc     SE9
        lda     #0
SE9:    sta     LARG2
        lda     #ACT_SET
        sta     LACT
        jmp     SETICK
; LIDXPUT -- the list's place = X:A; LWPUT -- what is asked of the list = A,
; and the question on its way
LIDXPUT: stx    MTMP2
        ldy     #(LIDXL-OWNOFF)&$FF
        jsr     POKEA
        lda     MTMP2
        ldy     #(LIDXH-OWNOFF)&$FF
        jmp     POKEA
LWPUT:  ldy     #(LWANT-OWNOFF)&$FF
        jsr     POKEA
        lda     LF2
        ora     #LF2_CRS
        sta     LF2
        rts
POKEA:  sty     CBD
        ldy     #0
        sty     CBD+1
        ldx     #0
        ldy     #FB_POKE
        jmp     FBLIT

; CARD -- the scorecard. Over the hole (SELECT there): SELECT or the button
; goes back. Between holes: the button says we have seen it. The stick
; turns to the other nine.
CARD:   lda     PT              ; up or down: play or watch
        and     #IN_UP|IN_DOWN
        beq     CD0
        jmp     CHANGE
CD0:    lda     PT
        and     #IN_LEFT|IN_RIGHT
        beq     CD1
        lda     HEAD+O_ROUND_OF
        cmp     #CARDPER+1
        bcc     CD1
        lda     CPAGE
        eor     #1
        ldy     #(CPAGE-OWNOFF)&$FF
        jsr     POKEA
        lda     #$FF            ; its rows again, and the numbers in them
        sta     MSHOW
        lda     LF2
        ora     #LF2_STATE
        sta     LF2
        jmp     SETICK
CD1:    lda     HFLAGS
        and     #HF_CARD
        beq     CD2
        lda     PT
        and     #IN_FIRE|IN_SELECT
        beq     CD9
        lda     #SN_HOLE
        jmp     GOSCR
CD2:    lda     PT
        and     #IN_FIRE
        beq     CD9
        lda     MSEL
        bmi     CD9
        lda     MYSEAT
        cmp     #$FF
        beq     CD9
        lda     LACT
        bne     CD9
        lda     #ACT_DONE
        sta     LACT
        lda     MSEL
        ora     #SENT
        sta     MSEL
        lda     #$FF
        sta     MSHOW
        lda     #SFX_SELECT
        sta     SNDE
CD9:    rts
CARDPER EQU     9

        INCLUDE "blit.inc"

DSTART:
PHSCR:  DB      SN_WAIT,SN_HOLE,SN_CARD,SN_CARD
ERRMS:  DB      MS_NOROOM,MS_OLD,MS_FULL,MS_CAPS
        INCLUDE "setcnt.inc"
        END
