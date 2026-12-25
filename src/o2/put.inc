; put.inc -- what makes a row of letters, for the pages of the text screens
; (each has it whole, in one of its 256-byte pages): the row is LINEBUF, a
; byte a letter: its glyph, and which of the row's four inks (INKS) in the top
; two bits.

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

; num: the number r3 (r4 its high byte), under 10000, in figures. num8: r3's
; alone. Clobbers A, r0, r3, r4, r6, r7.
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
nu_h2:                          ; (thousands: ten hundreds each)
    mov r0,#0
nu_k:
    mov a,r6
    add a,#100h-10
    jnc nu_k1
    mov r6,a
    inc r0
    jmp nu_k
nu_k1:
    mov a,r6
    mov r4,a
    mov a,r0
    mov r6,a
    call nu_fig
    mov a,r4
    mov r6,a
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

; clear: the row blank, r1 at its start, ink 0. Clobbers A.
clear:
    mov r1,#LINEBUF+WCOLS
    mov a,#G_SPACE
cl_l:
    dec r1
    movx @r1,a
    mov a,r1
    jz cl_x
    mov a,#G_SPACE
    jmp cl_l
cl_x:
    mov r5,#INK0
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

; state: A = byte A of the STATE's head. Clobbers nothing else.
state:
    add a,#ST&0FFh
    FCALL st_get
    ret

; field: r3 letters from offset r2 of page $7, or up to a 0. Clobbers A, r0,
; r2, r3, r6.
field:
    mov a,r2
    FCALL st_get
    jz fd_x
    call letter
    call put
    inc r2
    djnz r3,field
fd_x:
    ret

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

    if LINEBUF<>0
    error "put.inc: LINEBUF is not at 0"
    endif
