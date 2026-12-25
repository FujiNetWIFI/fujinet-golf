; say.inc -- str, for each 256-byte page that has texts: the text at r2 of its
; own page, from r1 on. Clobbers A, r0, r2, r6.
str:
    mov a,r2
    movp a,@a
    mov r6,a
    anl a,#7Fh
    call put
    inc r2
    mov a,r6
    jb7 st_x
    jmp str
st_x:
    ret
