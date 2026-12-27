; words.inc -- page 6: the two rows of words under the picture, by farcall
; (W_*). The server's internal/o2 has the same in Go (screen.go, where they
; are drawn as they look); the tables are made from it.
;
; A row is made in LINEBUF, a byte a letter: its glyph, and which of the
; row's four inks (INKS) in the top two bits; then lb_out makes the quads'
; registers of it. Strings here are glyphs (gfont.inc), the last with bit 7.

    include "row.inc"

    PAGE_HEAD
    db e_row0&0FFh              ; W_ROW0: the hole, its par, the clock, the
    db e_row1&0FFh              ; wind; W_ROW1: the shot
    db e_line&0FFh              ; W_LINE: LINEBUF is row r2, no arrow
e_row0:
    jmp w_row0
e_row1:
    jmp w_row1
e_line:
    mov a,r2
    jz ln_0
    jmp w1_out
ln_0:
    call no_arrow
    jmp w0_out

; put: A, a glyph, in ink r5, to the row at r1, if it has the room.
; Clobbers r0.
put:
    orl a,r5
    mov r0,a
    mov a,r1
    add a,#100h-(LINEBUF+WCOLS)
    jc pu_x
    mov a,r0
    movx @r1,a
pu_x:
    inc r1
    ret

; num: the number r3 (r4 its high byte) in figures. Clobbers A, r0, r3, r4,
; r6, r7.
num8:
    mov r4,#0
num:
    mov r7,#0                   ; (nothing written yet)
    mov r6,#0
nu_h:                           ; hundreds
    mov a,r4
    jnz nu_h1
    mov a,r3
    add a,#100h-100
    jnc nu_h2
nu_h1:
    mov a,r3
    add a,#100h-100
    mov r3,a
    jc nu_h3
    dec r4
nu_h3:
    inc r6
    jmp nu_h
nu_h2:
    call nu_fig
    mov r6,#0
nu_t:
    mov a,r3
    add a,#100h-10
    jnc nu_t2
    mov r3,a
    inc r6
    jmp nu_t
nu_t2:
    call nu_fig
    mov a,r3
    jmp put
nu_fig:                         ; r6, unless it is a leading 0
    mov a,r6
    orl a,r7
    jz nu_x
    mov r7,#80h
    mov a,r6
    jmp put
nu_x:
    ret

; clear: the row blank. Clobbers A, r1, r2.
clear:
    mov r1,#LINEBUF
    mov r2,#WCOLS
    mov a,#G_SPACE
cl_l:
    movx @r1,a
    inc r1
    djnz r2,cl_l
    ret

; inks: the row's: A, r2, r3, r4 (I_*). Clobbers r0.
inks:
    mov r0,#INKS
    movx @r0,a
    inc r0
    mov a,r2
    movx @r0,a
    inc r0
    mov a,r3
    movx @r0,a
    inc r0
    mov a,r4
    movx @r0,a
    ret

; state: A = byte A of the STATE's head.
state:
    add a,#ST&0FFh
    FCALL st_get
    ret

; eighth: the STATE's byte A, a direction in sixteenths, in eighths.
eighth:
    call state
    inc a
    clr c
    rrc a
    anl a,#7
    ret

    if $ > 900h
    error "words.inc: page $8 has run out"
    endif
    if (LINEBUF<>0)
    error "words.inc: LINEBUF is not at 0"
    endif

; ===========================================================================
    org 0900h
; w_row0: H12 P5 WIND >12, or on a green its fall, >2.5; the shot clock in
; place of the word while it runs. Clobbers A, r0-r7.
w_row0:
    call clear
    mov a,#I_TAN
    mov r2,#I_RED
    mov r3,#I_CYAN
    mov r4,#I_WHITE
    call inks
    mov r1,#LINEBUF
    mov r5,#INK0
    mov a,#'H'
    call put
    mov a,#O_HOLE
    call num_st
    mov r1,#LINEBUF+4
    mov a,#'P'
    call put
    mov a,#O_PAR
    call num_st
    mov a,#O_UNIT               ; r2: how much, by which byte
    call state
    mov r2,#O_WIND_MPH
    jz w0_much
    mov r2,#O_FALL_PCT
w0_much:
    mov r1,#LINEBUF+7
    mov a,#O_CLOCK
    call state
    mov r3,a
    inc a
    jz w0_word                  ; (none)
    mov a,#O_SUB
    call state
    xrl a,#SS_AIM
    jnz w0_word
    mov r5,#INK1
    call num8
    mov a,#'S'
    call put
    jmp w0_num
w0_word:
    mov a,r2
    call state
    jz w0_num
    mov r5,#INK2
    mov a,r2
    xrl a,#O_FALL_PCT
    jz w0_fall
    mov a,#s_wind&0FFh
    jmp w0_put
w0_fall:
    mov a,#s_fall&0FFh
w0_put:
    call str
w0_num:
    mov r1,#LINEBUF+12
    mov r5,#INK3
    mov a,r2
    call state
    jz w0_none
    mov r3,a
    mov a,r2
    xrl a,#O_FALL_PCT
    jnz w0_mph
    mov r6,#0                   ; tenths
w0_t:
    mov a,r3
    add a,#100h-10
    jnc w0_t2
    mov r3,a
    inc r6
    jmp w0_t
w0_t2:
    mov a,r3
    mov r2,a
    mov a,r6
    mov r3,a
    call num8
    mov a,#'.'
    call put
    mov a,r2
    call put
    mov r2,#O_FALL_PCT
    jmp w0_arrow
w0_mph:
    call num8
w0_arrow:
    dec r2                      ; (its direction's byte is the one before)
    mov a,r2
    call eighth
    call arrow
    jmp w0_out
w0_none:
    mov a,r2
    xrl a,#O_FALL_PCT
    jz w0_flat
    mov a,#s_calm&0FFh
    jmp w0_calm
w0_flat:
    mov a,#s_flat&0FFh
w0_calm:
    call str
    call no_arrow
w0_out:
    mov a,#WORDS1&0FFh
    mov r5,#Y_WORD0
    mov r7,#(100h-Y_WORD0/2)&0FFh
    jmp lb_out

    if (O_WIND_DIR<>O_WIND_MPH-1)||(O_FALL_DIR<>O_FALL_PCT-1)
    error "words.inc: the directions"
    endif
s_wind: db "WIN",'D'|80h
s_fall: db "FAL",'L'|80h
s_calm: db "CAL",'M'|80h
s_flat: db "FLA",'T'|80h
s_map:  db "THE HOL",'E'|80h
s_pwr:  db "PWR",' '|80h
s_ft:   db "F",'T'|80h

; num_st: the STATE's byte A in figures.
num_st:
    call state
    mov r3,a
    jmp num8

; str: the string at offset A of this page. Clobbers A, r0, r6, r7.
str:
    mov r7,a
st_l:
    mov a,r7
    movp a,@a
    mov r6,a
    anl a,#7Fh
    call put
    inc r7
    mov a,r6
    jb7 st_x
    jmp st_l
st_x:
    ret

    if $ > 0A00h
    error "words.inc: page $9 has run out"
    endif

; ===========================================================================
    org 0A00h
; w_row1: whose shot, or what the last one did. Clobbers A, r0-r7.
w_row1:
    call clear
    xget VFLAGS
    jb2 w1_map
    xget PMODE
    add a,#100h-PM_UP
    jc w1_power
    xget MSGT
    jz w1_nomsg
    mov a,#TALK&0FFh            ; the commentary has the result's place,
    FCALL vh_get                ; unless the row is ours
    jnz w1_said
    jmp w1_msg
w1_said:
    xget PMODE
    jnz w1_ours
    mov a,#I_WHITE
    xset INKS
    mov r1,#LINEBUF
    mov r5,#INK0
    mov r2,#TALK&0FFh
    mov r3,#TEXT_MIN
w1_talk:
    mov a,r2
    FCALL vh_get
    jz w1_said_
    call letter
    call put
    inc r2
    djnz r3,w1_talk
w1_said_:
    jmp w1_mid
w1_nomsg:
    xget PMODE
    jnz w1_ours
    mov a,#O_SUBJECT
    call state
    jb7 w1_go
    jmp w1_other
w1_map:                         ; the hole from above
    mov a,#I_WHITE
    call inks
    mov r1,#LINEBUF
    mov r5,#INK0
    mov a,#s_map&0FFh
    call str
    mov r1,#LINEBUF+12
    mov a,#O_YARDS
    call num16
    mov a,#'Y'
    call put
w1_go:
    jmp w1_out
w1_power:                       ; the gauge is up: 1W 250Y PWR 85
    call club
    mov r1,#LINEBUF+8
    mov r5,#INK1
    mov a,#s_pwr&0FFh
    call str
    xget LEVEL
    mov r3,a
    call num8
    jmp w1_out
w1_ours:                        ; our shot: 1W 250Y 412Y FWY
    call club
    mov r1,#LINEBUF+8
    mov r5,#INK1
    call dist
    mov a,#O_UNIT
    call state
    jnz w1_go
    call lie
    jmp w1_out

; club: the club in hand and what it carries; the inks. Clobbers A, r0-r4,
; r6, r7.
club:
    call lie_ink
    mov r3,a
    mov a,#I_CYAN
    mov r2,#I_WHITE
    call inks
    mov r1,#LINEBUF
    mov r5,#INK0
    xget CLUB
    mov r2,a
    call club_nm
    inc r1
    mov a,r2
    xrl a,#PUTTER
    jz cb_putt
    mov a,r2
    call club_yd
    mov r3,a
    call num8
    mov a,#'Y'
    jmp put
cb_putt:
    mov a,#O_PUTT_FT
    call num_st
    mov a,#s_ft&0FFh
    jmp str

; dist: the way to the pin. Clobbers A, r0, r3, r4, r6, r7.
dist:
    mov a,#O_DIST
    call num16
    mov a,#O_UNIT
    call state
    jnz ds_ft
    mov a,#'Y'
    jmp put
ds_ft:
    mov a,#s_ft&0FFh
    jmp str

; num16: the two bytes at A of the STATE in figures.
num16:
    mov r3,a
    inc a
    call state
    mov r4,a
    mov a,r3
    call state
    mov r3,a
    jmp num

; lie: the lie's word, in ink 2. Clobbers A, r0, r1, r5-r7.
lie:
    mov a,#O_LIE
    call state
    mov r6,a
    add a,#100h-N_LIES
    jc li_x
    mov r1,#LINEBUF+13
    mov r5,#INK2
    mov a,r6
    jmp lie_nm
li_x:
    ret

    if $ > 0B00h
    error "words.inc: page $A has run out"
    endif

; ===========================================================================
    org 0B00h
; w1_other: another's shot: THOM    142Y RGH.
w1_other:
    mov r4,a
    call seat_ink
    mov r2,a
    call lie_ink
    mov r3,a
    mov a,r2
    mov r2,#I_WHITE
    call inks
    mov r1,#LINEBUF
    mov r5,#INK0
    mov a,r4
    call name
    mov r1,#LINEBUF             ; how far, twice: the first time to see how
    mov r5,#INK1                ; long it is
    mov r2,#4
w1_len:
    mov a,#O_DIST+1
    call state
    jnz w1_3
    mov a,#O_DIST
    call state
    mov r3,a
    add a,#100h-100
    jc w1_3
    mov a,r3
    add a,#100h-10
    jc w1_2
    inc r2
w1_2:
    inc r2
w1_3:
    mov a,#O_UNIT
    call state
    jz w1_4
    dec r2
w1_4:
    mov a,r2
    add a,#LINEBUF+4            ; (it ends at column 12)
    mov r1,a
    call dist
    call lie
    jmp w1_out

; name: seat A's. Clobbers A, r0, r2-r4, r6.
name:
    rl a
    rl a
    rl a
    add a,#NAMES&0FFh
    mov r2,a
    mov r3,#NAME_LEN
nm_l:
    mov a,r2
    FCALL st_get
    jz nm_x
    call letter
    call put
    inc r2
    djnz r3,nm_l
nm_x:
    ret

; w1_msg: what the last shot did, in the middle: FAIRWAY 235Y.
w1_msg:
    mov a,#O_MSG_SEAT
    call state
    anl a,#7
    call seat_ink
    call inks
    mov r1,#LINEBUF
    mov r5,#INK0
    mov a,#O_MSG
    call state
    mov r2,a
    call msg
    mov a,r2                    ; how far, for those that say it
    add a,#100h-8
    jc w1_mid
    mov a,r2
    call yards
    jz w1_mid
    mov a,#O_MSG_VAL
    call state
    mov r3,a
    mov a,#O_MSG_VAL+1
    call state
    orl a,r3
    jz w1_mid
    inc r1
    mov a,#O_MSG_VAL
    call num16
    mov a,#'Y'
    call put
w1_mid:
    mov a,r1                    ; r1 is its length: along by half of what is
    cpl a                       ; left
    add a,#WCOLS+1
    clr c
    rrc a
    jz w1_out
    mov r2,a
    mov r0,#LINEBUF+WCOLS-1     ; from the end
    mov a,r0
    cpl a
    add a,r2
    cpl a
    mov r1,a
w1_mv:
    movx a,@r1
    movx @r0,a
    dec r0
    mov a,r1
    jz w1_pad
    dec r1
    jmp w1_mv
w1_pad:
    mov a,#G_SPACE
w1_p1:
    movx @r0,a
    dec r0
    djnz r2,w1_p1
w1_out:
    mov a,#WORDS2&0FFh
    mov r5,#Y_WORD1
    mov r7,#(100h-Y_WORD1/2)&0FFh
    jmp lb_out

    if $ > 0C00h
    error "words.inc: page $B has run out"
    endif

; ===========================================================================
    org 0C00h
; lb_out: the row as four quads at offset A of page $5, line r5 (r7: 256 -
; half of it): Y, X, then their letters, every other one, as pointer and
; control. Clobbers A, r0-r7.
lb_out:
    mov r2,#WORDS1>>8
    FCALL poke_at
    mov r3,#0                   ; the quad
lo_q:
    mov a,r5
    call out
    mov a,r3                    ; it begins at column 0, 1, 8, 9
    add a,#qcols&0FFh
    movp a,@a
    mov r1,a
    rl a
    rl a
    rl a
    add a,#X_WORDS
    call out
    mov r4,#4
lo_l:
    movx a,@r1                  ; pointer: the glyph times 8 less half the
    rl a                        ; line, 9 bits: the last in control bit 0
    rl a
    mov r6,a                    ; (bits 0, 1: the ink)
    rl a
    mov r2,a
    anl a,#1                    ; bit 5 of the glyph
    mov r0,a
    mov a,r2
    anl a,#0F8h
    add a,r7
    jc lo_1
    xch a,r0
    xrl a,#1
    xch a,r0
lo_1:
    mov r2,a
    mov a,r0
    xch a,r2
    call out                    ; (r2: bit 8)
    mov a,r6
    anl a,#3
    add a,#INKS
    mov r0,a
    movx a,@r0
    orl a,r2
    call out
    inc r1
    inc r1
    djnz r4,lo_l
    inc r3
    mov a,r3
    jb2 lo_x
    jmp lo_q
lo_x:
    ret
out:
    mov r0,#FN_W_REGDATA
    movx @r0,a
    ret
qcols:  db LINEBUF, LINEBUF+1, LINEBUF+8, LINEBUF+9

; arrow: the arrow of direction A. no_arrow: none. Clobbers A, r0-r2, r6.
arrow:
    rl a
    rl a
    rl a
    add a,#ARROWS&0FFh
    mov r6,a
    mov r2,#ARROW>>8
    mov a,#ARROW&0FFh
    FCALL poke_at
    mov r0,#FN_W_REGDATA
    mov a,#Y_WORD0
    movx @r0,a
    mov a,#X_ARROW
    movx @r0,a
    mov a,#A_WHITE
    movx @r0,a
    mov r2,#8
ar_l:
    mov a,r6
    movp a,@a
    movx @r0,a
    inc r6
    djnz r2,ar_l
    ret
no_arrow:
    mov r2,#ARROW>>8
    mov a,#ARROW&0FFh
    FCALL poke_at
    mov a,#SPR_OFF
    jmp out
    include "garrows.inc"
    if $ > 0D00h
    error "words.inc: page $C has run out"
    endif

; ===========================================================================
    org 0D00h
; msg: message A's words. Clobbers A, r0, r6, r7.
msg:
    add a,#MSGSO&0FFh
    movp a,@a
    add a,#MSGS&0FFh
    mov r7,a
ms_l:
    mov a,r7
    movp a,@a
    mov r6,a
    anl a,#7Fh
    call put
    inc r7
    mov a,r6
    jb7 ms_x
    jmp ms_l
ms_x:
    ret
; yards: A not 0 if message A (under 8) says how far.
yards:
    add a,#ybits&0FFh
    movp a,@a
    anl a,#MSGYARDS
    ret
ybits:  db 1, 2, 4, 8, 10h, 20h, 40h, 80h
; seat_ink: A = seat A's ink.
seat_ink:
    add a,#SEATINK&0FFh
    movp a,@a
    ret
    include "gmsgs.inc"
    if $ > 0E00h
    error "words.inc: page $D has run out"
    endif

; ===========================================================================
    org 0E00h
; letter: A, a name's letter in ASCII, as the font has it. Clobbers r6.
letter:
    mov r6,a
    anl a,#7Fh
    add a,#100h-20h
    jnc lt_0                    ; (a control: a space)
    jb6 lt_low
lt_1:
    add a,#CHARS&0FFh
    movp a,@a
    ret
lt_low:                         ; 60h on: a small letter
    add a,#100h-20h
    jmp lt_1
lt_0:
    mov a,#G_SPACE
    ret
    include "gchars.inc"

; club_nm: club A's two letters. Clobbers A, r0, r7.
club_nm:
    rl a
    add a,#CLUBNM&0FFh
    mov r7,a
    movp a,@a
    call put
    inc r7
    mov a,r7
    movp a,@a
    anl a,#7Fh
    jmp put
; club_yd: A = what it carries.
club_yd:
    add a,#CLUBYD&0FFh
    movp a,@a
    ret
; lie_nm: lie A's three letters. Clobbers A, r0, r6, r7.
lie_nm:
    mov r7,a
    rl a
    add a,r7
    add a,#LIENM&0FFh
    mov r7,a
    mov r6,#3
ln_l:
    mov a,r7
    movp a,@a
    anl a,#7Fh
    call put
    inc r7
    djnz r6,ln_l
    ret
; lie_ink: A = the ink the ball's lie is written in. Clobbers r0.
lie_ink:
    mov a,#O_LIE
    call state
    anl a,#7
    add a,#LIEINK&0FFh
    movp a,@a
    ret
    include "gyards.inc"
    include "gclubs.inc"
    db 0,0,0                    ; (lies 5-7: there are none)
    if $ > 0F00h
    error "words.inc: page $E has run out"
    endif

    PAGE_TAIL
