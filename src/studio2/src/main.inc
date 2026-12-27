; main.inc -- the start and the main loop (src/main.c), after
; FujiBarrage's.

; ---- start --------------------------------------------------------------------
        RFIT    30
main:   LDI     HI(RAMVARS)
        PHI     RA
        LDR     R8, V_APP               ; our RAM: zeros, up to the stack
mn1:    LDI     0
        STR     R8
        INC     R8
        GHI     R8
        XRI     HI(STKLOW)
        BNZ     mn1
mn2:    LDI     0
        STR     R8
        INC     R8
        GLO     R8
        XRI     LO(STKLOW)
        BNZ     mn2
        FJMP    start

        RFIT    147
start:  PEEK    FN_MAGIC                ; a FujiNet cart, protocol 2?
        XRI     'F'
        BNZ     st_nocart
        PEEK    FN_MAGIC+1
        XRI     'N'
        BNZ     st_nocart
        PEEK    FN_PROTOVER
        SMI     2
        BNF     st_nocart
        GLO     RE
        PUTV    LASTRE
        FJMP    boot
st_nocart:
        OPN     TOP_CLS
        PARS
        P       4
        P       50
        P       TM_SET
        P       'N'
        P       'E'
        P       'E'
        P       'D'
        P       'S'
        P       ' '
        P       'F'
        P       'U'
        P       'J'
        P       'I'
        P       'N'
        P       'E'
        P       'T'
        GOP     TOP_PTEXT
st4:    BR      st4

; ---------------------------------------------------------------------------
; boot -- the rigs' scenes; the cart's images; the appkeys; the title and a
;   name if the lobby gave us none (kept); then the room it gave us, or the
;   rooms (src/main.c).
; ---------------------------------------------------------------------------
SH_NONE EQU     0               ; SHOWS: the screen up
SH_WAIT EQU     1
SH_HOLE EQU     2
SH_CARD EQU     3

        RFIT    78
boot:   OPN     TOP_CLS
        SETV    KEV, NONE
        SETV    KLAST, NONE
        SETV    MYSEAT, NONE
        SETV    DRAWB, NONE
        FCALL   gfx_init
        IF      TEST
        FCALL   t_check
        BZ      bt5
        FJMP    t_scene
        ENDIF
bt5:    FCALL   ak_load
        GETV    MYNAME
        BZ      bt6
        GETV    SRVTBL
        BNZ     bt7
bt6:    FCALL   title
        GETV    MYNAME
        BNZ     bt7
        FCALL   name_entry
        FCALL   ak_save_name
bt7:    FJMP    top

; gfx_init: the images that never change: the empty gauge, the things that
;   stand on the picture.
        RFIT    172
gfx_init:
        SETV    T0, IM_GOLF
        SETV    T1, IM_N
        LDR     R8, GOLFER0
        FCALL   img_load
        SETV    T0, IM_GAUGE            ; (rows 4 to 94: no headers)
        SETV    T1, 20
        LDR     R8, GAUGE0+GTOPROW
gfi1:   PARS
        GETV    T0
        PD
        P       8
        GETV    T1
        PLO     R9
        PD
gfi2:   LDA     R8
        PD
        DEC     R9
        GLO     R9
        BNZ     gfi2
        GOP     TOP_IMAGE
        SETV    T1, 24
        INCV    T0
        XRI     IM_GROW
        BZ      gfi3
        XRI     IM_GROW!(IM_GROW-1)
        BNZ     gfi1
        SETV    T1, 23
        BR      gfi1
gfi3:
        SETV    T2, 0                   ; the wind's arrows
        LDR     R8, ARROWS
gfi5:   PARS                            ; (drawn small: rows 1 3 5 7 9 show)
        GETV    T2
        ORI     80H
        PD
        LDI     5
        PLO     R9
gfi4:   P       0
        LDA     R8
        PD
        DEC     R9
        GLO     R9
        BNZ     gfi4
        P       0
        P       0
        GOP     TOP_GLYPH
        INCV    T2
        XRI     8
        BNZ     gfi5
        FRET

; ---- the rooms, when no room is known (src/menus.c room_list) ------------------
        RFIT    66
top:    OPN     TOP_SPRHIDE
        HOLD0
        GETV    SRVTBL
        BZ      tp1
        FJMP    room
tp1:    SETV    MSGID, M_CONN
        FCALL   msg_show
        FCALL   sock_open
        BNZ     tpna
        FCALL   ninit
        FCALL   rooms
        BZ      tpna
        FJMP    room
tpna:   LDI     M_NOANS                 ; (no room to forget)
        FJMP    tfail

; ---- in a room (src/main.c play_room) --------------------------------------------
        RFIT    72
room:   GETV    ASKED                   ; PLAY or WATCH: once (a link that
        BNZ     rmm0                    ;  dropped comes back as it was)
        FCALL   sock_close
        FCALL   ask_play
        BNZ     rma1
        FCALL   ak_clear_room           ; back
        FJMP    top
rma1:   SETV    ASKED, 1
rmm0:   FCALL   ak_save_room
        SETV    MSGID, M_JOIN
        FCALL   msg_show
        GETV    NLINK
        ANI     NL_LINK
        BNZ     rmm1
        FCALL   sock_open
        BZ      rmm1
        FJMP    tnoans
rmm1:   FCALL   nhello                  ; the link's counters, ST zeroed, HELLO
room2:  SETV    SHOWS, SH_NONE          ; (the test scenes come in here)
        SETV    LEAVET, 0
        FJMP    mainlp

; a pass in a room: the frame, the keys, the link's step; the screen the
; state's phase wants, picked only at a commit; the screen's pass.
        RFIT    223
mainlp: FCALL   frame
        FCALL   in_poll
        GETV    KNEW                    ; the presses this pass has
        PUTV    KNOW
        SETV    KNEW, 0
        GETV    KNEW+1
        PUTV    KNOW+1
        SETV    KNEW+1, 0
        FCALL   nstep                   ; NEVT
        GETV    NEVT
        ANI     EV_ERROR
        BZ      ml0
        FJMP    terr
ml0:    GETV    NEVT
        ANI     EV_LOST
        BZ      ml0a
        FJMP    tlost
ml0a:   GETV    NEVT
        ANI     EV_NOANS
        BZ      ml1
        FJMP    tnoans
ml1:    KEYP    0                       ; 0: back, or out of the room
        BZ      ml2
        FCALL   esc
        BZ      ml2
        FJMP    tleave
ml2:    GETV    NLINK                   ; no state yet, or not the words it is
        ANI     NL_HEARD                ;  told in: nothing to show
        BZ      mlend
        FCALL   cat_check
        GETV    CATOK
        BZ      mlend
        GETS    O_PHASE                 ; the screen it wants
        ANI     3
        ADI     LO(SCRFOR)
        PLO     R8
        LDI     HI(SCRFOR)
        ADCI    0
        PHI     R8
        LDN     R8
        PLO     R9
        STR     R2
        GETV    SHOWS
        XOR
        BNZ     ml5
        GLO     R9                      ; (the scorecard again: the last one)
        XRI     SH_CARD
        BNZ     ml6
        GETS    O_PHASE
        STR     R2
        GETV    SHPH
        XOR
        BZ      ml6
ml5:    GLO     R9                      ; another screen: drawn afresh
        PUTV    SHOWS
        GETS    O_PHASE
        PUTV    SHPH
        SETV    KEV, NONE               ; (a key before it isn't the new screen's)
        SETV    KNOW, 0
        SETV    KNOW+1, 0
        LDI     0
        FCALL   scr_call
        BR      ml7
ml6:    GETV    NEVT                    ; the same: the new state on it
        ANI     EV_STATE
        BZ      ml7
        LDI     2
        FCALL   scr_call
ml7:    FCALL   ml_text
        LDI     4                       ; and its pass
        FCALL   scr_call
mlend:  FJMP    ml_end

; ml_text: words came: the screen's place for them.
        RFIT    14
ml_text:
        GETV    NEVT
        ANI     EV_TEXT
        BZ      mtx9
        LDI     6
        FJMP    scr_call
mtx9:   FRET

        RFIT    36
ml_end: GETV    SEGRDY                  ; a shot with no hole on the screen
        BZ      mle1                    ;  (we came in late): seen
        GETV    SHOWS
        XRI     SH_HOLE
        BZ      mle1
        FCALL   ndone
mle1:   INCV    PASSES                  ; (the rigs count the passes)
        BNZ     mle2
        INCV    PASSES+1
mle2:   FJMP    mainlp

; esc: 0 pressed: D = 0 if it closed something on the hole, or was its first
;   press there (a round isn't left by a slip of the thumb).
        RFIT    34
esc:    GETV    SHOWS
        XRI     SH_HOLE
        BNZ     esc1
        FCALL   pl_esc
        BNZ     esc0
        GETV    LEAVET
        BNZ     esc1
        SETV    LEAVET, LEAVE_J
        FCALL   msg_row
esc0:   LDI     0
        FRET
esc1:   LDI     1
        FRET

; scr_call: entry D (0 enter, 2 state, 4 pass, 6 words) of the screen SHOWS.
        RFIT    53
scr_call:
        STR     R2
        GETV    SHOWS
        SHL
        SHL
        SHL
        ADD
        ADI     LO(SCRTAB-8)            ; 8 (SHOWS - 1) + D
        PLO     R8
        LDI     HI(SCRTAB-8)
        ADCI    0
        PHI     R8
        LDA     R8
        PHI     R9
        LDN     R8
        PLO     R9
        ICALL
        FRET

; by phase: the screen; by screen: its enter, state, pass, words
SCRFOR: DB      SH_WAIT, SH_HOLE, SH_CARD, SH_CARD
SCRTAB: DW      wt_enter, wt_state, wt_pass, wt_text
        DW      pl_enter, pl_state, pl_pass, pl_text
        DW      card_enter, card_draw, card_pass, card_text

; ---- leaving and failing --------------------------------------------------------
; the server said no (the room forgotten)
        RFIT    168
terr:   GETV    NERR
        XRI     ERR_VERSION
        BNZ     te1
        LDI     M_VERSION+80H
        BR      tfail
te1:    GETV    NERR
        XRI     ERR_CAPS
        BNZ     te2
        LDI     M_CAPS+80H
        BR      tfail
te2:    GETV    NERR
        XRI     ERR_FULL
        BNZ     te3
        LDI     M_FULL+80H
        BR      tfail
te3:    LDI     M_NOROOM+80H
        BR      tfail
; the link went: say so, then join again (the room kept)
tlost:  LDI     M_LOST
        BR      tfail
; 0: give the seat up, BYE (a few passes to get it out), close
tleave: GETV    NLINK
        ANI     NL_JOINED
        BZ      tlv1
        SETV    ANARG, 0
        LDI     ACT_LEAVE
        FCALL   act_q
tlv1:   GETV    TXF
        ORI     TX_BYE
        STR     RA
        SETV    MRC, 60
tlv2:   FCALL   frame
        FCALL   nstep
        GETV    TXF
        BNZ     tlv3
        GETV    NKIND
        BZ      tlv4
tlv3:   VAR     MRC
        LDN     RA
        SMI     1
        STR     RA
        BNZ     tlv2
tlv4:   LDI     M_QUIET+80H
        BR      tfail
; no answer: give the room up
tnoans: LDI     M_NOANS+80H
; tfail: the socket closed, message D (b7: the room forgotten too), then
; the rooms again.
tfail:  PUTV    MSGID
        GETV    FLAGS                   ; (a test scene is over too)
        ANI     0FFH-FL_TEST
        STR     RA
        SETV    SHOWS, SH_NONE
        OPN     TOP_SPRHIDE
        FCALL   sock_close
        GETV    MSGID
        ANI     7FH
        XRI     M_QUIET
        BZ      tf0
        FCALL   msg_wait
tf0:    GETV    MSGID
        ANI     80H
        BZ      tf1
        FCALL   ak_clear_room
tf1:    FJMP    top

; ---------------------------------------------------------------------------
; frame -- wait for the ISR's frame count (RE) to move; DT = the jiffies
;   since the last pass (at most 8: a longer stall is not caught up),
;   JIFFY += DT; the sounds go on.
; ---------------------------------------------------------------------------
        RFIT    49
frame:  VAR     LASTRE
frm1:   GLO     RE
        SEX     RA
        SM                              ; RE.0 - LASTRE
        SEX     R2
        BZ      frm1
        SMI     9
        BNF     frm2
        LDI     0FFH                    ; more than 8: 8
frm2:   ADI     9
        PUTV    DT
        GLO     RE
        PUTV    LASTRE
        GETV    DT
        STR     R2
        GETV    JIFFY
        ADD
        STR     RA
        INC     RA
        LDN     RA
        ADCI    0
        STR     RA
        FJMP    snd_tick
