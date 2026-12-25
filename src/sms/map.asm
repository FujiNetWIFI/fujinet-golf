; map.asm -- the Master System's memory, as FujiNet Golf has it: a Sega-mapper
; image (tools/sms/mkrom.py) on the FujiNet SMS cartridge.
;
;   0000h-7FFFh   banks 0 and 1: z88dk's crt0 and the program; the "FUJI"
;                 claim at 7FDCh and the SEGA header at 7FF0h
;   8000h-AFFFh   slot 2: the cartridge's RAM. Half 0 is in but for a
;                 moment: the names of the picture's cells (view.asm); half
;                 1 is its tiles. The frame's interrupt has bank 2 in for the
;                 things' art, and bank 3 for the tune (and puts back what
;                 was there)
;   B000h-BFFFh   the cartridge's mailbox, whatever is in slot 2
;   C000h-DFEFh   RAM: the variables, up to D900h; D900h eight lines of a
;                 picture (view.asm); the stack, down from DFF0h. DFFCh to
;                 DFFFh mirror the mapper's registers (FFFCh-FFFFh), so
;                 reading those says what is in
;
; The cartridge tells a Sega mapper's image from others by counting LD
; (nn),A in the first 32K: only the ones to FFFFh may be there (mkrom.py
; looks). Slot 2's RAM is written through pointers.

        SECTION ART
        org     $8000

        SECTION code_user

        PUBLIC  sms_ram0, sms_ram1, _sms_ram0, _sms_map_init, _sms_ram_ok

        defc    MP_CTL = $FFFC          ; bit 3 RAM in slot 2, bit 2 its half
        defc    MP_SLOT2 = $FFFF

; slot 2: the cartridge's RAM, half 0 (A goes)
_sms_ram0:
sms_ram0:
        ld      a,$08
        ld      (MP_CTL),a
        ret

; half 1
sms_ram1:
        ld      a,$0C
        ld      (MP_CTL),a
        ret

; slots 0 to 2 as the program wants them, half 0 in
_sms_map_init:
        xor     a
        ld      ($FFFD),a
        inc     a
        ld      ($FFFE),a
        inc     a
        ld      (MP_SLOT2),a
        jr      sms_ram0

; 1 (in L) if the cartridge's 32K of RAM is there: each half keeps its own
; byte. Half 0 is left in
_sms_ram_ok:
        ld      hl,$8000
        call    sms_ram0
        ld      (hl),$5A
        call    sms_ram1
        ld      (hl),$A5
        call    sms_ram0
        ld      a,(hl)
        cp      $5A
        jr      nz,ro_no
        call    sms_ram1
        ld      a,(hl)
        cp      $A5
        jr      nz,ro_no
        call    sms_ram0
        ld      l,1
        ret
ro_no:  call    sms_ram0
        ld      l,0
        ret
