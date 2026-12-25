; isr.asm -- the ZX Spectrum's frame interrupt, fifty a second.
;
; IM 2: whatever the bus holds, the vector is read from the 257 bytes at
; TABLE, all $FD, so every interrupt goes to $FDFD: a JP to frame. The ROM's
; own (IM 1) is never used again, nor is the ROM.
;
; Each frame: vbi_count (the scripts' clock), frame_count in sixtieths of a
; second (every fifth frame counts twice), the keyboard and the joystick
; (keys.asm), then the sound (sound.asm).
;
;   void zx_irq(void)   the interrupt from now on

        SECTION code_user

        PUBLIC  _zx_irq, _vbi_count, _frame_count, zx_fifth
        EXTERN  kb_frame, snd_frame

        defc    TABLE = $FE00
        defc    VECTOR = $FDFD

_zx_irq:
        di
        ld      hl,TABLE
        ld      de,TABLE + 1
        ld      bc,256
        ld      (hl),VECTOR & $FF
        ldir
        ld      a,$C3
        ld      (VECTOR),a
        ld      hl,frame
        ld      (VECTOR + 1),hl
        ld      a,5
        ld      (zx_fifth),a
        ld      a,TABLE / 256
        ld      i,a
        im      2
        ei
        ret

frame:  push    af
        push    bc
        push    de
        push    hl
        push    ix
        push    iy
        ld      hl,_vbi_count
        inc     (hl)
        ld      hl,(_frame_count)
        inc     hl
        ld      a,(zx_fifth)
        dec     a
        jr      nz,fr_count
        inc     hl                      ; the fifth: two sixtieths
        ld      a,5
fr_count:
        ld      (zx_fifth),a
        ld      (_frame_count),hl
        call    kb_frame
        call    snd_frame
        pop     iy
        pop     ix
        pop     hl
        pop     de
        pop     bc
        pop     af
        ei
        reti

        SECTION bss_user
_vbi_count:     defs    1
_frame_count:   defs    2
zx_fifth:       defs    1               ; 5: this frame was two sixtieths
