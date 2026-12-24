;
; vwa.asm -- GOLF.EXE's picture (vw.h, vw.c): CGA's mode 4 at B800h, four
; pixels a byte, the leftmost in the high two bits.
;
; vw_run: AL a class, DX how many pixels (1 or more, never past the row's
; end) from the place (vw.c: _vw_base the line's offset, _vw_x the pixel).
; A class's fill is four pixels square: one byte a row (_pc_fill[class * 4
; + (row & 3)]), so a run is that byte over and over, its first and last
; bytes through a mask. The place moves on.
;
; vw_put: DI a screen line's offset, BX the pixel, CX how many, SI their
; values (DGROUP; 0-3, FFh: the pixel is left as it is).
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
lmask   DB      0FFh, 03Fh, 00Fh, 003h  ; a byte's pixels from position p on
hmask   DB      000h, 0C0h, 0F0h, 0FCh  ; its first p pixels
pmask   DB      03Fh, 0CFh, 0F3h, 0FCh  ; all but the pixel at position p
pval    DB      000h, 040h, 080h, 0C0h  ; value v at position p: [p * 4 + v]
        DB      000h, 010h, 020h, 030h
        DB      000h, 004h, 008h, 00Ch
        DB      000h, 001h, 002h, 003h
pv      DB      000h, 000h, 000h, 000h  ; ...and by value: [v * 4 + p]
        DB      040h, 010h, 004h, 001h
        DB      080h, 020h, 008h, 002h
        DB      0C0h, 030h, 00Ch, 003h
CONST   ENDS
_DATA   SEGMENT WORD PUBLIC 'DATA'
_DATA   ENDS
_BSS    SEGMENT WORD PUBLIC 'BSS'
_BSS    ENDS

        EXTRN   _pc_fill:BYTE, _pc_codes:BYTE   ; (gen/msdos/cga/pctab.c)
        EXTRN   _vw_base:WORD, _vw_x:WORD, _vw_fy:WORD

_TEXT   SEGMENT BYTE PUBLIC 'CODE'
        ASSUME  CS:_TEXT, DS:DGROUP, SS:DGROUP

        PUBLIC  vw_run_
vw_run_ PROC    NEAR
        cld
        xor     ah, ah
        shl     ax, 1
        shl     ax, 1
        add     ax, _vw_fy
        mov     bx, ax
        mov     al, _pc_fill[bx]        ; the fill's byte in this row
        mov     bx, _vw_x
        mov     cx, dx                  ; the pixels to go
        add     dx, bx
        mov     _vw_x, dx
        mov     di, bx
        shr     di, 1
        shr     di, 1
        add     di, _vw_base
        mov     dx, 0B800h
        mov     es, dx
        and     bx, 3
        jz      vr_whole
        mov     dl, lmask[bx]           ; it begins inside a byte: from there on
        add     bx, cx                  ; where it ends, were that in this byte
        cmp     bx, 4
        jae     vr_first
        and     dl, hmask[bx]           ; it is: only as far as that
        xor     cx, cx
        jmp     short vr_part
vr_first:
        sub     bx, 4
        mov     cx, bx                  ; the pixels after this byte
vr_part:
        mov     ah, al
        and     ah, dl
        not     dl
        and     dl, es:[di]
        or      ah, dl
        mov     es:[di], ah
        inc     di
vr_whole:
        mov     bx, cx
        shr     cx, 1
        shr     cx, 1
        rep     stosb                   ; the whole bytes
        and     bx, 3
        jz      vr_x
        mov     dl, hmask[bx]           ; the last byte's first pixels
        mov     ah, al
        and     ah, dl
        not     dl
        and     dl, es:[di]
        or      ah, dl
        mov     es:[di], ah
vr_x:   ret
vw_run_ ENDP

        PUBLIC  vw_put_
vw_put_ PROC    NEAR
        cld
        jcxz    vp_x
        mov     ax, 0B800h
        mov     es, ax
        mov     dx, bx
        shr     bx, 1
        shr     bx, 1
        add     di, bx                  ; the first pixel's byte
        and     dx, 3                   ; ...and its place in it
vp_next:
        lodsb
        cmp     al, 0FFh
        je      vp_skip
        and     al, 3
        mov     bx, dx
        mov     ah, pmask[bx]
        shl     bx, 1
        shl     bx, 1
        or      bl, al
        mov     al, pval[bx]
        and     ah, es:[di]
        or      al, ah
        mov     es:[di], al
vp_skip:
        inc     dx
        and     dx, 3
        jnz     vp_same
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
        mov     ax, 0B800h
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
        add     si, 2000h               ; the line under it: the other bank,
        cmp     si, 4000h
        jb      vb_k1
        sub     si, 4000h - 80          ;  or the first one's next line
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
        cmp     di, 4000h
        jb      vb_p1
        sub     di, 4000h - 80
vb_p1:  dec     dl
        jnz     vb_put
        ret
vw_blit_ ENDP

        PUBLIC  vw_gol_
vw_gol_ PROC    NEAR
        cld
        or      cl, cl
        jz      gl_x
        push    bp
        mov     bp, bx
        shr     bx, 1
        shr     bx, 1
        add     di, bx                  ; the first pixel's byte,
        and     bp, 3                   ;  BP its place in it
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
        shl     dl, 1
        shl     dl, 1
        shl     dh, 1
        shl     dh, 1                   ; (times 4: pv's rows)
gl_pix: mov     bl, dl
        xor     bh, bh
        add     bx, bp
        mov     al, pv[bx]              ; the value in its place
        mov     bl, pmask[bp]
        and     bl, [di]
        or      al, bl
        mov     [di], al
        xchg    dl, dh
        inc     bp
        and     bp, 3
        jnz     gl_same
        inc     di
gl_same:
        dec     cl
        jnz     gl_pix
        jmp     short gl_next
gl_clear:
        xor     ah, cl                  ; (the phase goes on under clear pixels)
        xor     bh, bh
        mov     bl, cl
        add     bx, bp
        mov     bp, bx
        shr     bx, 1
        shr     bx, 1
        add     di, bx
        and     bp, 3
gl_next:
        dec     ch
        jnz     gl_run
        pop     bp
gl_x:   ret
vw_gol_ ENDP

_TEXT   ENDS
        END
