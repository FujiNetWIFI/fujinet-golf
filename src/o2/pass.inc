; pass.inc -- a pass of a text screen, for each one's page: the input, the
; link, a row. A pass is a frame, or two where there is much to do.

; tx_pass: the stick and the keyboard (JOYEV, KEY), the link's step; on to the
; page's tx_went, A = what came of it (NEVT). (Not a call: the stack has no
; room for one more.)
tx_pass:
    FARC PG_TEXT,X_IN
    FARC PG_NET,N_STEP
    xget NEVT
    anl a,#EV_LOST
    jnz tp_x
    mov r1,#DLEFT               ; a READ's bytes: decoded
    mov a,@r1
    jz tp_x
    FARC PG_DEC,D_STEP
tp_x:
    xget JOYEV                  ; the stick and its button are heard
    jz tp_n
    mov r2,#UI_TICK
    jb4 tp_f                    ; J_FIRE
    jmp tp_q
tp_f:
    inc r2                      ; UI_SELECT
tp_q:
    mov a,r2
    xset SNDQ
tp_n:
    xget NEVT
    jmp tx_went

; tx_next: A = the next row to write (0FFh: none): it is no more. It stays in
; r5 and RROW. Clobbers r0, r4.
tx_next:
    mov r5,#0FFh
    xget ROWD
    jz tn_x
    mov r4,a
tn_l:                           ; its lowest bit
    inc r5
    mov a,r4
    rrc a
    mov r4,a
    jnc tn_l
    xget ROWD                   ; without it
    mov r4,a
    add a,#0FFh
    anl a,r4
    movx @r0,a
    mov a,r5
    xset RROW
tn_x:
    mov a,r5
    ret

; tx_row: LINEBUF is row RROW. Clobbers A, r0-r7.
tx_row:
    xget RROW
    mov r5,a
    FARC PG_TEXT,X_ROW
    ret

; tx_vars: a screen begins: r5 which. Nothing of the one before it is left,
; every row is to be written. Clobbers A, r0-r5.
tx_vars:
    FARC PG_TEXT,X_ON
    mov r0,#STCH
    mov r2,#INKS-STCH
    clr a
tv_l:
    movx @r0,a
    inc r0
    djnz r2,tv_l
    mov a,#(1<<TXROWS)-1
    xset ROWD
    ret

; tx_state: the STATE whole again: this screen wants what of it was not kept.
; Clobbers A, r0.
tx_state:
    xget RHOLD                  ; (unless everything is owed already)
    jb7 ts_x
    orl a,#80h
    movx @r0,a
    mov a,#RESYNC_STATE
    xset RFLAG
ts_x:
    ret

; tx_new: A not 0 if a STATE that came has changed what is shown: every row
; again. Clobbers r0.
tx_new:
    xget STCH
    jz tw_x
    clr a
    movx @r0,a
    mov a,#(1<<TXROWS)-1
    xset ROWD
tw_x:
    ret

; host: A = 0 if we are the host. Clobbers r2.
host:
    mov a,#O_SEAT
    call state
    jb7 ho_x                    ; (NO_SEAT)
    mov r2,a
    mov a,#O_HOST
    call state
    xrl a,r2
ho_x:
    ret

; act: action r2 with r3 and r4 is due. Clobbers A, r0.
act:
    mov a,r2
    xset AACT
    mov a,r3
    xset AARG1
    mov a,r4
    xset AARG2
    xorb TXF,TX_ACT
    ret
