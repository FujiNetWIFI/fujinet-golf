; tms.asm -- the TMS9918A for the Coleco Adam and the ColecoVision: its
; set-up (tms.inc), the frame interrupt, and the few ways the rest of the
; client reaches the VRAM.
;
; The VDP's interrupt is the Z80's NMI on both machines, and cannot be
; masked. It must read the VDP's status to be let go, and that read also
; resets the address latch: between the two bytes of an address, or inside
; a run of data, it would send what follows to the wrong place. So whoever
; is at the VDP holds it (vlock ... vfree); the NMI then leaves the status
; alone and says so in vdp_pend, the VDP keeps its line down (no second NMI
; comes), and vfree takes the frame. (FujiBarrage's src/adam/nmi.asm and
; vdp.asm, FujiBlast's before them.)
;
; Timing: while the display is on, the VDP needs 8 microseconds (29
; T-states) after a byte through the data port before it is touched again,
; and after an address is set for reading before the first read. No
; emulator checks it; tools/tmssim/tmsrun does. Every loop here is 37
; T-states a byte or slower.

        INCLUDE "tms.inc"

        SECTION code_user

        PUBLIC  tms_init, tms_on, tms_off, tms_reg
        PUBLIC  vlock, vfree, vwr, vrd, vfill, vwrite, vread
        PUBLIC  _z80_nmi, _vdp_catch_up, _tms_init, _tms_on, _tms_off
        PUBLIC  _vdp_busy, _vdp_pend, _vbi_count, _frame_count, _nmi_pal
        EXTERN  snd_frame, spr_art

; ---- the lock ----
; (both keep every register)
vlock:  push    af
        ld      a,1
        ld      (_vdp_busy),a
        pop     af
        ret

vfree:  push    af
        xor     a
        ld      (_vdp_busy),a
        ld      a,(_vdp_pend)
        or      a
        call    nz,_vdp_catch_up
        pop     af
        ret

; ---- the frame interrupt ----
_z80_nmi:
        push    af
        ld      a,(_vdp_busy)
        or      a
        jr      nz,nmi_busy
        in      a,(VDP_CTRL)    ; the status: lets the interrupt go
        push    bc
        push    de
        push    hl
        push    ix
        push    iy
        call    nmi_frame
        pop     iy
        pop     ix
        pop     hl
        pop     de
        pop     bc
        pop     af
        retn
nmi_busy:
        ld      a,1
        ld      (_vdp_pend),a
        pop     af
        retn

; void vdp_catch_up(void): the frame the NMI left for us (keeps all but AF)
_vdp_catch_up:
        push    bc
        push    de
        push    hl
        push    ix
        push    iy
        ld      a,1
        ld      (_vdp_busy),a   ; (the frame's work must not be cut by another)
cu_again:
        xor     a
        ld      (_vdp_pend),a
        in      a,(VDP_CTRL)
        bit     7,a             ; (the NMI may have got there first)
        call    nz,nmi_frame
        ld      a,(_vdp_pend)
        or      a
        jr      nz,cu_again
        ld      (_vdp_busy),a
        pop     iy
        pop     ix
        pop     hl
        pop     de
        pop     bc
        ret

; a frame: the display's count, the sixtieths (a 50 Hz machine counts every
; fifth frame twice), the sound
nmi_frame:
        ld      hl,_vbi_count
        inc     (hl)
        ld      hl,(_frame_count)
        inc     hl
        ld      a,(_nmi_pal)
        or      a
        jr      z,nf_count
        ld      a,(nmi_five)
        or      a
        jr      nz,nf_have
        ld      a,5
nf_have:
        dec     a
        jr      nz,nf_five
        inc     hl              ; the fifth: one more
nf_five:
        ld      (nmi_five),a
nf_count:
        ld      (_frame_count),hl
        jp      snd_frame

; ---- the VRAM ----
; (all of these are called with the lock held)

; vwr: the address HL, to write
vwr:    ld      a,l
        out     (VDP_CTRL),a
        ld      a,h
        or      $40
        out     (VDP_CTRL),a
        ret

; vrd: the address HL, to read (and the wait before the first read)
vrd:    ld      a,l
        out     (VDP_CTRL),a
        ld      a,h
        and     $3F
        out     (VDP_CTRL),a
        nop
        nop
        nop
        ret

; vfill: BC bytes of A from HL (41 T-states a byte)
vfill:  ld      d,a
        call    vwr
vf_1:   ld      a,d
        out     (VDP_DATA),a
        dec     bc
        ld      a,b
        or      c
        jr      nz,vf_1
        ret

; vwrite: BC bytes from DE to the VRAM at HL (50 T-states a byte)
vwrite: call    vwr
vw_1:   ld      a,(de)
        out     (VDP_DATA),a
        inc     de
        dec     bc
        ld      a,b
        or      c
        jr      nz,vw_1
        ret

; vread: BC bytes of the VRAM at HL to DE (50 T-states a byte)
vread:  call    vrd
vr_1:   in      a,(VDP_DATA)
        ld      (de),a
        inc     de
        dec     bc
        ld      a,b
        or      c
        jr      nz,vr_1
        ret

; tms_reg: register C = A (the lock held)
tms_reg:
        out     (VDP_CTRL),a
        ld      a,c
        or      $80
        out     (VDP_CTRL),a
        ret

; ---- set-up ----
; tms_init: Graphics II, the screen off and empty, the interrupt on
_tms_init:
tms_init:
        call    vlock
        ld      hl,ti_regs
        ld      c,0
ti_1:   ld      a,(hl)
        call    tms_reg
        inc     hl
        inc     c
        ld      a,c
        cp      8
        jr      nz,ti_1
        ld      hl,0            ; everything 0
        ld      bc,$4000
        xor     a
        call    vfill
        ld      hl,VR_NT        ; the names: 0-255, three times
        call    vwr
        ld      b,3
        xor     a
ti_2:   out     (VDP_DATA),a
        nop
        inc     a
        jr      nz,ti_2
        djnz    ti_2
        ld      hl,VR_SAT       ; no sprites
        call    vwr
        ld      a,$D0
        out     (VDP_DATA),a
        ld      hl,VR_SPT       ; the sprites' images
        ld      de,spr_art
        ld      bc,SI_FLAG*32
        call    vwrite
        jp      vfree

ti_regs:
        defb    $02             ; R0: Graphics II
        defb    $A2             ; R1: 16K, off, the interrupt on, 16x16 sprites
        defb    VR_NT/$400      ; R2: the names
        defb    $FF             ; R3: the colours at $2000, all of them
        defb    $03             ; R4: the patterns at $0000, all of them
        defb    VR_SAT/$80      ; R5
        defb    VR_SPT/$800     ; R6
        defb    C_BLACK         ; R7: the border

; tms_on, tms_off: the picture shown or not
_tms_on:
tms_on: ld      a,$E2
        jr      to_1
_tms_off:
tms_off:
        ld      a,$A2
to_1:   call    vlock
        ld      c,1
        call    tms_reg
        jp      vfree

        SECTION bss_user
_vdp_busy:      defs    1
_vdp_pend:      defs    1
_vbi_count:     defs    1       ; display frames
_frame_count:   defs    2       ; sixtieths
_nmi_pal:       defs    1       ; a 50 Hz machine
nmi_five:       defs    1
