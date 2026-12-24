;
; scra.asm -- GOLF.EXE's text cells (text.c): glyphs of the Namco font on
; the screen (B800h, mode 4: even lines at 0, odd at 2000h, 80 bytes a
; line, 4 pixels a byte), each 4-pixel half of a line a byte from a
; 16-entry table (the row's ink and ground). A run of cells a call: a cell
; at a time from C cost more than its drawing. FujiBarrage's.
;
; cga_run: AX the first cell's offset (row * 320 + col * 2), DX its
; characters (DGROUP; ASCII, else a space), CX how many, BX the table
; (DGROUP). C calls it through #pragma aux (cga.h): it changes AX BX CX DX
; SI DI ES. 8086 only.
;
        .8086

DGROUP  GROUP   CONST, _DATA, _BSS
CONST   SEGMENT WORD PUBLIC 'DATA'
CONST   ENDS
_DATA   SEGMENT WORD PUBLIC 'DATA'
_DATA   ENDS
_BSS    SEGMENT WORD PUBLIC 'BSS'
_BSS    ENDS

        EXTRN   _font8:BYTE             ; (gen/msdos/font.c: 20h-7Fh, 8 bytes each)

_TEXT   SEGMENT BYTE PUBLIC 'CODE'
        ASSUME  CS:_TEXT, DS:DGROUP, SS:DGROUP

        PUBLIC  cga_run_
cga_run_ PROC   NEAR
        push    bp
        cld
        mov     di, ax
        mov     bp, dx                  ; the characters ([bp]: SS, DGROUP)
        mov     ax, 0B800h
        mov     es, ax
        jcxz    cr_x
cr_cell:
        push    cx
        mov     al, [bp]
        inc     bp
        and     al, 7Fh
        sub     al, 32
        cmp     al, 96
        jb      cr_in
        xor     al, al                  ; (not ASCII: a space)
cr_in:  xor     ah, ah
        shl     ax, 1
        shl     ax, 1
        shl     ax, 1
        add     ax, OFFSET DGROUP:_font8
        mov     si, ax
        mov     cx, 4
cr_pair:
        lodsb                           ; an even line
        mov     ah, al
        shr     al, 1
        shr     al, 1
        shr     al, 1
        shr     al, 1
        xlat
        mov     dl, al
        mov     al, ah
        and     al, 0Fh
        xlat
        mov     dh, al
        mov     es:[di], dx
        lodsb                           ; the odd line under it
        mov     ah, al
        shr     al, 1
        shr     al, 1
        shr     al, 1
        shr     al, 1
        xlat
        mov     dl, al
        mov     al, ah
        and     al, 0Fh
        xlat
        mov     dh, al
        mov     es:[di + 2000h], dx
        add     di, 80
        loop    cr_pair
        sub     di, 318                 ; (4 line pairs down: the next cell's top)
        pop     cx
        loop    cr_cell
cr_x:   pop     bp
        ret
cga_run_ ENDP

_TEXT   ENDS
        END
