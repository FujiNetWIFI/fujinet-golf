; screen.asm -- the two kinds of screen (src/tms9918/tmsc.c's part, for this
; client): 24 rows of words, or the picture with a row of words over it and
; six under. Going to words blanks the sprites and stops the scene being
; drawn (tv_dry); the picture is not kept: it is asked for again (net.asm).

; scr_words: a screen of words, empty, every row white on green; off until
; scr_show. Clobbers everything.
scr_words:
        call    tms_off
        ld      a,1
        ld      (words),a
        ld      (tv_dry),a
        ld      (sp_hidden),a
        ld      (sp_dirty),a
        call    sp_flush
        ld      d,0
sw_1:   push    de
        call    tx_clear
        pop     de
        push    de
        ld      e,INK_TEXT
        call    tx_colour
        pop     de
        inc     d
        ld      a,d
        cp      24
        jr      nz,sw_1
        ld      a,C_DGREEN
border: call    vlock
        ld      c,7
        call    tms_reg
        jp      vfree

scr_show:
        jp      tms_on

; scr_view: the picture's screen: its rows dark, the words' rows empty and
; white on blue; on. Clobbers everything.
scr_view:
        call    tms_off
        ld      d,0
sv_1:   push    de
        call    tx_clear
        pop     de
        ld      a,d
        or      a
        jr      z,sv_2
        cp      HUD_ROW1
        jr      c,sv_3
sv_2:   push    de
        ld      e,INK_HUD
        call    tx_colour
        pop     de
sv_3:   inc     d
        ld      a,d
        cp      24
        jr      nz,sv_1
        xor     a
        ld      (words),a
        ld      (tv_dry),a
        ld      (sp_hidden),a
        inc     a
        ld      (sp_dirty),a
        call    tv_blank
        ld      a,C_BLACK
        call    border
        jp      tms_on

; hud_put: the string HL on the picture's row A of words (0 above; 1-6
; under), from column E. Clobbers everything.
hud_put:
        or      a
        jr      z,hp_1
        add     a,HUD_ROW1-1
hp_1:   ld      d,a
        jp      tx_put

; hud_wipe: that row empty.
hud_wipe:
        or      a
        jr      z,hw_1
        add     a,HUD_ROW1-1
hw_1:   ld      d,a
        jp      tx_clear
