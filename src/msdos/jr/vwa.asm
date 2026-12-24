;
; vwa.asm -- GOLFJR.EXE's picture (vw.h, vw.c): the PCjr's and the Tandy
; 1000's mode 9 at _jr_seg, two pixels a byte, the left one in the high
; nibble.
;
; vw_run: AL a class, DX how many pixels (1 or more, never past the row's
; end) from the place (vw.c: _vw_base the line's offset, _vw_x the pixel).
; A class's fill is four pixels square: two bytes a row (_pc_fill[class * 8
; + (row & 3) * 2]: the row's even bytes, its odd ones), so a run is that
; word over and over, a half byte at either end. The place moves on.
;
; vw_put: DI a screen line's offset, BX the pixel, CX how many, SI their
; values (DGROUP; 0-15, FFh: the pixel is left as it is).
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

        EXTRN   _pc_fill:BYTE, _pc_codes:BYTE   ; (gen/msdos/jr/pctab.c)
        EXTRN   _vw_base:WORD, _vw_x:WORD, _vw_fy:WORD
        EXTRN   _jr_seg:WORD            ; (video.c: the screen's segment)

_TEXT   SEGMENT BYTE PUBLIC 'CODE'
        ASSUME  CS:_TEXT, DS:DGROUP, SS:DGROUP

        PUBLIC  vw_run_
vw_run_ PROC    NEAR
        cld
        xor     ah, ah
        shl     ax, 1
        shl     ax, 1
        shl     ax, 1
        add     ax, _vw_fy
        mov     bx, ax
        mov     ax, word ptr _pc_fill[bx]       ; AL an even byte's, AH an odd one's
        mov     bx, _vw_x
        mov     cx, dx                  ; the pixels to go
        add     dx, bx
        mov     _vw_x, dx
        mov     es, _jr_seg
        mov     di, bx
        shr     di, 1                   ; the place's byte of the row
        test    di, 1
        jz      vr_at
        xchg    al, ah                  ; AL this byte's, AH the next's
vr_at:  add     di, _vw_base
        test    bl, 1
        jz      vr_whole
        mov     dl, es:[di]             ; it begins at a byte's right pixel
        and     dl, 0F0h
        mov     dh, al
        and     dh, 0Fh
        or      dl, dh
        mov     es:[di], dl
        inc     di
        xchg    al, ah
        dec     cx
        jz      vr_x
vr_whole:
        mov     bx, cx
        shr     cx, 1                   ; whole bytes
        jz      vr_tail
        shr     cx, 1                   ; ...in pairs (STOS leaves the flags)
        rep     stosw
        jnc     vr_tail
        stosb                           ; the odd one
        xchg    al, ah
vr_tail:
        test    bl, 1
        jz      vr_x
        mov     dl, es:[di]             ; it ends at a byte's left pixel
        and     dl, 0Fh
        and     al, 0F0h
        or      al, dl
        mov     es:[di], al
vr_x:   ret
vw_run_ ENDP

        PUBLIC  vw_put_
vw_put_ PROC    NEAR
        cld
        jcxz    vp_x
        mov     es, _jr_seg
        mov     dx, bx
        shr     bx, 1
        add     di, bx                  ; the first pixel's byte
        and     dl, 1                   ; 1: its right pixel
vp_next:
        lodsb
        cmp     al, 0FFh
        je      vp_skip
        and     al, 0Fh
        mov     ah, es:[di]
        test    dl, dl
        jnz     vp_low
        shl     al, 1
        shl     al, 1
        shl     al, 1
        shl     al, 1
        and     ah, 0Fh
        jmp     short vp_set
vp_low: and     ah, 0F0h
vp_set: or      al, ah
        mov     es:[di], al
vp_skip:
        xor     dl, 1
        jnz     vp_same                 ; (the left pixel was this one: the same byte)
        inc     di
vp_same:
        loop    vp_next
vp_x:   ret
vw_put_ ENDP

        PUBLIC  vw_blit_
vw_blit_ PROC   NEAR
        cld
        or      dl, dl
        jz      vb_x
        mov     bx, cx                  ; the bytes a row
        mov     ax, _jr_seg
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
        add     si, 2000h               ; the line under it: the next bank,
        cmp     si, 8000h
        jb      vb_k1
        sub     si, 8000h - 160         ;  or the first one's next line
vb_k1:  dec     dl
        jnz     vb_keep
        pop     ds
vb_x:   ret
vb_back:
        mov     es, ax
vb_put: mov     cx, bx
        mov     ax, di
        rep     movsb
        mov     di, ax
        add     di, 2000h
        cmp     di, 8000h
        jb      vb_p1
        sub     di, 8000h - 160
vb_p1:  dec     dl
        jnz     vb_put
        ret
vw_blit_ ENDP

        PUBLIC  vw_gol_
vw_gol_ PROC    NEAR
        cld
        or      cl, cl
        jz      gl_x
        mov     ah, ch                  ; AH: the phase (bit 0)
        mov     ch, cl                  ; CH: the runs to go
        mov     dx, bx
        shr     bx, 1
        add     di, bx                  ; the first pixel's byte
        mov     bh, dl
        and     bh, 1                   ; BH 1: its right pixel
gl_run: lodsb
        mov     cl, al
        and     cl, 7
        inc     cl                      ; CL: the run's pixels
        shr     al, 1
        shr     al, 1
        shr     al, 1                   ; AL: its code
        jz      gl_clear
        push    bx
        xor     bh, bh
        mov     bl, al
        shl     bx, 1
        mov     dx, word ptr _pc_codes[bx]      ; DL at an even phase, DH at an odd one
        pop     bx
        test    ah, 1
        jz      gl_ph
        xchg    dl, dh                  ; DL: this pixel's value, DH: the next's
gl_ph:  xor     ah, cl                  ; (the phase after the run)
gl_pix: mov     al, [di]
        or      bh, bh
        jnz     gl_low
        and     al, 0Fh                 ; the left pixel: the high nibble
        mov     bl, dl
        shl     bl, 1
        shl     bl, 1
        shl     bl, 1
        shl     bl, 1
        or      al, bl
        mov     [di], al
        inc     bh
        jmp     short gl_adv
gl_low: and     al, 0F0h
        or      al, dl
        mov     [di], al
        dec     bh
        inc     di
gl_adv: xchg    dl, dh
        dec     cl
        jnz     gl_pix
        jmp     short gl_next
gl_clear:
        xor     ah, cl                  ; (the phase goes on under clear pixels)
        add     cl, bh                  ; the pixels from this byte's left
        mov     bh, cl
        and     bh, 1
        shr     cl, 1
        xor     dx, dx
        mov     dl, cl
        add     di, dx
gl_next:
        dec     ch
        jnz     gl_run
gl_x:   ret
vw_gol_ ENDP

_TEXT   ENDS
        END
