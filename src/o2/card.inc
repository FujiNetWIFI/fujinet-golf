; card.inc -- page 12: the scorecard (src/room.c): between two holes, at the
; round's end, or with S in the middle of a hole. The best first; the stick
; goes from the totals to the holes, nine at a time, and down the list:
;
;   AFTER 3 OF 9           PAR    434534544
;   THOM      12  +1       THOM   533......
;   BOT 1     13  +2       BOT 1  434......
;   ...                    ...
;   BUTTON: GO ON
;
; A hole's strokes are red under its par, white, or cyan over it. They are
; kept as 4 bits each, in SCRIPT and on in VHDR, the scores against par in
; MAPXY (dec.inc sb_card, sb_par).

    include "row.inc"
LINES   equ TXROWS-2            ; of players
NINE    equ 9

    PAGE_HEAD
    db e_card&0FFh              ; E_CARD: the phase is PH_CARD or PH_OVER
    db e_peek&0FFh              ; E_PEEK: in the middle of a hole
e_card:
    mov r5,#TX_CARD
    call tx_vars
    jmp c_begin
e_peek:
    FARC PG_THNG,T_BLANK        ; what is on its way into the picture's tables
c_rest:                         ; goes there first
    FARC PG_TEXT,X_SYNC
    FARC PG_NET,N_STEP
    mov r1,#DLEFT
    mov a,@r1
    jz c_r1
    FARC PG_DEC,D_STEP
c_r1:
    clr a
    xset DHOLD
    xget NEVT
    jb2 c_r2                    ; EV_LOST
    mov r1,#DST
    mov a,@r1
    inc a
    jnz c_rest
c_r2:
    mov r5,#TX_CARD
    call tx_vars
    mov a,#1
    xset PEEK
c_begin:
    mov a,#O_PHASE
    call state
    xset PHSV
    call tx_state               ; the card itself was not kept
c_loop:
    jmp tx_pass
tx_went:
    jb2 c_lost                  ; EV_LOST
    jb1 c_lost                  ; EV_ERROR
    jb0 c_state                 ; EV_STATE
c_in:
    xget KEY
    xrl a,#K_CLR
    jz c_clr
    xrl a,#K_CLR!K_ENT
    jz c_btn
    xrl a,#K_ENT!K_S
    jz c_key
    xrl a,#K_S!K_W
    jz c_w
    xget JOYEV
    jb4 c_btn                   ; J_FIRE
    jz c_rows
    call look
c_rows:
    call turns                  ; what the last row says
    call tx_next
    inc a
    jz c_loop
    call c_row
    call tx_row
    jmp c_loop
c_w:
    call c_flip
    jmp c_rows
c_state:
    jmp c_new
c_lost:
    GOTO PG_TITL,E_LOST
c_clr:
    xget PEEK
    jnz c_back
    GOTO PG_TITL,E_LEAVE
c_key:                          ; S: back to the hole we came from
    xget PEEK
    jz c_rows
    jmp c_back
c_btn:
    xget PEEK
    jnz c_back
    xget SAID                   ; seen: once, by a player
    jnz c_rows
    mov a,#O_SEAT
    call state
    jb7 c_rows                  ; (NO_SEAT)
    mov a,#1
    movx @r0,a
    xset SAID
    xorb ROWD,1<<(TXROWS-1)
    mov r2,#ACT_DONE
    call act
    jmp c_rows
c_back:                         ; nothing of its picture was kept
    xorb RHOLD,80h
    clr a
    xset RFLAG
    xset VFLAGS                 ; the scene is gone too: a segment sent before
    GOTO PG_HOLE,E_HOLE         ; the new one must not wait for it

    if $ > 900h
    error "card.inc: page $8 has run out"
    endif

; ===========================================================================
    org 0900h
    include "put.inc"
    if $ > 0A00h
    error "card.inc: page $9 has run out"
    endif

; ===========================================================================
    org 0A00h
    include "pass.inc"

; c_new: a STATE: another phase, or other scores.
c_new:
    call tx_new
    call order
    mov a,#O_PHASE
    call state
    mov r2,a
    jz cn_wait                  ; PH_WAIT
    dec a
    jz cn_play                  ; PH_PLAY
    xget PHSV
    xrl a,r2
    jz cn_x
    mov a,r2                    ; from a hole we looked in from, or the last
    movx @r0,a                  ; card to the final one: another to be told
    clr a
    xset PEEK
    xset SAID
    mov a,#(1<<TXROWS)-1
    xset ROWD
cn_x:
    jmp c_in
cn_play:
    xget PEEK
    jnz cn_x
    call tx_state               ; (where the balls are is not known here)
    GOTO PG_HOLE,E_HOLE
cn_wait:
    GOTO PG_WAIT,E_WAIT

    if $ > 0B00h
    error "card.inc: page $A has run out"
    endif

; ===========================================================================
    org 0B00h
; order: ORD: the seats in use, NPLAY of them, the lowest score first.
; Clobbers A, r0-r7.
order:
    mov r7,#0                   ; so many are in
    mov r6,#0                   ; the seat to put in
or_l:
    mov a,r6
    add a,#SEATFL&0FFh
    FCALL vh_get
    anl a,#SF_USED
    jz or_n
    mov a,r6
    call to_par
    mov r5,a
    mov a,r7                    ; from the last on: over those it beats
    add a,#ORD
    mov r1,a
or_m:
    mov a,r1
    xrl a,#ORD
    jz or_put
    dec r1
    movx a,@r1
    mov r4,a
    call to_par                 ; (each and 80h: signed)
    cpl a
    add a,r5
    jc or_here                  ; it is better: after it
    mov a,r5
    mov r3,a
    mov a,r4
    call to_par
    xrl a,r3
    jz or_here                  ; as good: the lower seat first
    inc r1                      ; one down
    mov a,r4
    movx @r1,a
    dec r1
    jmp or_m
or_here:
    inc r1
or_put:
    mov a,r6
    movx @r1,a
    inc r7
or_n:
    inc r6
    mov a,r6
    xrl a,#SEATS
    jnz or_l
    mov a,r7
    xset NPLAY
    ret

; to_par: A = seat A's score against par, 80h even. Clobbers nothing else.
to_par:
    add a,#MAPXY&0FFh
    FCALL vh_get
    add a,#80h
    ret

; look: the stick: right and left go round the views: the totals, the holes
; nine at a time, and who we are; up and down the list, or on the last of the
; views change that. Clobbers A, r0, r2, r3.
look:
    xget JOYEV
    mov r3,a
    anl a,#J_UP|J_DOWN
    jz lk_side
    xget VIEW
    xrl a,#VYOU
    jz lk_you
    mov a,r3
    jb0 lk_up
    jmp lk_down
lk_side:
    mov a,#O_ROUND_OF           ; so many: the totals, each nine
    call state
    add a,#100h-NINE-1
    mov r2,#2
    jnc lk_1
    inc r2
lk_1:
    xget VIEW
    xch a,r3
    jb3 lk_right                ; J_RIGHT
    mov a,r3
    jz lk_you_v
    xrl a,#VYOU
    jz lk_2
    mov a,r3
    jmp lk_2a
lk_2:
    mov a,r2
lk_2a:
    dec a
    jmp lk_put
lk_you_v:
    mov a,#VYOU
    jmp lk_put
lk_right:
    mov a,r3
    xrl a,#VYOU
    jz lk_0
    mov a,r3
    inc a
    xrl a,r2
    jz lk_you_v
    xrl a,r2
    jmp lk_put
lk_0:
    clr a
lk_put:
    movx @r0,a
lk_all:
    mov a,#(1<<TXROWS)-1
    xset ROWD
lk_x:
    ret
lk_you:                         ; (a press of the stick, not its repeat)
    xget REP
    xrl a,#REP_FIRST
    jnz lk_x
    jmp c_flip
lk_up:
    xget TOP
    jz lk_x
    dec a
    movx @r0,a
    jmp lk_all
lk_down:
    xget NPLAY
    add a,#100h-LINES-1
    jnc lk_x
    mov r2,a                    ; how far down it goes, less one
    xget TOP
    cpl a
    add a,r2
    movx a,@r0
    jc lk_dn
    xrl a,r2
    jnz lk_x
    xrl a,r2
lk_dn:
    inc a
    movx @r0,a
    jmp lk_all

; turns: the last row says two things in turn. Clobbers A, r0-r2.
turns:
    mov r1,#FRAMES
    mov a,@r1
    anl a,#80h
    mov r2,a
    xget HELPT
    xrl a,r2
    jz tu_x
    mov a,r2
    movx @r0,a
    xorb ROWD,1<<(TXROWS-1)|1
tu_x:
    ret

; c_flip: from the card, playing or watching changed: a new seat has not said
; it has seen the card.
c_flip:
    clr a
    xset SAID
    jmp you_flip
    include "you.inc"

    if $ > 0C00h
    error "card.inc: page $B has run out"
    endif

; ===========================================================================
    org 0C00h
; c_row: row RROW of the card in LINEBUF. Clobbers A, r0-r7.
c_row:
    call clear
    mov a,#I_TAN
    mov r2,#I_RED
    mov r3,#I_WHITE
    mov r4,#I_CYAN
    call inks
    xget RROW
    xrl a,#TXROWS-1
    jz cr_foot
    xget VIEW
    xrl a,#VYOU
    jz cr_you
    xget RROW
    jz cr_top
    xget TOP                    ; a player
    mov r2,a
    xget RROW
    dec a
    add a,r2
    mov r2,a
    xget NPLAY
    mov r3,a
    mov a,r2
    cpl a
    add a,r3
    jnc cr_x                    ; there is none
    mov a,r2
    add a,#ORD
    mov r0,a
    movx a,@r0
    mov r4,a                    ; ...the seat
    add a,#SEATINK&0FFh
    movp a,@a
    xset INKS
    mov a,r4
    rl a
    rl a
    rl a
    add a,#NAMES&0FFh
    mov r2,a
    xget VIEW
    jnz cr_holes
    mov r3,#NAME_LEN
    call field
    jmp sums
cr_holes:
    mov r3,#NAME_LEN-2
    call field
    inc r4
    jmp holes
cr_you:
    jmp cy_row
cr_top:
    xget VIEW
    jz cr_when
    mov r2,#s_par&0FFh          ; the holes' pars
    call str
    mov r4,#0
    jmp holes
cr_when:                        ; in turn with the commentary
    xget HELPT
    jz cr_after
    mov a,#TALK&0FFh
    FCALL vh_get
    jz cr_after
    jmp c_talk
cr_after:
    mov a,#O_PHASE
    call state
    xrl a,#PH_OVER
    jz cr_over
    mov r2,#s_after&0FFh
    call str
    mov a,#O_PHASE              ; (the hole the card comes after counts)
    call state
    dec a
    mov r2,a
    mov a,#O_ROUND_AT
    call state
    add a,r2
    mov r3,a
    call num8
    mov r2,#s_of&0FFh
    call str
    mov a,#O_ROUND_OF
    call state
    mov r3,a
    jmp num8
cr_over:
    mov r2,#s_over&0FFh
    jmp str
cr_foot:
    jmp foot
cr_x:
    ret
    if (PH_PLAY<>1)||(PH_CARD<>2)
    error "card.inc: cr_when"
    endif
s_after: db "AFTER",' '|80h
s_of:   db " OF",' '|80h
s_over: db "FINAL SCORE",'S'|80h
s_par:  db "PA",'R'|80h
    include "say.inc"
    include "gseats.inc"

; c_talk: the commentary, the row's.
c_talk:
    mov a,#I_WHITE
    xset INKS
    mov r2,#TALK&0FFh
    mov r3,#TEXT_MIN
ct_l:
    mov a,r2
    FCALL vh_get
    jz ct_x
    call letter
    call put
    inc r2
    djnz r3,ct_l
ct_x:
    ret

    if $ > 0D00h
    error "card.inc: page $C has run out"
    endif


; ===========================================================================
    org 0D00h
; strokes: A = the strokes at hole r3 (from 0) of the card's row r4: 0 the
; pars, then the seats'. Clobbers r0, r2.
strokes:
    mov a,r4                    ; 18 a row, two a byte
    rl a
    rl a
    rl a
    add a,r4
    rl a
    add a,r3
    mov r2,a
    clr c
    rrc a
    add a,#100h-SCRLEN
    jc sk_2
    add a,#(SCRIPT+SCRLEN)&0FFh
    FCALL st_get
    jmp sk_got
sk_2:
    add a,#VHDR&0FFh
    FCALL vh_get
sk_got:
    xch a,r2
    jb0 sk_odd
    mov a,r2
    jmp sk_x
sk_odd:
    mov a,r2
    swap a
sk_x:
    anl a,#0Fh
    ret
    if MAX_HOLES<>18
    error "card.inc: strokes"
    endif

; holes: nine holes of the card's row r4, from the row's 8th letter on.
; Clobbers A, r0-r3, r5-r7.
holes:
    mov r1,#WCOLS-NINE
    xget VIEW                   ; the first of them
    dec a
    jz hs_1
    mov a,#NINE
hs_1:
    mov r3,a
    mov r7,#NINE
hs_l:
    mov a,#O_ROUND_OF
    call state
    cpl a
    add a,r3
    inc a
    jz hs_x                     ; the round has no more
    jc hs_x
    call strokes
    mov r6,a
    mov r5,#INK0
    mov a,r4
    jz hs_fig                   ; (a par)
    mov r5,#INK2
    mov a,r6
    jz hs_none
    mov a,r4                    ; against the par
    mov r2,a
    mov r4,#0
    xch a,r2
    xset TMP0
    call strokes
    mov r2,a
    xget TMP0
    mov r4,a
    mov a,r2
    xrl a,r6
    jz hs_fig
    mov a,r6
    cpl a
    add a,r2
    mov r5,#INK1                ; under it
    jc hs_fig
    mov r5,#INK3
hs_fig:
    mov a,r6
    add a,#100h-10
    mov a,#'+'                  ; (ten and more)
    jc hs_put
    mov a,r6
    jmp hs_put
hs_none:
    mov a,#'.'
hs_put:
    call put
    inc r3
    djnz r7,hs_l
hs_x:
    ret

; sums: seat r4's strokes, and its score against par. Clobbers A, r0-r7.
sums:
    mov r5,#0
    mov r3,#MAX_HOLES
    inc r4
su_l:
    dec r3
    call strokes
    add a,r5
    mov r5,a
    mov a,r3
    jnz su_l
    dec r4
    mov a,r5
    mov r3,a
    mov r1,#WCOLS-5             ; right justified
    add a,#100h-10
    jnc su_1
    dec r1
    add a,#100h-90
    jnc su_1
    dec r1
su_1:
    mov a,r4
    mov r2,a
    mov r5,#INK2
    call num8
    mov a,r2
    add a,#MAPXY&0FFh
    FCALL vh_get
    jmp against

    include "watch.inc"
    if $ > 0E00h
    error "card.inc: page $D has run out"
    endif

; ===========================================================================
    org 0E00h
; against: A, a score against par, to the row's right end: red under it, cyan
; over it. Clobbers A, r0-r7.
against:
    jz ag_even
    mov r5,#INK3
    mov r2,#'+'
    jb7 ag_under
    jmp ag_1
ag_under:
    mov r5,#INK1
    mov r2,#'-'
    cpl a
    inc a
ag_1:
    mov r3,a
    mov r1,#WCOLS-2
    add a,#100h-10
    jnc ag_2
    dec r1
ag_2:
    mov a,r2
    call put
    jmp num8
ag_even:
    mov r1,#WCOLS-1
    mov a,#'E'
    jmp put

; foot: the last row. Clobbers A, r0, r2, r6.
foot:
    xget HELPT
    jnz ft_stick
    xget PEEK
    jnz ft_back
    mov a,#O_SEAT
    call state
    jb7 ft_wait                 ; (NO_SEAT)
    xget SAID
    jnz ft_wait
    mov r2,#s_on&0FFh
    jmp txt
ft_back:
    mov r2,#s_back&0FFh
    jmp txt
ft_wait:
    mov r2,#s_wait&0FFh
    jmp txt
ft_stick:
    xget VIEW
    jnz ft_total
    mov r2,#s_holes&0FFh
    jmp txt
ft_total:
    mov r2,#s_total&0FFh
txt:                            ; (say.inc's, for this page)
    mov a,r2
    movp a,@a
    mov r6,a
    anl a,#7Fh
    call put
    inc r2
    mov a,r6
    jb7 tt_x
    jmp txt
tt_x:
    ret
s_on:   db "BUTTON: GO O",'N'|80h
s_back: db "BUTTON: BAC",'K'|80h
s_wait: db "WAITIN",'G'|80h
s_holes: db "STICK: THE HOLE",'S'|80h
s_total: db "STICK: MOR",'E'|80h

; cy_row: row RROW of the last view: who we are, how to change it, and the
; server's words.
cy_row:
    xget RROW
    xrl a,#4
    jz cy_talk
    xrl a,#4!5
    jz cy_watch
    mov a,#O_SEAT
    call state
    mov r3,#0
    jb7 cy_w                    ; (NO_SEAT)
    jmp cy_1
cy_w:
    mov r3,#1
cy_1:
    xget RROW
    rl a
    add a,r3
    add a,#cy_tab&0FFh
    movp a,@a
    mov r2,a
    jmp txt
cy_talk:
    jmp c_talk
cy_watch:
    jmp w_watch
cy_tab: db s_youp&0FFh, s_youw&0FFh, s_ud&0FFh, s_ud&0FFh, s_towatch&0FFh, s_toplay&0FFh
        db s_nil&0FFh, s_nil&0FFh
s_youp:  db "YOU: PLAYIN",'G'|80h
s_youw:  db "YOU: WATCHIN",'G'|80h
s_ud:    db "STICK UP/DOW",'N'|80h
s_towatch: db "TO WATC",'H'|80h
s_toplay: db "TO PLA",'Y'|80h
s_nil:   db ' '|80h

    if $ > 0F00h
    error "card.inc: page $E has run out"
    endif

    PAGE_TAIL
