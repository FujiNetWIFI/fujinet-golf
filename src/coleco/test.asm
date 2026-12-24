; test.asm -- the offline test scenes (a TEST build; tools/tmssim's
; refcheck.sh, as src/test.c for the clients in C): the rig pokes
; _test_scene (1-4) and the fixture's scene is fed to the picture's decoder
; a frame's worth at a time, as the link would feed it; _test_done says it
; is whole. Then _test_bar and _test_cur show the swing gauge.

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
        call    place                   ; the pin, the ball, the golfer
        ld      a,1
        ld      (_test_done),a
ts_loop:
        call    wait1
        ld      a,(_test_bar)
        or      a
        jr      z,ts_off
        dec     a
        ld      b,a
        ld      a,(_test_cur)
        ld      c,a
        ld      a,b
        call    bar_set
        jr      ts_loop
ts_off: call    bar_off
        jr      ts_loop

ts_name: defb   "TEST SCENE", 0

; place: what stands on a scene that is whole (src/play.c place()): the pin,
; the ball at rest and the golfer by it. (Here until play.asm has it.)
place:  ld      hl,(_view_hdr+SN_PINX)
        ld      a,(_view_hdr+SN_PINY)
        ld      d,a
        ld      a,(_view_hdr+SN_PINH)
        ld      e,a
        ld      a,(_view_hdr+SN_KIND)
        cp      SK_MAP
        jr      nz,pl_1
        ld      e,5
pl_1:   call    sp_pin
        ld      a,(_view_hdr+SN_KIND)
        cp      SK_MAP
        ret     z
        ld      hl,(_view_hdr+SN_BALLX)
        ld      a,h
        and     l
        inc     a
        ret     z                       ; (no ball in sight)
        ld      a,(_view_hdr+SN_BALLY)
        ld      d,a
        ld      e,2
        ld      b,$FF
        push    hl
        push    de
        call    sp_ball
        pop     de
        pop     hl
        ld      a,(_view_hdr+SN_KIND)
        or      a                       ; SK_VIEW: the golfer too
        ret     nz
        xor     a
        ld      e,C_WHITE
        jp      sp_golfer
