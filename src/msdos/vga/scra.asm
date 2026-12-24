;
; scra.asm -- GOLFVGA.EXE's text cells (text.c): glyphs of the Namco font
; on the screen (A000h, mode 13h, 320 bytes a line), each 4-pixel half of
; a line 4 bytes from a table of the row's ink and ground (text.c's: the
; 16 nibbles' 4 pixels at nibble * 4), two word moves. A run of cells a
; call. FujiBarrage's, with one table for all of a glyph's lines.
;
; vga_run: AX the first cell's offset (row * 2560 + col * 8), DX its
; characters (DGROUP; ASCII, else a space), CX how many, BX the table (64
; bytes, DGROUP). C calls it through #pragma aux (vga.h): it changes AX BX
; CX DX SI DI ES. 8086 only.
;
        .8086

DGROUP  GROUP   CONST, _DATA, _BSS
CONST   SEGMENT WORD PUBLIC 'DATA'
CONST   ENDS
_DATA   SEGMENT WORD PUBLIC 'DATA'
_DATA   ENDS
_BSS    SEGMENT WORD PUBLIC 'BSS'
chars   DW      ?                       ; the run's next character
left    DW      ?                       ;  and how many to go
_BSS    ENDS

        EXTRN   _font8:BYTE             ; (gen/msdos/font.c: 20h-7Fh, 8 bytes each)

_TEXT   SEGMENT BYTE PUBLIC 'CODE'
        ASSUME  CS:_TEXT, DS:DGROUP, SS:DGROUP

        PUBLIC  vga_run_
vga_run_ PROC   NEAR
        push    bp
        cld
        mov     di, ax
        mov     chars, dx
        mov     left, cx
        mov     ax, 0A000h
        mov     es, ax
        jcxz    vr_x
vr_cell:
        mov     si, chars
        mov     al, [si]
        inc     chars
        and     al, 7Fh
        sub     al, 32
        cmp     al, 96
        jb      vr_in
        xor     al, al                  ; (not ASCII: a space)
vr_in:  xor     ah, ah
        shl     ax, 1
        shl     ax, 1
        shl     ax, 1
        add     ax, OFFSET DGROUP:_font8
        mov     bp, ax                  ; the glyph ([bp]: SS, DGROUP)
        mov     cx, 8
vr_line:
        mov     al, [bp]                ; the glyph's line
        inc     bp
        mov     dl, al
        and     ax, 00F0h               ; its left 4: (line >> 4) * 4
        shr     ax, 1
        shr     ax, 1
        mov     si, bx
        add     si, ax
        movsw
        movsw
        mov     al, dl                  ; its right 4
        and     ax, 000Fh
        shl     ax, 1
        shl     ax, 1
        mov     si, bx
        add     si, ax
        movsw
        movsw
        add     di, 312
        loop    vr_line
        sub     di, 2552                ; (8 lines down: the next cell's top)
        dec     left
        jnz     vr_cell
vr_x:   pop     bp
        ret
vga_run_ ENDP

_TEXT   ENDS
        END
