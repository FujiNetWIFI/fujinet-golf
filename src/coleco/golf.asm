; golf.asm -- FujiNet Golf for the stock ColecoVision on the FujiNet cartridge:
; 1K of RAM (7000h-73FFh), no Super Game Module, no OS7 call after the BIOS
; has started us. All of it is Z80 assembler: the Adam's client is the shared
; C, which wants 3K of variables.
;
; The picture, the words, the sprites and the gauge are src/tms9918's, as on
; the Adam. What the C keeps in arrays is kept in the VDP's spare RAM here
; (equ.inc: the STATE, the script) or was never needed (the CATALOG is in
; this ROM: gen/coleco/cat.inc, held to the server's by its sum).
;
;   8000h-DFFFh  code_user    the header, then everything
;   E000h-F7FFh  rodata_user  the words and tables
;   F800h-FFFFh  the cartridge's mailbox: never read but through fujilib.inc
;
; (From FujiBarrage's src/coleco: its skeleton, mailbox, appkeys and link.)

        INCLUDE "equ.inc"

        EXTERN  tms_init, tms_on, tms_off, tms_reg
        EXTERN  vlock, vfree, vwr, vrd, vfill, vwrite, vread
        EXTERN  _z80_nmi, _vdp_busy, _vdp_pend, _vbi_count, _frame_count, _nmi_pal
        EXTERN  tx_put, tx_colour, tx_clear, tx_tint, tx_wipe, tx_rows
        EXTERN  tv_begin, tv_feed, tv_blank, tv_dry, tv_rowp
        EXTERN  _view_sv, _view_whole, _view_hdr
        EXTERN  sp_wipe, sp_ball, sp_aim, sp_pin, sp_golfer, sp_flush, sp_hidden, sp_dirty
        EXTERN  bar_set, bar_off, bar_forget
        EXTERN  snd_init, snd_cue, snd_stop
        EXTERN  ramend

; ---- RAM ------------------------------------------------------------------------
        SECTION bss_user
        org     RAMBASE
        INCLUDE "vars.inc"

; ---- the cartridge ----------------------------------------------------------------
        SECTION code_user
        org     $8000
        defb    $55, $AA                ; (no title screen of the BIOS's)
        defw    0, 0, 0, 0              ; sprite names, order, the WP buffer, the controllers
        defw    start
        jp      rstret                  ; RST 08h-38h
        jp      rstret
        jp      rstret
        jp      rstret
        jp      rstret
        jp      rstret
        jp      rstret
        jp      _z80_nmi                ; 8021h: the BIOS's NMI (0066h) jumps here
rstret: ret

; start: power-on or RESET. RESET restarts here but never resets the cart:
; its socket and ACKSEQ are as they were.
start:  di
        ld      sp,STACK
        ld      a,1                     ; first: the NMI waits until we are set up
        ld      (_vdp_busy),a
        ld      hl,RAMBASE              ; our variables: zero
        ld      de,RAMBASE+1
        ld      bc,ramend-RAMBASE-1
        ld      (hl),0
        ldir
        ld      hl,ramend               ; the RAM that is free and the stack: a pattern
        ld      de,ramend+1             ; (tools/coleco/checkram.py: how deep the stack went)
        ld      bc,STACK-ramend-1
        ld      (hl),$A5
        ldir
        ld      a,K_NONE
        ld      (kraw),a
        call    snd_init
        call    tms_init                ; the screen, off and empty; the frame interrupt on
        call    hzm
        call    scr_words
        IFDEF   TEST
        jp      test
        ELSE
        jp      main
        ENDIF

; wait1: the next frame, and the sprites that moved. Clobbers A, HL.
wait1:  ld      hl,_frame_count
        ld      a,(hl)
w1a:    halt
        cp      (hl)
        jr      z,w1a
        push    bc
        push    de
        push    ix
        call    sp_flush
        pop     ix
        pop     de
        pop     bc
        ret

; hzm: the field rate, 60 or 50 (a PAL console): a loop counted from one
; frame to the next. At 3.58 MHz a frame is 59,736 T-states at 60 and 71,364
; at 50. The loop is 25, and 28 on a real console, which holds the Z80 a
; clock in every opcode fetch: MAME (which models that) counts 2113 at 60
; and 2529 at 50, adamcore (which does not) 2369 at 60. Over 2450 is 50.
; _nmi_pal is the clock's (src/tms9918/tms.asm).
hzm:    ld      hl,_frame_count
        ld      a,(hl)
hz_a:   cp      (hl)                    ; (a frame first)
        jr      z,hz_a
        ld      a,(hl)
        ld      bc,0
hz_b:   inc     bc
        cp      (hl)
        jr      z,hz_b
        ld      (hz_n),bc
        ld      hl,2450
        or      a
        sbc     hl,bc
        ld      a,0
        jr      nc,hz_c
        inc     a
hz_c:   ld      (_nmi_pal),a
        ret

        INCLUDE "screen.asm"
        INCLUDE "util.asm"
        INCLUDE "input.asm"
        INCLUDE "fujilib.inc"
        INCLUDE "boot.asm"
        INCLUDE "net.asm"
        INCLUDE "cat.asm"
        INCLUDE "menus.asm"
        INCLUDE "room.asm"
        INCLUDE "card.asm"
        INCLUDE "play.asm"
        INCLUDE "main.asm"
        IFDEF   TEST
        INCLUDE "test.asm"
        INCLUDE "fixture.asm"           ; (5K: with the code, which has the room)
        ENDIF

        SECTION rodata_user
        org     $E000
        INCLUDE "cat.inc"
