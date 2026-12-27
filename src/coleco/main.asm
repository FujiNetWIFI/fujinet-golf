; main.asm -- the program (src/main.c's part): the lobby's keys say who we
; are and which room; without them, the title, the name and the list of
; rooms. In a room the server's STATE says which screen to show.

        defc    JOIN_WAIT = 900         ; frames for the first STATE before giving up
        defc    S_NONE = 0              ; the screens of a room
        defc    S_WAIT = 1
        defc    S_PLAY = 2
        defc    S_CARD = 3

main:   call    cart
        call    akload
        ld      a,(myname)
        or      a
        jr      z,mn_title
        ld      a,(srvtbl)
        or      a
        jr      nz,mn_loop
mn_title:
        call    title
        ld      a,(myname)
        or      a
        jr      nz,mn_loop
        call    name_entry
        call    savenm
mn_loop:
        ld      a,(srvtbl)
        or      a
        jr      nz,mn_room
        xor     a
        ld      (roomask),a
        call    room_list
        push    af
        call    nclose
        pop     af
        or      a
        jr      nz,mn_save
        call    title                   ; no rooms, or '*': the title
        jr      mn_loop
mn_save:
        call    saveroom
        jr      mn_loop
mn_room:
        ld      a,(roomask)             ; (once: a link that dropped comes back as it was)
        or      a
        jr      nz,mn_in
        call    ask_play
        or      a
        jr      z,mn_back
        ld      (roomask),a
mn_in:  call    play_room
        or      a
        jr      nz,mn_loop              ; (the link dropped: the room again)
mn_back:
        call    clrroom
        jr      mn_loop

; cart: the FujiNet cartridge: 'F', 'N', a protocol (it may take a moment to
; paint its mailbox). Without one: say so, and stop.
cart:   ld      b,120
ct_1:   push    bc
        ld      a,(FNMAGF)
        cp      'F'
        jr      nz,ct_2
        ld      a,(FNMAGN)
        cp      'N'
        jr      nz,ct_2
        ld      a,(FNPVER)
        cp      1
        jr      c,ct_2
        pop     bc
        ret
ct_2:   call    wait1
        pop     bc
        djnz    ct_1
        ld      hl,s_needs
        ld      de,s_none
        ld      b,1
        call    message
ct_3:   halt
        jr      ct_3
s_needs: defb   "NEEDS A FUJINET CARTRIDGE", 0

; play_room: play in srvtbl. A = 1: come back to it (the link dropped); 0:
; we left, or it would not have us.
play_room:
        ld      hl,s_joining
        ld      de,srvtbl
        ld      b,1
        call    message
        call    nopen
        or      a
        jr      nz,pr_0
pr_noans:
        call    nclose
        ld      hl,s_noans
        ld      de,s_server
        ld      b,0
        call    message
        xor     a
        ret
pr_0:   call    nhello
        xor     a
        ld      (shown),a
        ld      (catok),a
        ld      a,$FF
        ld      (shphase),a
        ld      hl,0
        ld      (joint),hl
pr_loop:
        call    tick
        call    nstep
        ld      a,(nevt)
        and     EV_ERROR
        jr      z,pr_1
        call    nclose
        ld      a,(nerr)
        ld      de,s_update
        cp      ERR_VERSION
        jr      z,pr_e
        ld      de,s_caps
        cp      ERR_CAPS
        jr      z,pr_e
        ld      de,s_noroom
pr_e:   ld      hl,s_saidno
        ld      b,0
        call    message
        xor     a
        ret
pr_1:   ld      a,(nevt)
        and     EV_LOST
        jr      z,pr_2
        ld      hl,s_lost
        ld      de,s_again
        ld      b,120
        call    message
        ld      a,1
        ret
pr_2:   ld      a,(evkey)               ; '*': out of a thing on the screen, else out of the room
        cp      K_STAR
        jr      nz,pr_3
        ld      a,(shown)
        cp      S_PLAY
        jr      nz,pr_2a
        call    play_esc
        or      a
        jr      nz,pr_3
        jr      pr_leave
pr_2a:  cp      S_WAIT
        jr      nz,pr_leave
        call    wait_esc
        or      a
        jr      nz,pr_3
pr_leave:
        ld      a,(nlink)
        and     NL_JOINED
        jr      z,pr_l1
        ld      a,ACT_LEAVE
        ld      b,0
        call    nact
        ld      a,(nlink)               ; (out of the room: no BYE after it)
        and     $FF-NL_JOINED
        ld      (nlink),a
pr_l1:  call    nclose
        xor     a
        ret
pr_3:   ld      a,(nlink)
        and     NL_HEARD
        jr      nz,pr_4
        ld      hl,(joint)              ; nothing heard yet
        inc     hl
        ld      (joint),hl
        ld      de,JOIN_WAIT
        or      a
        sbc     hl,de
        jp      nc,pr_noans
        jp      pr_loop
pr_4:   ld      a,(catok)               ; the words: ours must be the server's
        or      a
        jr      nz,pr_5
        call    cat_check
pr_5:   ld      a,(st+O_PHASE)          ; which screen
        ld      b,S_WAIT
        or      a
        jr      z,pr_6
        ld      b,S_PLAY
        cp      PH_PLAY
        jr      z,pr_6
        ld      b,S_CARD
pr_6:   ld      a,(shown)
        cp      b
        jr      nz,pr_enter
        cp      S_CARD
        jr      nz,pr_same
        ld      a,(shphase)
        ld      c,a
        ld      a,(st+O_PHASE)
        cp      c
        jr      z,pr_same
pr_enter:
        ld      a,b
        ld      (shown),a
        ld      a,(st+O_PHASE)
        ld      (shphase),a
        ld      a,b
        cp      S_WAIT
        jr      nz,pr_e1
        call    wait_enter
        jr      pr_frame
pr_e1:  cp      S_PLAY
        jr      nz,pr_e2
        call    play_enter
        jr      pr_frame
pr_e2:  call    card_enter
        jr      pr_frame
pr_same:
        ld      a,(nevt)
        and     EV_STATE
        jr      z,pr_frame
        ld      a,(shown)
        cp      S_WAIT
        jr      nz,pr_s1
        call    wait_state
        jr      pr_frame
pr_s1:  cp      S_PLAY
        jr      nz,pr_s2
        call    play_state
        jr      pr_frame
pr_s2:  call    card_draw
pr_frame:
        ld      a,(nevt)                ; a script to play
        and     EV_SCRIPT
        jr      z,pr_f0
        ld      a,(shown)
        cp      S_PLAY
        call    z,play_script
pr_f0:  ld      a,(nevt)                ; new words of the server's
        and     EV_TEXT
        jr      z,pr_f9
        ld      a,(shown)
        cp      S_WAIT
        jr      nz,pr_t1
        call    wait_text
        jr      pr_f9
pr_t1:  cp      S_PLAY
        jr      nz,pr_t2
        call    play_text
        jr      pr_f9
pr_t2:  call    card_text
pr_f9:  ld      a,(shown)
        cp      S_WAIT
        jr      nz,pr_f1
        call    wait_frame
        jp      pr_loop
pr_f1:  cp      S_PLAY
        jr      nz,pr_f2
        call    play_frame
        jp      pr_loop
pr_f2:  call    card_frame
        jp      pr_loop

; cat_check: the STATE says the CATALOG's length and sum: ours (in ROM) must
; be that one, or the words here are stale. Said once; the game goes on.
cat_check:
        ld      a,1
        ld      (catok),a
        ld      hl,(st+O_CAT_LEN)
        ld      de,CATLEN
        or      a
        sbc     hl,de
        jr      nz,cc_bad
        ld      a,(st+O_CAT_SUM)
        cp      CATS1
        jr      nz,cc_bad
        ld      a,(st+O_CAT_SUM+1)
        cp      CATS2
        ret     z
cc_bad: ld      hl,s_stale1
        ld      de,s_stale2
        ld      b,240
        call    message
        xor     a
        ld      (shown),a               ; (the room's screen is to be drawn again)
        ret

s_joining: defb "JOINING", 0
s_saidno: defb  "THE SERVER SAID NO", 0
s_update: defb  "UPDATE FUJINET GOLF", 0
s_caps: defb    "IT DOES NOT KNOW THIS MACHINE", 0
s_noroom: defb  "NO SUCH ROOM", 0
s_lost: defb    "CONNECTION LOST", 0
s_again: defb   "TRYING AGAIN", 0
s_stale1: defb  "THE SERVER HAS NEWER WORDS", 0
s_stale2: defb  "UPDATE FUJINET GOLF", 0
