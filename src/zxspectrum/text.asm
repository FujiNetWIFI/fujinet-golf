; text.asm -- letters on the ZX Spectrum's screen: 24 rows of 32 cells, eight
; by eight, in the font of server/internal/zx (32 to 95, then the arrows,
; codes 28 to 31). A row's bitmap and its colours are written apart.
;
;   void zs_put(uint8_t row, uint8_t col, const char *text, uint8_t count)
;   void zs_wipe(uint8_t row, uint8_t col, uint8_t count)     blank cells
;   void zs_attr(uint8_t row, uint8_t col, uint8_t count, uint8_t attr)
;   void zs_clear(void)         the whole screen: no pixels, black on black
;
; The caller keeps to the row. IX and IY are not used.

        SECTION code_user

        PUBLIC  _zs_put, _zs_wipe, _zs_attr, _zs_clear
        EXTERN  _zt_font

_zs_put:
        ld      hl,2
        add     hl,sp
        ld      a,(hl)                  ; the row
        inc     hl
        ld      c,(hl)                  ; the column
        inc     hl
        ld      e,(hl)
        inc     hl
        ld      d,(hl)                  ; DE: the text
        inc     hl
        ld      b,(hl)                  ; how many
        call    bits_at
        inc     b
        jr      zp_step
zp_letter:
        ld      a,(de)
        inc     de
        push    de
        push    hl
        ex      de,hl                   ; DE: the cell
        cp      'a'
        jr      c,zp_upper
        cp      'z' + 1
        jr      nc,zp_upper
        sub     $20
zp_upper:
        sub     $20
        jr      nc,zp_code
        add     a,$44                   ; (28 to 31: after the 64)
zp_code:
        cp      68
        jr      c,zp_have
        xor     a                       ; (no such letter: a space)
zp_have:
        ld      l,a
        ld      h,0
        add     hl,hl
        add     hl,hl
        add     hl,hl
        push    bc
        ld      bc,_zt_font
        add     hl,bc
        pop     bc
        REPT    8
        ld      a,(hl)
        ld      (de),a
        inc     hl
        inc     d
        ENDR
        pop     hl
        pop     de
        inc     l
zp_step:
        djnz    zp_letter
        ret

_zs_wipe:
        ld      hl,2
        add     hl,sp
        ld      a,(hl)
        inc     hl
        ld      c,(hl)
        inc     hl
        ld      b,(hl)
        call    bits_at
        inc     b
        dec     b
        ret     z
        ld      c,b
        ld      e,8
zw_line:
        ld      b,c
        ld      d,l
        xor     a
zw_cell:
        ld      (hl),a
        inc     l
        djnz    zw_cell
        ld      l,d
        inc     h
        dec     e
        jr      nz,zw_line
        ret

; bits_at: HL = the top line of row A, column C (keeps BC, DE)
bits_at:
        ld      l,a
        and     $18
        or      $40
        ld      h,a
        ld      a,l
        rrca
        rrca
        rrca
        and     $E0
        or      c
        ld      l,a
        ret

_zs_attr:
        ld      hl,2
        add     hl,sp
        ld      a,(hl)
        inc     hl
        ld      c,(hl)
        inc     hl
        ld      b,(hl)
        inc     hl
        ld      e,(hl)
        ld      l,a
        rrca
        rrca
        rrca
        and     3
        or      $58
        ld      h,a
        ld      a,l
        rrca
        rrca
        rrca
        and     $E0
        or      c
        ld      l,a
        inc     b
        jr      za_step
za_cell:
        ld      (hl),e
        inc     hl
za_step:
        djnz    za_cell
        ret

_zs_clear:
        ld      hl,$5800                ; the colours first: nothing is seen to go
        ld      de,$5801
        ld      bc,767
        ld      (hl),0
        ldir
        ld      hl,$4000
        ld      de,$4001
        ld      bc,6143
        ld      (hl),0
        ldir
        ret
