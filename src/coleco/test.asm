; test.asm -- the offline test scenes (a TEST build; tools/tmssim's
; refcheck.sh, as src/test.c for the clients in C): the rig pokes
; _test_scene (1-4) and the fixture's scene is fed to the picture's decoder
; a frame's worth at a time, as the link would feed it; _test_done says it
; is whole; +16: then the fixture's drive is played over it (play.asm's
; script player). Then _test_bar and _test_cur show the swing gauge. 64: no
; scene, every sound in turn.

test:   call    scr_view
        ld      hl,ts_name
        ld      e,1
        xor     a
        call    hud_put
ts_wait:
        call    wait1
        ld      a,(_test_scene)
        or      a
        jr      z,ts_wait
        cp      64
        jp      z,ts_snd
        and     15
        dec     a
        cp      4
        jr      c,ts_1
        xor     a
ts_1:   ld      (t0),a
        add     a,a
        ld      e,a
        ld      d,0
        ld      hl,fx_scenes
        add     hl,de
        ld      a,(hl)
        inc     hl
        ld      h,(hl)
        ld      l,a
        ld      (tst_p),hl
        ld      hl,fx_lens
        add     hl,de
        ld      a,(hl)
        inc     hl
        ld      h,(hl)
        ld      l,a
        ld      (tst_n),hl
        ld      a,(t0)
        inc     a
        call    tv_begin
ts_feed:
        ld      hl,(tst_n)              ; 121 bytes a frame, as a frame of the link's
        ld      a,h
        or      l
        jr      z,ts_whole
        ld      de,121
        or      a
        sbc     hl,de
        jr      nc,ts_2
        add     hl,de                   ; (the rest)
        ex      de,hl
        ld      hl,0
ts_2:   ld      (tst_n),hl
        ld      b,e
        ld      hl,(tst_p)
        push    hl
        push    bc
        call    tv_feed
        pop     bc
        pop     hl
        ld      e,b
        ld      d,0
        add     hl,de
        ld      (tst_p),hl
        call    wait1
        jr      ts_feed
ts_whole:
        ld      a,PH_PLAY               ; a STATE for play.asm: this scene, nobody's shot
        ld      (st+O_PHASE),a
        ld      a,(_view_sv)
        ld      (st+O_SV),a
        ld      a,NONE
        ld      (st+O_SUBJECT),a
        ld      (st+O_SEAT),a
        ld      (myseat),a
        ld      (shot_key),a
        ld      (evkey),a
        ld      a,(_test_scene)         ; +16: the fixture's drive is played over it
        and     16
        jr      z,ts_3
        ld      hl,SCRIPT_V
        ld      de,fx_script
        ld      bc,FX_SCRIPT_LEN
        call    vcopy_in
        ld      hl,FX_SCRIPT_LEN
        ld      (seglen),hl
        ld      a,1
        ld      (segrdy),a
ts_3:   ld      a,1
        ld      (_test_done),a
ts_loop:
        call    wait1
        call    play_frame              ; (the pin, the ball and the golfer; the script)
        ld      a,(_test_bar)
        or      a
        jr      z,ts_off
        dec     a
        ld      b,a
        ld      a,(_test_cur)
        ld      c,a
        ld      a,b
        call    bar_set
        jr      ts_4
ts_off: call    bar_off
ts_4:   ld      a,(_test_scene)
        and     16
        jr      z,ts_loop
        ld      a,(segrdy)
        or      a
        jr      nz,ts_loop
        ld      a,2                     ; the script has ended
        ld      (_test_done),a
        jr      ts_loop

; 64: no scene, every sound in turn, a second and a half apart: the shot's
; by their numbers, then the screens'
ts_snd: ld      c,1
ts_s1:  ld      a,c
        cp      SND_ROLL+1
        jr      c,ts_s2
        add     a,UI_TICK-SND_ROLL-1
ts_s2:  push    bc
        call    cue
        ld      b,90
ts_s3:  push    bc
        call    wait1
        pop     bc
        djnz    ts_s3
        pop     bc
        inc     c
        ld      a,c
        cp      SND_ROLL+6
        jr      c,ts_s1
        ld      a,3
        ld      (_test_done),a
ts_s4:  call    wait1
        jr      ts_s4

ts_name: defb   "TEST SCENE", 0
