; watch.inc -- who is watching, in the row (ink 0), for the pages that show
; it: what is kept is what follows "WATCHING: "; a full room's words end
; "S FULL" there.

; w_watch: nothing, if nobody is. Clobbers A, r0, r2, r3, r6.
w_watch:
    mov a,#I_WHITE
    xset INKS
    mov a,#WATCHAT
    call state
    jz wa_x
    xrl a,#53h                  ; S, and a space (ASCII: the wire's)
    jnz wa_list
    mov a,#WATCHAT+1
    call state
    xrl a,#20h
    jnz wa_list
    mov r2,#wa_full&0FFh
    jmp wa_str
wa_list:
    mov r2,#wa_pre&0FFh
    call wa_str
    mov r2,#WATCH&0FFh
    mov r3,#WATCH_LEN
    jmp field
wa_str:                         ; (say.inc's, for here)
    mov a,r2
    movp a,@a
    mov r6,a
    anl a,#7Fh
    call put
    inc r2
    mov a,r6
    jb7 wa_x
    jmp wa_str
wa_x:
    ret
wa_pre:  db "WATCHING:",' '|80h
wa_full: db "THE ROOM IS FUL",'L'|80h
