; ttext.asm -- words on the TMS9918A: a letter is its eight font rows in a
; cell's pattern bytes; a row of cells has one colour byte (ink and paper)
; in all its colour bytes. A string's cells follow one another in the
; pattern table, so it goes in one run.
;
;   tx_put      HL the string (0 ends it), D the row, E the column
;   tx_colour   row D's colours: E (ink << 4 | paper)
;   tx_clear    row D's letters gone
;   tx_tint     B cells from row D, column E: the row's colours (A zero), or
;               ink and paper changed over
;   tx_wipe     B cells from row D, column E: no letters
;
; All take the lock themselves. A string is cut at the row's end.

        INCLUDE "tms.inc"

        SECTION code_user

        PUBLIC  tx_put, tx_colour, tx_clear, tx_tint, tx_wipe, tx_rows
        EXTERN  vlock, vfree, vwr, vfill, font8

; the pattern address of row D, column E, in HL
tx_addr:
        ld      a,e
        add     a,a
        add     a,a
        add     a,a
        ld      l,a
        ld      h,d
        ret

tx_put: ld      a,e
        cp      32
        ret     nc
        push    hl
        call    tx_addr
        call    vlock
        call    vwr
        pop     hl
        ld      a,32
        sub     e
        ld      c,a             ; cells left in the row
tp_1:   ld      a,(hl)
        or      a
        jr      z,tp_end
        inc     hl
        push    hl
        call    tx_glyph
        ld      b,8
tp_2:   ld      a,(hl)
        out     (VDP_DATA),a
        inc     hl
        djnz    tp_2            ; (37 T-states a byte)
        pop     hl
        dec     c
        jr      nz,tp_1
tp_end: jp      vfree

; the font's rows for the character A, in HL: space to underscore as they
; are, small letters as capitals, $1C-$1F the four arrows, anything else
; a space
tx_glyph:
        cp      $60
        jr      c,tg_1
        sub     $20
tg_1:   sub     $20
        jr      nc,tg_2
        add     a,$20+64-$1C    ; the arrows follow the underscore
        cp      64
        jr      nc,tg_2
        xor     a
tg_2:   cp      68
        jr      c,tg_3
        xor     a
tg_3:   ld      l,a
        ld      h,0
        add     hl,hl
        add     hl,hl
        add     hl,hl
        ld      a,l
        add     a,font8 & 255
        ld      l,a
        ld      a,h
        adc     a,font8 / 256
        ld      h,a
        ret

tx_colour:
        ld      hl,tx_rows
        ld      a,d
        add     a,l
        ld      l,a
        jr      nc,tc_1
        inc     h
tc_1:   ld      (hl),e
        ld      h,d
        ld      l,0
        ld      a,h
        add     a,VR_CT/256
        ld      h,a
        ld      a,e
        ld      bc,256
        call    vlock
        call    vfill
        jp      vfree

tx_clear:
        ld      h,d
        ld      l,0
        xor     a
        ld      bc,256
        call    vlock
        call    vfill
        jp      vfree

; B cells from row D, column E: their colours the row's own (A zero), or
; with ink and paper changed over
tx_tint:
        ld      c,a
        ld      a,b
        or      a
        ret     z
        ld      hl,tx_rows
        ld      a,d
        add     a,l
        ld      l,a
        jr      nc,tv_1
        inc     h
tv_1:   ld      a,c
        or      a
        ld      a,(hl)
        jr      z,tv_3
        rlca
        rlca
        rlca
        rlca
tv_3:   push    af
        call    tx_addr
        ld      a,h
        add     a,VR_CT/256
        ld      h,a
        call    tx_count
        pop     af
        call    vlock
        call    vfill
        jp      vfree

; B cells from row D, column E: no letters
tx_wipe:
        ld      a,b
        or      a
        ret     z
        call    tx_addr
        call    tx_count
        xor     a
        call    vlock
        call    vfill
        jp      vfree

; BC: B cells' bytes (32 cells: 256)
tx_count:
        ld      a,b
        add     a,a
        add     a,a
        add     a,a
        ld      c,a
        ld      b,0
        ret     nz
        inc     b
        ret

        SECTION bss_user
tx_rows:        defs    24      ; each row's colours
