; you.inc -- playing or watching, changed: for the pages of the screens that
; can (with put.inc's state and act).

; you_flip: stand up and watch, or sit down: the next STATE says if there was
; a seat. KHAVE keeps it for a link that drops. Clobbers A, r0, r2.
you_flip:
    mov a,#UI_TICK
    xset SNDQ
    mov a,#O_SEAT
    call state
    jb7 yf_sit                  ; (NO_SEAT)
    mov r2,#ACT_LEAVE
    xget KHAVE
    orl a,#KH_WATCH
    jmp yf_put
yf_sit:
    mov r2,#ACT_SIT
    xget KHAVE
    anl a,#(~KH_WATCH)&0FFh
yf_put:
    movx @r0,a
    jmp act
