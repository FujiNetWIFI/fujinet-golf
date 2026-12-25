; inpoll.inc -- a frame's input, once the picture's last band has run; with
; input.inc (each goes where a page has room for it).

; frame_sync: until the frame's last band has run -- the stretch with no
; band due before the next frame's, where the keyboard scan belongs.
; Clobbers A, r1, r2.
frame_sync:
    mov r1,#QUIET
    mov a,@r1
    mov r2,a
fs_l:
    mov a,@r1
    xrl a,r2
    jz fs_l
    ret

; in_poll: one frame's input, taken after its last band: KEY (K_NONE: none)
; and JOYEV, the stick's directions repeating while held (REP_FIRST frames,
; then every REP_NEXT). in_read: the same, now. Clobbers A, r0-r7, F0.
REP_FIRST equ 18
REP_NEXT  equ 4
in_poll:
    call frame_sync
in_read:
    call key_poll
    call joy_poll
    mov r0,#JOY
    movx a,@r0
    anl a,#J_UP|J_DOWN|J_LEFT|J_RIGHT
    jz ip_x                     ; nothing held
    mov r5,a
    mov r0,#JOYEV
    movx a,@r0
    anl a,#J_UP|J_DOWN|J_LEFT|J_RIGHT
    jnz ip_arm                  ; just pressed: the delay, then repeats
    mov r0,#REP
    movx a,@r0
    dec a
    movx @r0,a
    jnz ip_x
    mov a,#REP_NEXT
    movx @r0,a
    mov r0,#JOYEV
    movx a,@r0
    orl a,r5
    movx @r0,a
ip_x:
    ret
ip_arm:
    mov r0,#REP
    mov a,#REP_FIRST
    movx @r0,a
    ret
