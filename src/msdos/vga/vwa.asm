;
; vwa.asm -- GOLFVGA.EXE's picture (vw.h, vw.c): mode 13h at A000h, a byte
; a pixel.
;
; vw_run: AL a class, DX how many pixels (1 or more, never past the row's
; end) from the place (vw.c: _vw_base the line's offset, _vw_x the pixel).
; The class in this row is two colours, at even x and at odd (_vw_pair,
; made by vw_row): a run is that word over and over. A class with a grain
; (_pc_grain: 1 thin, 2 thick) goes a pixel at a time: its noise (_pc_noise:
; 64 bytes a kind, 0 or the grain's step) from (x + _vw_off) & 63 is added.
; The place moves on.
;
; vw_put: DI a screen line's offset, BX the pixel, CX how many, SI their
; values (DGROUP; DAC entries, FFh: the pixel is left as it is).
;
; vw_blit: DI an offset in the screen, SI a buffer (DGROUP), CX the bytes a
; row, DL the rows, DH 0: the screen's bytes, row under row, kept in the
; buffer; DH 1: put back from it.
;
; vw_gol: a row of the golfer, into a row of screen bytes in memory (DGROUP:
; the screen is written once, by vw_blit; its memory is slow and a pixel is
; a read and a write). DI the row's bytes, BX the first pixel's place from
; their left, SI its runs (DGROUP: code << 3 | length - 1, code 0 clear), CL
; how many, CH the first pixel's phase: a code's two values (_pc_codes) go
; by turns down the row, clear pixels counted.
;
; C calls them through #pragma aux (vw.h): they change AX BX CX DX SI DI
; ES. 8086 only.
;
        .8086

DGROUP  GROUP   CONST, _DATA, _BSS
CONST   SEGMENT WORD PUBLIC 'DATA'
CONST   ENDS
_DATA   SEGMENT WORD PUBLIC 'DATA'
_DATA   ENDS
_BSS    SEGMENT WORD PUBLIC 'BSS'
_BSS    ENDS

        EXTRN   _pc_grain:BYTE, _pc_noise:BYTE, _pc_codes:BYTE  ; (gen/msdos/vga/pctab.c)
        EXTRN   _vw_base:WORD, _vw_x:WORD, _vw_off:WORD, _vw_pair:BYTE

_TEXT   SEGMENT BYTE PUBLIC 'CODE'
        ASSUME  CS:_TEXT, DS:DGROUP, SS:DGROUP

        PUBLIC  vw_run_
vw_run_ PROC    NEAR
        cld
        xor     ah, ah
        mov     bx, ax
        mov     ch, _pc_grain[bx]
        shl     bx, 1
        mov     ax, word ptr _vw_pair[bx]       ; AL at even x, AH at odd
        mov     bx, _vw_x
        mov     di, bx
        add     di, _vw_base
        mov     si, dx                  ; the pixels to go
        add     dx, bx
        mov     _vw_x, dx
        mov     dx, 0A000h
        mov     es, dx
        or      ch, ch
        jnz     vr_grain
        mov     cx, si
        test    bl, 1
        jz      vr_even
        mov     es:[di], ah             ; it begins at an odd pixel
        inc     di
        dec     cx
vr_even:
        shr     cx, 1                   ; pairs (STOS leaves the flags)
        rep     stosw
        jnc     vr_x
        stosb                           ; ...and an even pixel after them
vr_x:   ret
vr_grain:
        mov     dx, ax
        test    bl, 1
        jz      vg_even
        xchg    dl, dh                  ; DL this pixel's, DH the next's
vg_even:
        add     bx, _vw_off
        and     bx, 63                  ; the place in the noise
        mov     ax, si
        mov     si, OFFSET DGROUP:_pc_noise
        dec     ch
        jz      vg_tab
        add     si, 64                  ; (the thick one)
vg_tab: mov     cx, ax
vg_next:
        mov     al, [bx + si]
        add     al, dl
        stosb
        xchg    dl, dh
        inc     bx
        and     bl, 63
        loop    vg_next
        ret
vw_run_ ENDP

        PUBLIC  vw_put_
vw_put_ PROC    NEAR
        cld
        jcxz    vp_x
        mov     ax, 0A000h
        mov     es, ax
        add     di, bx
vp_next:
        lodsb
        cmp     al, 0FFh
        je      vp_skip
        mov     es:[di], al
vp_skip:
        inc     di
        loop    vp_next
vp_x:   ret
vw_put_ ENDP

        PUBLIC  vw_blit_
vw_blit_ PROC   NEAR
        cld
        or      dl, dl
        jz      vb_x
        mov     bx, cx                  ; the bytes a row
        mov     ax, 0A000h
        or      dh, dh
        jnz     vb_back
        push    ds
        push    ds
        pop     es                      ; ES:DI the buffer,
        xchg    si, di
        mov     ds, ax                  ;  DS:SI the screen
vb_keep:
        mov     cx, bx
        mov     ax, si
        rep     movsb
        mov     si, ax
        add     si, 320                 ; the line under it
        dec     dl
        jnz     vb_keep
        pop     ds
vb_x:   ret
vb_back:
        mov     es, ax
vb_put: mov     cx, bx
        mov     ax, di
        rep     movsb
        mov     di, ax
        add     di, 320
        dec     dl
        jnz     vb_put
        ret
vw_blit_ ENDP

        PUBLIC  vw_gol_
vw_gol_ PROC    NEAR
        cld
        or      cl, cl
        jz      gl_x
        add     di, bx                  ; the first pixel
        mov     ah, ch                  ; AH: the phase (bit 0)
        mov     ch, cl                  ; CH: the runs to go
gl_run: lodsb
        mov     cl, al
        and     cl, 7
        inc     cl                      ; CL: the run's pixels
        shr     al, 1
        shr     al, 1
        shr     al, 1                   ; AL: its code
        jz      gl_clear
        xor     bh, bh
        mov     bl, al
        shl     bx, 1
        mov     dx, word ptr _pc_codes[bx]      ; DL at an even phase, DH at an odd one
        test    ah, 1
        jz      gl_ph
        xchg    dl, dh                  ; DL: this pixel's value, DH: the next's
gl_ph:  xor     ah, cl                  ; (the phase after the run)
gl_pix: mov     [di], dl
        inc     di
        xchg    dl, dh
        dec     cl
        jnz     gl_pix
        jmp     short gl_next
gl_clear:
        xor     ah, cl                  ; (the phase goes on under clear pixels)
        xor     bh, bh
        mov     bl, cl
        add     di, bx
gl_next:
        dec     ch
        jnz     gl_run
gl_x:   ret
vw_gol_ ENDP

_TEXT   ENDS
        END
