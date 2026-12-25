; mark.inc -- the ball beside the line picked, for the pages with a list: CUR,
; the line; TOP, the first in the window of LINES rows, the second of the
; screen on.

; mark: the window moved over the line picked, the ball at it. mark_off: no
; ball. Clobbers A, r0-r7.
mark:
    xget CUR
    mov r3,a
    xget TOP
    cpl a
    inc a
    add a,r3                    ; the line's place in the window
    jb7 mk_up
    mov r4,a
    add a,#100h-LINES
    mov a,r4
    jnc mk_at
    mov a,r3                    ; below it
    add a,#100h-(LINES-1)
    movx @r0,a
    mov a,#LINES-1
    jmp mk_at
mk_up:                          ; above it
    mov a,r3
    movx @r0,a
    clr a
mk_at:
    inc a                       ; 32 lines each
    swap a
    rl a
    add a,#Y_PIC
    mov r5,a
mk_put:
    mov r3,#X_MARKED
    FARC PG_TEXT,X_MARK
    ret
mark_off:
    mov r5,#SPR_OFF
    jmp mk_put
    if TXPITCH<>32
    error "mark.inc: the rows"
    endif
