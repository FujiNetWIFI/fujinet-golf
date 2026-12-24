;
; scra.asm -- GOLFJR.EXE's text cells (text.c): glyphs of the Namco font on
; the PCjr's and the Tandy 1000's mode 9 screen (jr_seg: 160 bytes a line,
; 2 pixels a byte, the lines in four banks 2000h apart: line y at (y & 3)
; * 2000h + (y >> 2) * 160), each pair of a glyph line's pixels a byte
; from a 4-entry table (the row's ink and ground). A run of cells a call.
;
; jr_run: AX the first cell's offset in bank 0 (row * 320 + col * 4), DX
; its characters (DGROUP; ASCII, else a space), CX how many, BX the table
; (DGROUP). C calls it through #pragma aux (jr.h): it changes AX BX CX DX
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
        EXTRN   _jr_seg:WORD            ; (video.c: the screen's segment)

_TEXT   SEGMENT BYTE PUBLIC 'CODE'
        ASSUME  CS:_TEXT, DS:DGROUP, SS:DGROUP

        PUBLIC  jr_run_
jr_run_ PROC    NEAR
        push    bp
        cld
        mov     di, ax
        mov     bp, dx                  ; the characters ([bp]: SS, DGROUP)
        mov     es, _jr_seg
        jcxz    jr_x
jr_cell:
        push    cx
        mov     al, [bp]
        inc     bp
        and     al, 7Fh
        sub     al, 32
        cmp     al, 96
        jb      jr_in
        xor     al, al                  ; (not ASCII: a space)
jr_in:  xor     ah, ah
        shl     ax, 1
        shl     ax, 1
        shl     ax, 1
        add     ax, OFFSET DGROUP:_font8
        mov     si, ax
        mov     dh, 2                   ; lines 0-3, then 4-7: a line a bank
jr_half:
        mov     dl, 4
jr_line:
        lodsb                           ; the glyph's line: four pairs
        mov     ah, al
        rol     al, 1
        rol     al, 1
        and     al, 3
        xlat
        stosb
        mov     al, ah
        shr     al, 1
        shr     al, 1
        shr     al, 1
        shr     al, 1
        and     al, 3
        xlat
        stosb
        mov     al, ah
        shr     al, 1
        shr     al, 1
        and     al, 3
        xlat
        stosb
        mov     al, ah
        and     al, 3
        xlat
        stosb
        add     di, 2000h - 4           ; the same place in the next bank
        dec     dl
        jnz     jr_line
        sub     di, 8000h - 160         ; bank 0 again, a line of bytes on
        dec     dh
        jnz     jr_half
        sub     di, 320 - 4             ; the next cell's top
        pop     cx
        loop    jr_cell
jr_x:   pop     bp
        ret
jr_run_ ENDP

_TEXT   ENDS
        END
